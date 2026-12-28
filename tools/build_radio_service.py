#!/usr/bin/env python3
"""Build standalone radio executables without importing the CarPlay/HMI DSO."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
CPL = ROOT / "cpl"
SRC = CPL / "src"
RADIO = SRC / "radio_service"
LWIP = CPL / "third_party/lwip"
MBED = ROOT / "aa/third_party/mbedtls"
USB = SRC / "cic/usb_rtl8821cu_qnx.c"
SHARED = ROOT / "shared"

BASE = [USB, SRC / "common/cp_log.c", SRC / "wireless/cp_ap_profile.c"]
HCI = [SRC / "bt/bt_rtl_fw.c"]
PROVIDER = [
    *BASE, *HCI,
    *[SRC / "bt" / (n+".c") for n in ("bt_l2cap", "bt_rfcomm", "bt_sdp", "bt_stack")],
    *[SRC / "wireless" / (n+".c") for n in ("ap_mlme", "ap_wpa2", "cp_wireless",
                                           "rtl8821c", "rtl8821c_tables")],
    SRC / "net/cp_net_eth.c", SRC / "net/cp_dhcpd.c", SRC / "net/cp_net_radio.c",
    SRC / "lwip_port/sys_arch.c",
    *[RADIO / (n+".c") for n in ("cp_radio_service_main", "cp_radio_session",
      "cp_radio_ipc", "cp_projection_listener", "cp_byte_bridge", "cp_local_byte_io",
      "bt_pairing", "bt_pair_store")],
]
PAIR = [*BASE, *HCI, SRC / "bt/bt_l2cap.c", SRC / "bt/bt_sdp.c", *[RADIO / (n+".c") for n in ("cp_radio_pair_main", "bt_pairing",
                                                "bt_pairing_worker", "bt_pair_store")]]
SUPERVISOR = [ROOT / "supervisor/radio_supervisor.c"]
CRYPTO = ("aes", "md", "sha1", "platform_util", "constant_time")
FORBIDDEN = ("cp_wireless_start", "cp_ctrl_start", "cp_mdns_start",
             "mbedtls_entropy_func", "mbedtls_ctr_drbg_random", "cicplay_start")

def lwip_sources():
    return [LWIP / fields[1] for line in (CPL / "third_party/sources.txt").read_text().splitlines()
            if len(fields := line.split()) == 2 and fields[0] == "lwip"]

def provider_sources(mbed):
    return PROVIDER + lwip_sources() + [mbed / "library" / (m+".c") for m in CRYPTO]

def run(args):
    result = subprocess.run([str(a) for a in args], cwd=ROOT, text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if result.returncode:
        raise RuntimeError(result.stdout)
    return result.stdout

def build(out, *, mbed=MBED, target_tool=None, cc="cc", nm="nm"):
    """Target uses the verified legacy SDK. Host only uses real protocol and
    radio code plus the explicit no-hardware io-usb fallback; never deploy it."""
    out = Path(out).resolve()
    if out.exists():
        raise ValueError(f"Use a new empty output path: {out}")
    mbed = Path(mbed).resolve()
    programs = {"cic_radio_provider": provider_sources(mbed),
                "cic_radio_pair": PAIR, "cic_radio_supervisor": SUPERVISOR}
    missing = [p for paths in programs.values() for p in paths if not p.is_file()]
    if missing:
        raise ValueError(f"Missing pinned build sources: {missing[0]}")
    common = ["-std=gnu99", "-Os", "-Wall", "-fno-strict-aliasing", "-DCP_RADIO_AP_ONLY",
              '-DMBEDTLS_CONFIG_FILE="radio_crypto_config.h"']
    base = CPL if target_tool else ROOT
    rel = lambda p: os.path.relpath(p, base)
    common += ["-I"+rel(p)
               for p in (SRC, SRC/"common", SRC/"lwip_port", LWIP/"src/include",
                         RADIO, SHARED, mbed/"include", mbed/"library")]
    if target_tool:
        common += ["-m4", "-ml", "-D_QNX_SOURCE"]
        libs = {"cic_radio_provider": ["-lusbdi", "-lsocket", "-lm", "-lc"],
                "cic_radio_pair": ["-lusbdi", "-lsocket", "-lc"],
                "cic_radio_supervisor": ["-lsocket", "-lc"]}
        def execute(tool, args):
            return target_tool.run(tool, args)
        compiler, symbols = "ntosh-gcc-3.3.5", "ntosh-nm"
    else:
        common += ["-D_GNU_SOURCE", "-pthread"]
        libs = {n: ["-lm"] for n in programs}
        def execute(tool, args):
            return run([tool, *args])
        compiler, symbols = cc, nm
    out.mkdir(parents=True)
    (out / "NOT_FOR_DEPLOYMENT.txt").write_text(
        "Experimental build; no target radio/runtime validation.\n"
        + ("" if target_tool else "HOST IO-USB FALLBACK: no hardware access; never copy to CIC.\n"))
    files = {}
    for name, sources in programs.items():
        dest = out / name
        # Compile and link each independent executable with the real radio
        # sources, never libcicplay.so, HMI adapters, DSP or Apple codecs.
        execute(compiler, common + ["-Wl,-z,defs", "-o", dest]
                + [rel(p) for p in sources]
                + libs[name])
        sym = execute(symbols, [dest])
        present = {line.split()[-1] for line in sym.splitlines() if line.split()}
        prohibited = present.intersection(FORBIDDEN)
        if prohibited:
            raise ValueError(f"Unexpected legacy radio symbols in {name}: {sorted(prohibited)}")
        if name == "cic_radio_provider":
            required = {"cp_wireless_start_ap", "rtl8821c_init_dir",
                        "cp_projection_listener_open", "bt_stack_start_service",
                        "ap_wpa2_pbkdf2_pmk", "lwip_socket"}
            if not required <= present:
                raise ValueError(f"Missing real radio symbols: {sorted(required-present)}")
        files[name] = {"sha256": hashlib.sha256(dest.read_bytes()).hexdigest(),
                       "size": dest.stat().st_size, "sources": len(sources)}
        print(name, files[name], flush=True)
    (out / "build-report.json").write_text(json.dumps({
        "platform": "QNX SH4 experimental" if target_tool else "host NO USB support",
        "target_runtime_verified": False, "files": files}, indent=2)+"\n")
    return [out / name for name in programs]

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--mbedtls", type=Path, default=MBED)
    p.add_argument("--cc", default=os.environ.get("CC", "cc"))
    p.add_argument("--nm", default="nm")
    a = p.parse_args()
    # Host CLI intentionally cannot label a Linux executable as QNX.
    build(a.out, mbed=a.mbedtls, cc=a.cc, nm=a.nm)

if __name__ == "__main__":
    main()

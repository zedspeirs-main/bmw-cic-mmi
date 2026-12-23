#!/usr/bin/env python3
"""Experimental CIC SH4 build only; never generates a USB installer."""
import argparse
import importlib.util
import os
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[1]
AA = ROOT / "aa"
CPL = ROOT / "cpl"
from build_radio_service import build as build_radio_service

def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module

def check_elf(path, kind):
    with path.open("rb") as f:
        header = f.read(52)
    if (len(header) != 52 or header[:7] != b"\x7fELF\x01\x01\x01" or
            struct.unpack_from("<HH", header, 16) != (kind, 42)):
        raise SystemExit(f"Not expected SH4 little-endian ELF: {path}")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=ROOT / "build/wireless-qnx-experimental")
    parser.add_argument("--plan", action="store_true", help="list targets without a toolchain")
    args = parser.parse_args()
    if args.plan:
        print("libcicaa.experimental.so: existing AA core + guarded wireless transport")
        print("cic_radio_provider: standalone RTL8821CU + Bluetooth + WPA2 + lwIP + IPC")
        print("cic_radio_pair: standalone authenticated Bluetooth enrollment")
        print("cic_radio_supervisor: isolated HMI/provider supervisor and standalone client test launcher")
        print("No USB installer; HMI menu activation, target entropy and real hardware validation pending.")
        return
    for var in ("QNX_HOST", "QNX_TARGET"):
        if not os.environ.get(var):
            raise SystemExit(f"{var} must point to a verified QNX 6.3 SH4 toolchain/sysroot (no qcc).")
        os.environ[var] = str(Path(os.environ[var]).resolve())
    target = Path(os.environ["QNX_TARGET"])
    required = ("shle/lib/libc.so.2", "usr/include/sys/usbdi.h",
                "usr/include/sys/socket.h")
    missing = [p for p in required if not (target / p).is_file()]
    if missing:
        raise SystemExit(f"Missing QNX SH4 SDK inputs: {', '.join(missing)}; not using Linux ABI or linker stubs.")
    mbedtls = Path(os.environ.get("MBEDTLS_DIR", AA / "third_party/mbedtls")).resolve()
    if not (mbedtls / "library/ssl_tls.c").is_file():
        raise SystemExit("Missing mbed TLS source; initialize the repository submodules.")
    out = args.out.resolve()
    # Do not mix with regular installer or previous build artifacts.
    if out.exists():
        raise SystemExit(f"Use a new empty output path: {out}")
    aa = load("aa_build_experimental", AA / "tools/build.py")
    cpl = load("cpl_build_experimental", CPL / "tools/build.py")
    at, ct = aa.Tool(), cpl.Tool()
    out.mkdir(parents=True)
    (out / "NOT_FOR_DEPLOYMENT.txt").write_text(
        "Experimental build. No HMI menu activation or on-car validation.\n"
        "Do not replace installed AAPlugin, libcicaa or other CIC files.\n")
    aa_dir, cp_dir = out / "aa", out / "radio"
    aa_dir.mkdir()
    check_elf(aa.build_libcicaa(at, aa_dir, mbedtls, wireless_experimental=True), 3)
    for dest in build_radio_service(cp_dir, mbed=mbedtls, target_tool=ct):
        check_elf(dest, 2)
    print("SH4 ELF headers checked; QNX runtime not validated. Experimental files:", out)

if __name__ == "__main__":
    main()

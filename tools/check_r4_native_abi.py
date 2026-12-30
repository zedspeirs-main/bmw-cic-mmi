#!/usr/bin/env python3
"""Compare actual matched SH4 ELF artifacts against the verified R4 symbol profile.

This is static evidence, not proof of QNX runtime ABI or screen behavior.
Only metadata of the existing R4 programs is retained in the repository.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).parent
PROFILE = ROOT / "abi-profiles/bmws-r4-native-abi.json"
BASELINE = ROOT / "abi-profiles/bmws-clean-r4-baseline.json"
MAP = {
    "review/aa-hmi/AAPlugin.experimental.so": "flash/AAP/AAPlugin.so",
    "review/aa-backend/libcicaa.experimental.so": "hdd/aap/radio/libcicaa.launch214.so",
    "review/radio-processes/cic_radio_provider.experimental": "hdd/aap/radio/cic_radio_provider212",
    "review/radio-processes/cic_radio_supervisor.experimental": "hdd/aap/radio/cic_radio_supervisor212",
    "review/radio-processes/cic_radio_pair.experimental": "hdd/aap/radio/cic_radio_pair_ui213",
}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def elf_profile(data):
    if len(data) < 52 or data[:7] != b"\x7fELF\x01\x01\x01":
        raise ValueError("not a little-endian ELF32")
    kind, machine = struct.unpack_from("<HH", data, 16)
    flags = struct.unpack_from("<I", data, 36)[0]
    if machine != 42 or kind not in (2, 3) or flags != 9:
        raise ValueError("not a CIC SH4 ELF")
    phoff = struct.unpack_from("<I", data, 28)[0]
    entsize, count = struct.unpack_from("<HH", data, 42)
    if entsize != 32 or phoff + entsize * count > len(data):
        raise ValueError("invalid program headers")
    align = {struct.unpack_from("<8I", data, phoff+i*entsize)[7]
             for i in range(count) if struct.unpack_from("<I", data, phoff+i*entsize)[0] == 1}
    with tempfile.NamedTemporaryFile() as f:
        f.write(data)
        f.flush()
        def reelf(arg):
            return subprocess.check_output(["readelf", arg, "-W", f.name], text=True)
        symbols = reelf("--dyn-syms")
        dynamic = reelf("-d")
        relocations = reelf("-r")
        version = reelf("-V")
        program = reelf("-l")
    imports, exports = set(), set()
    for line in symbols.splitlines():
        a = line.split()
        if len(a) > 7 and a[0].endswith(":") and a[4] in ("GLOBAL", "WEAK"):
            (imports if a[6] == "UND" else exports).add(a[7].split("@")[0])
    return {"sha256": sha(data), "kind": kind, "machine": machine, "flags": flags,
            "load_alignments": sorted(align),
            "interpreter": re.findall(r"Requesting program interpreter: ([^\]]+)", program),
            "needed": sorted(set(re.findall(r"Shared library: \[([^\]]+)\]", dynamic))),
            "dynamic_tags": sorted(set(re.findall(r"\(([A-Z_0-9]+)\)", dynamic))),
            "relocations": sorted(set(re.findall(r"\bR_SH_\w+", relocations))),
            "imports": sorted(imports), "exports": sorted(exports),
            "linux_versions": "GLIBC_" in version}


def reference(r4, baseline):
    result = {"profile": "BMWS_R4_NATIVE_ABI", "files": {}}
    with zipfile.ZipFile(r4) as z:
        for new, old in MAP.items():
            target = ("/mnt/EFS_RO/Hmi/data/ro/Plugins/" + old[6:]
                      if old.startswith("flash/") else "/mnt/hbdebug/" + old[4:])
            data = z.read("BMWSCLEAN/" + old)
            if sha(data) != baseline["files"][target]["sha256"]:
                raise ValueError("R4 hash mismatch: " + old)
            result["files"][new] = elf_profile(data)
    return result


def compare(old, new):
    diff = {k: sorted(set(new[k])-set(old[k])) for k in
            ("imports", "needed", "dynamic_tags", "relocations")}
    removed_exports = sorted(set(old["exports"])-set(new["exports"]))
    removed_needed = sorted(set(old["needed"])-set(new["needed"]))
    blockers = [k for k in ("kind","machine","flags","load_alignments","interpreter")
                if old[k] != new[k]]
    blockers += [k for k in ("needed","dynamic_tags","relocations") if diff[k]]
    if removed_exports:
        blockers.append("removed_exports")
    if removed_needed:
        blockers.append("removed_needed")
    if new["linux_versions"]:
        blockers.append("linux_versions")
    return {"new_imports": diff["imports"], "new_dependencies": diff["needed"],
            "new_dynamic_tags": diff["dynamic_tags"], "new_relocations": diff["relocations"],
            "removed_exports": removed_exports, "removed_dependencies": removed_needed,
            "blockers": blockers}


def audit(review, profile, commit):
    if profile["profile"] != "BMWS_R4_NATIVE_ABI" or set(profile["files"]) != set(MAP):
        raise ValueError("wrong R4 ABI profile")
    with zipfile.ZipFile(review) as z:
        plan = json.loads(z.read("PLAN.json"))
        if plan["source_commit"] != commit or plan["status"] != "REVIEW_ONLY_NOT_FOR_INSTALLATION":
            raise ValueError("wrong review commit/status")
        rows = {r["file"]: r for r in plan["files"]}
        result = {}
        for name in MAP:
            data = z.read(name)
            if sha(data) != rows[name]["sha256"]:
                raise ValueError("candidate digest mismatch: " + name)
            result[name] = compare(profile["files"][name], elf_profile(data))
    return {"source_commit": commit, "static_compatibility_passed": not any(
            x["blockers"] for x in result.values()), "target_runtime_verified": False,
            "new_imports_require_target_provider_review": True, "files": result}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--r4", type=Path)
    parser.add_argument("--review", type=Path)
    parser.add_argument("--commit")
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    if args.out.exists():
        parser.error("output already exists")
    if args.r4 and not args.review:
        result = reference(args.r4, json.loads(BASELINE.read_text()))
    elif args.review and args.commit and not args.r4:
        result = audit(args.review, json.loads(PROFILE.read_text()), args.commit)
    else:
        parser.error("use --r4, or --review with --commit")
    args.out.write_text(json.dumps(result, indent=2)+"\n")
    if "static_compatibility_passed" in result:
        print(json.dumps(result, indent=2))
        if not result["static_compatibility_passed"]:
            raise SystemExit(1)


if __name__ == "__main__":
    main()

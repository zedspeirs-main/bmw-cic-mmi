#!/usr/bin/env python3
"""Compare a real SH4 libcicaa candidate with the wired reference, offline."""
import argparse
import json
from pathlib import Path
import re
import struct
import subprocess

from check_cic_imports import info, audit

# API resolved by dlsym in AAPlugin.cpp; wired features must never disappear.
WIRED = {"cicaa_start", "cicaa_busy", "cicaa_status", "cicaa_result",
         "cicaa_input", "cicaa_projection", "cicaa_project",
         "cicaa_mic_hold", "cicaa_speech_want"}
RADIO = {"cicaa_start_wireless_fds", "cicaa_start_wireless_provider",
         "cicaa_cancel_wireless_pending", "cicaa_start_wireless_system", "cicaa_start_auto", "cicaa_auto_handoff_pending"}

def profile(path):
    p = info(path)
    if p["kind"] != 3:
        raise ValueError(f"{path}: expected a shared object")
    data = path.read_bytes()
    phoff = struct.unpack_from("<I", data, 28)[0]
    entsize, count = struct.unpack_from("<HH", data, 42)
    if entsize != 32 or phoff + entsize * count > len(data):
        raise ValueError(f"{path}: invalid ELF program headers")
    headers = [struct.unpack_from("<8I", data, phoff + i*entsize) for i in range(count)]
    dynamic = subprocess.check_output(["readelf", "-dW", str(path)], text=True)
    relocs = subprocess.check_output(["readelf", "-rW", str(path)], text=True)
    versions = subprocess.check_output(["readelf", "-VW", str(path)], text=True)
    p.update(elf_flags=struct.unpack_from("<I", data, 36)[0],
             load_alignments=sorted({h[7] for h in headers if h[0] == 1}),
             dynamic_tags=sorted(set(re.findall(r"\(([A-Z_0-9]+)\)", dynamic))),
             relocations=sorted(set(re.findall(r"\bR_SH_\w+", relocs))),
             linux_versions="GLIBC_" in versions)
    return p

def baseline(p):
    groups={"usb":[], "audio":[], "other":[]}
    for name in sorted(p["imports"]):
        groups["usb" if name.startswith("usbd_") else
               "audio" if name.startswith("snd_") else "other"].append(name)
    return {"sha256":p["sha256"], "soname":p["soname"], "needed":p["needed"],
            "elf_flags":p["elf_flags"], "load_alignments":p["load_alignments"],
            "relocations":p["relocations"], "dynamic_tags":p["dynamic_tags"],
            "imports_by_subsystem":groups,
            "wired_api":sorted(WIRED & p["exports"]),
            "missing_wired_api":sorted(WIRED-p["exports"])}

def compare(reference, candidate, wireless=False):
    required=WIRED | (RADIO if wireless else set())
    missing=sorted(required-candidate["exports"])
    extra_imports=sorted(candidate["imports"]-reference["imports"])
    extra_deps=sorted(set(candidate["needed"])-set(reference["needed"]))
    removed_deps=sorted(set(reference["needed"])-set(candidate["needed"]))
    tags=sorted(set(candidate["dynamic_tags"])-set(reference["dynamic_tags"]))
    relocs=sorted(set(candidate["relocations"])-set(reference["relocations"]))
    blockers=[]
    if missing: blockers.append("missing required HMI API")
    if removed_deps: blockers.append("missing wired provider dependencies")
    if candidate["soname"] not in ("libcicaa.so","libcicaa.experimental.so"):
        blockers.append("unexpected SONAME")
    if candidate["load_alignments"] != reference["load_alignments"]:
        blockers.append("different load alignment")
    if candidate["linux_versions"]: blockers.append("Linux symbol version dependency")
    if tags: blockers.append("new dynamic tags")
    if relocs: blockers.append("new relocation types")
    if extra_deps or extra_imports:
        blockers.append("new dependencies/imports require provider and ABI review")
    return {"missing_api":missing,"new_imports":extra_imports,
            "new_dependencies":extra_deps,"removed_dependencies":removed_deps,
            "new_dynamic_tags":tags,"new_relocations":relocs,
            "elf_flag_difference":candidate["elf_flags"]!=reference["elf_flags"],
            "blockers":blockers,"reference_gate_passed":not blockers,
            "runtime_verified":False}

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference",type=Path,required=True)
    parser.add_argument("--candidate",type=Path)
    parser.add_argument("--wireless",action="store_true")
    parser.add_argument("--provider",type=Path,action="append",default=[])
    a=parser.parse_args()
    ref=profile(a.reference)
    result={"reference":baseline(ref),"runtime_verified":False}
    failed=bool(result["reference"]["missing_wired_api"])
    if a.candidate:
        result["comparison"]=compare(ref,profile(a.candidate),a.wireless)
        failed|=not result["comparison"]["reference_gate_passed"]
        if a.provider:
            result["provider_audit"]=audit(a.candidate,a.provider)
            failed|=not result["provider_audit"]["passed"]
    elif a.provider or a.wireless:
        parser.error("--provider/--wireless requires --candidate")
    print(json.dumps(result,indent=2))
    raise SystemExit(1 if failed else 0)

if __name__=="__main__":
    main()

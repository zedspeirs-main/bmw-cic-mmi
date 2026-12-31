#!/usr/bin/env python3
"""Portable, symbol-only snapshot of a field ABI (never the firmware itself).

The profile route is for CI compilation and interface comparison only. Local
binary-backed builds remain the stronger route. No profile proves the target
loader or hardware behaviour, nor the presence of uncollected providers.
"""
import argparse
import json
from pathlib import Path
from check_cic_imports import info, audit_profiles
from check_libcicaa_abi import profile

LIBC_SHA = "37cd08bc4322996713f71204eb4fa031bc55fcebf06aa45a94625700b72519f5"
BASE_SHA = "11a37ce29df5e09a25a40422cb7e63c7e04583d74f0e8669183918800c7fbbaa"
SCHEMA = "cic-sh4-field-abi-v1"

def public_fields(p):
    return {k: sorted(v) if isinstance(v,set) else v for k,v in p.items() if k != "path"}

def validate(libc,ref):
    if (libc["sha256"] != LIBC_SHA or ref["sha256"] != BASE_SHA or
        libc["kind"] != 3 or libc["soname"] != "libc.so.2" or
        ref["kind"] != 3 or ref["soname"] != "libcicaa.so"):
        raise ValueError("unrecognized field ABI")
    return libc,ref

def export(libc_path,reference_path):
    libc,ref=validate(info(libc_path),profile(reference_path))
    return {"schema":SCHEMA,"libc":public_fields(libc),"baseline":public_fields(ref)}

def load(path):
    doc=json.loads(path.read_text())
    if doc.get("schema")!=SCHEMA:raise ValueError("unrecognized ABI profile schema")
    libc,ref=doc["libc"],doc["baseline"]
    for entry in (libc,ref):
        for k in ("exports","imports"):
            if not isinstance(entry[k],list) or not all(isinstance(s,str) for s in entry[k]):
                raise ValueError("invalid symbol snapshot")
            entry[k]=set(entry[k])
        entry["path"]="metadata snapshot (no ELF bytes)"
    return validate(libc,ref)

def inputs(a,full_reference=True):
    if a.abi_profile:
        if a.libc or a.baseline:raise ValueError("select either actual ELF files or a CI ABI profile")
        libc,ref=load(a.abi_profile)
        return libc,ref,"FIELD_SYMBOL_PROFILE"
    if not a.libc or not a.baseline:raise ValueError("supply both --libc and --baseline, or --abi-profile")
    return (*validate(info(a.libc),profile(a.baseline) if full_reference else info(a.baseline)),"ACTUAL_FIELD_ELF")

def candidate_audit(candidate,libc,a):
    return audit_profiles(info(candidate),[libc]+[info(p) for p in (a.socket_lib,a.usb_lib) if p])

def add_args(p):
    p.add_argument("--libc",type=Path)
    p.add_argument("--baseline",type=Path)
    p.add_argument("--abi-profile",type=Path,help="symbol-only CI profile, not a runtime validation")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--libc",type=Path,required=True)
    p.add_argument("--baseline",type=Path,required=True)
    p.add_argument("--out",type=Path,required=True)
    a=p.parse_args()
    with a.out.open("x") as f:json.dump(export(a.libc,a.baseline),f,indent=2);f.write("\n")

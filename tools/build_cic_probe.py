#!/usr/bin/env python3
"""Build a standalone experimental QNX SH4 capability probe without SDK."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import tempfile
from check_cic_imports import audit

ROOT = Path(__file__).resolve().parent
IMPORTS = {"_init_libc", "_exit", "open", "close", "read", "write", "dlopen", "dlsym"}

def run(*a):
    return subprocess.check_output([str(x) for x in a], text=True)

def validate(path, prefix, expected_imports=IMPORTS):
    raw = path.read_bytes()
    if raw[:7] != b"\x7fELF\x01\x01\x01" or struct.unpack_from("<HH", raw, 16) != (2, 42):
        raise ValueError("not little-endian SH executable")
    if struct.unpack_from("<I",raw,36)[0] != 9:
        raise ValueError("not EF_SH4")
    ph = run(prefix+"readelf","-lW",path)
    dy = run(prefix+"readelf","-dW",path)
    sym = run(prefix+"nm","-D","-u",path)
    if "/usr/lib/ldqnx.so.2" not in ph or re.findall(r"\(NEEDED\).*?\[([^\]]+)\]",dy)!=["libc.so.2"]:
        raise ValueError("unexpected loader or dependencies")
    if "(HASH)" not in dy or any(x in dy for x in ("GNU_HASH","TEXTREL","RUNPATH","RPATH","INIT_ARRAY","RELR")):
        raise ValueError("unexpected dynamic tags")
    actual=set(line.split()[-1] for line in sym.splitlines() if line.strip())
    if actual != expected_imports or "GLIBC" in run(prefix+"readelf","-VW",path):
        raise ValueError("unexpected imports: "+str(actual))
    relocs=sorted(set(re.findall(r"\bR_SH_\w+",run(prefix+"readelf","-rW",path))))
    if relocs!=["R_SH_JMP_SLOT"]:
        raise ValueError("unexpected relocations: "+str(relocs))
    if not all(line.split()[-1]=="0x1000" for line in ph.splitlines() if line.strip().startswith("LOAD ")):
        raise ValueError("unexpected load alignment")
    return {"sha256":hashlib.sha256(raw).hexdigest(),"imports":sorted(actual),
            "dynamic_tags":sorted(set(re.findall(r"\(([A-Z_0-9]+)\)",dy))),
            "relocations":relocs,"interpreter":"/usr/lib/ldqnx.so.2","load_alignment":4096,
            "runtime_verified":False,"status":"standalone experimental diagnostic"}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--prefix",default="sh4-linux-gnu-")
    p.add_argument("--cc",default="sh4-linux-gnu-gcc")
    p.add_argument("--out",type=Path,required=True)
    p.add_argument("--libc",type=Path,help="Actual private QNX libc dump for loader import audit")
    p.add_argument("--usb-passive",action="store_true",help="Passive field ABI enumeration")
    p.add_argument("--baseline",type=Path,help="Private known-good libcicaa.so")
    a=p.parse_args()
    imports=IMPORTS
    source="probe.c"
    if a.usb_passive:
        if not a.baseline or hashlib.sha256(a.baseline.read_bytes()).hexdigest()!="11a37ce29df5e09a25a40422cb7e63c7e04583d74f0e8669183918800c7fbbaa":
            p.error("passive USB ABI requires the exact known field baseline")
        if not a.libc:p.error("passive USB ABI requires actual target libc")
        source="usb_passive.c"
        imports={"_init_libc","_exit","write","dlopen","dlsym","memcpy"}
    if a.out.exists():p.error("output must be a new directory")
    with tempfile.TemporaryDirectory() as td:
        t=Path(td)
        run(a.cc,"-m4","-ml","-Wa,--isa=sh4","-std=c99","-Os","-ffreestanding","-fno-builtin",
            "-fno-stack-protector","-fno-pic","-fno-pie","-fno-unwind-tables",
            "-fno-asynchronous-unwind-tables","-Wall","-Wextra","-Werror",
            "-c",ROOT/"cic-probe"/source,"-o",t/"probe.o")
        # Only this isolated executable uses the field-proven _exit startup.
        # Preserve the historical core smoke reproduction source.
        (t/"start.S").write_text((ROOT/"cic-probe/start.S").read_text().replace(".long exit",".long _exit"))
        run(a.prefix+"as","-little","--isa=sh4","-o",t/"start.o",t/"start.S")
        # Link-time trap only. Never copy it to the output or target.
        (t/"stub.S").write_text(".text\n"+"\n".join(
            f".global {s}\n.type {s},@function\n{s}:\n trapa #0\n.size {s},.-{s}" for s in sorted(imports))+"\n")
        run(a.prefix+"as","-little","--isa=sh4","-o",t/"stub.o",t/"stub.S")
        run(a.prefix+"ld","-EL","-shared","--hash-style=sysv","-soname","libc.so.2","-o",t/"libc.so.2",t/"stub.o")
        exe=t/"cic-probe"
        run(a.prefix+"ld","-EL","--hash-style=sysv","-z","norelro","-z","nocombreloc",
            "-z","max-page-size=4096","-z","common-page-size=4096","-z","now",
            "--dynamic-linker=/usr/lib/ldqnx.so.2","-Ttext-segment=0x08040000",
            "-e","_start","-o",exe,t/"start.o",t/"probe.o",t/"libc.so.2")
        report=validate(exe,a.prefix,imports)
        if a.libc:
            report["actual_libc_audit"]=audit(exe,[a.libc])
            if not report["actual_libc_audit"]["passed"]:raise ValueError("actual libc import audit failed")
        a.out.mkdir(parents=True)
        dest=a.out/("cic-usb-passive" if a.usb_passive else "cic-probe")
        dest.write_bytes(exe.read_bytes())
        dest.chmod(0o755)
        (a.out/"probe-abi.json").write_text(json.dumps(report,indent=2)+"\n")
        print(json.dumps(report,indent=2))

if __name__=="__main__":
    main()

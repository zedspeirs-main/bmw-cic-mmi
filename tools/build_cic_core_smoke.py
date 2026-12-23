#!/usr/bin/env python3
"""Build standalone QNX core loader smoke plus an encoded USB test package."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
import zipfile

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"aa/tools"))
from encdec_sh import transform
from build_portable_core import build as build_core

def run(*a):
    return subprocess.check_output([str(x) for x in a],text=True)

def cksum(path):
    return " ".join(run("cksum",path).split()[:2])

IMPORTS={"_init_libc","exit","write","dlopen","dlsym"}

def runner(cc,prefix,t):
    p=ROOT/"tools/cic-probe"
    run(cc,"-m4","-ml","-Wa,--isa=sh4","-std=c99","-Os","-ffreestanding","-fno-builtin",
        "-fno-pic","-fno-pie","-fno-stack-protector","-fno-unwind-tables",
        "-fno-asynchronous-unwind-tables","-Wall","-Wextra","-Werror",
        "-I"+str(ROOT/"aa/src/libcicaa"),"-I"+str(ROOT/"cpl/src"),
        "-c",p/"core_smoke.c","-o",t/"smoke.o")
    run(prefix+"as","-little","--isa=sh4","-o",t/"start.o",p/"start.S")
    # Link-only trap library, never included in the ZIP.
    (t/"stub.S").write_text(".text\n"+"\n".join(f".global {s}\n.type {s},@function\n{s}:\n trapa #0" for s in sorted(IMPORTS))+"\n")
    run(prefix+"as","-little","--isa=sh4","-o",t/"stub.o",t/"stub.S")
    run(prefix+"ld","-EL","-shared","--hash-style=sysv","-soname","libc.so.2","-o",t/"libc.so.2",t/"stub.o")
    exe=t/"cic-core-smoke"
    run(prefix+"ld","-EL","--hash-style=sysv","-z","norelro","-z","nocombreloc",
        "-z","max-page-size=4096","-z","common-page-size=4096","-z","now",
        "--dynamic-linker=/usr/lib/ldqnx.so.2","-Ttext-segment=0x08040000",
        "-e","_start","-o",exe,t/"start.o",t/"smoke.o",t/"libc.so.2")
    raw=exe.read_bytes()
    if raw[:7]!=b"\x7fELF\x01\x01\x01" or struct.unpack_from("<HH",raw,16)!=(2,42) or struct.unpack_from("<I",raw,36)[0]!=9:
        raise ValueError("invalid SH4 executable")
    actual=set(l.split()[-1] for l in run(prefix+"nm","-D","-u",exe).splitlines() if l.strip())
    dyn=run(prefix+"readelf","-dW",exe)
    if actual!=IMPORTS or re.findall(r"\(NEEDED\).*?\[([^\]]+)\]",dyn)!=["libc.so.2"] or "GLIBC" in run(prefix+"readelf","-VW",exe):
        raise ValueError("unexpected loader-facing dependency")
    if "/usr/lib/ldqnx.so.2" not in run(prefix+"readelf","-lW",exe):
        raise ValueError("unexpected interpreter")
    return exe

def package(out,exe,dso,report):
    if out.exists():raise ValueError("output must be a fresh path")
    p=ROOT/"tools/cic-probe"
    plain=(p/"usb_core_smoke.sh").read_text().replace("@RUNNER_CKSUM@",cksum(exe)).replace("@DSO_CKSUM@",cksum(dso))
    encoded=transform(plain.encode())
    files={"copie_scr.sh":encoded,
           "CICSMOKE/START.TXT":b"CIC-MMI-CORE-SMOKE-v1\n",
           "CICSMOKE/cic-core-smoke":exe.read_bytes(),
           "CICSMOKE/libcic_protocol.experimental.so":dso.read_bytes(),
           "CICSMOKE/ABI-REPORT.JSON":report.read_bytes(),
           "CICDIAG/START.TXT":b"CIC-MMI-DIAG-1\n",
           "CICDIAG/inventory.sh":(p/"usb_inventory.sh").read_bytes(),
           "OLVASS_EL.txt":(p/"SMOKE-OLVASS-EL.txt").read_bytes()}
    with zipfile.ZipFile(out,"x",zipfile.ZIP_DEFLATED) as z:
        for name,data in files.items():
            entry=zipfile.ZipInfo(name,date_time=(2026,1,1,0,0,0))
            entry.compress_type=zipfile.ZIP_DEFLATED;z.writestr(entry,data)
    with zipfile.ZipFile(out) as z:
        assert not z.testzip() and all(z.read(n)==data for n,data in files.items())
    print("ZIP SHA256",hashlib.sha256(out.read_bytes()).hexdigest())

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc",default="sh4-linux-gnu-gcc")
    p.add_argument("--prefix",default="sh4-linux-gnu-")
    p.add_argument("--mbedtls",type=Path,default=ROOT/"aa/third_party/mbedtls")
    p.add_argument("--qemu",help="Optional core emulation tests")
    p.add_argument("--out",type=Path,required=True)
    a=p.parse_args()
    with tempfile.TemporaryDirectory() as td:
        t=Path(td)
        core=t/"core"
        build_core(argparse.Namespace(cc=a.cc,prefix=a.prefix,mbedtls=a.mbedtls,out=core,qemu=a.qemu))
        exe=runner(a.cc,a.prefix,t)
        package(a.out,exe,core/"libcic_protocol.experimental.so",core/"abi-report.json")
if __name__=="__main__":main()

#!/usr/bin/env python3
"""Real SDK-free SH4 protocol/crypto DSO; no QNX-specific OS or USB ABI."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
A=ROOT/"aa/src/libcicaa"
C=ROOT/"cpl/src"
P=ROOT/"tools/portable-core"
SOURCES=[
    A/"aa_wl_bootstrap.c",A/"aa_wl_worker.c",
    C/"radio_service/bt_pairing.c",C/"radio_service/cp_byte_bridge.c",
    C/"bt/bt_sdp.c",C/"wireless/cp_ap_profile.c",C/"wireless/ap_wpa2.c",
    C/"net/ncm.c",P/"protocol_log.c",
]
CRYPTO=("aes","md","sha1","platform_util","constant_time")
ALLOWED={"calloc","free","malloc","memcmp","memcpy","memmove","memset","strlen","strcmp","strncmp"}
EXPORTS=("aa_wl_*","bt_pair_*","bt_sdp_*","cp_byte_bridge_*","cp_ap_*","ap_wpa2_*","ncm_*")

def run(*args):
    return subprocess.check_output([str(x) for x in args],text=True)

def imports(prefix,path,dynamic=False):
    return {l.split()[-1] for l in run(prefix+"nm",*(["-D"] if dynamic else []),"-u",path).splitlines() if l.strip()}

def build(a):
    if a.out.exists():raise ValueError("use a new output directory")
    m=a.mbedtls.resolve()
    if not (m/"library/aes.c").is_file():raise ValueError("initialize pinned mbed TLS submodule")
    sources=SOURCES+[m/"library"/(name+".c") for name in CRYPTO]
    flags=["-m4","-ml","-Wa,--isa=sh4","-std=c99","-Os","-fPIC",
           "-ffreestanding","-fno-builtin","-fno-stack-protector",
           "-fno-unwind-tables","-fno-asynchronous-unwind-tables",
           "-U_FORTIFY_SOURCE","-Wall","-Wextra","-Werror",
           '-DMBEDTLS_CONFIG_FILE="crypto_config.h"']
    flags+=["-I"+str(x) for x in (P,A,C,C/"common",C/"radio_service",m/"include",m/"library")]
    with tempfile.TemporaryDirectory() as td:
        t=Path(td);objs=[]
        for i,source in enumerate(sources):
            o=t/f"{i}.o";run(a.cc,*flags,"-c",source,"-o",o);objs.append(o)
        # All compiler support is compiled SH4 code, not target ABI stubs.
        libgcc=run(a.cc,"-m4","-ml","-print-libgcc-file-name").strip()
        combined=t/"combined.o"
        run(a.prefix+"ld","-EL","-r","-o",combined,*objs,libgcc)
        required=imports(a.prefix,combined)-{"_GLOBAL_OFFSET_TABLE_"}
        if not required<=ALLOWED:
            raise ValueError(f"nonportable imports: {sorted(required-ALLOWED)}")
        asm=t/"stub.S";asm.write_text(".text\n"+"\n".join(
            f".global {s}\n.type {s},@function\n{s}:\n trapa #0\n.size {s},.-{s}"
            for s in sorted(required))+"\n")
        run(a.prefix+"as","-little","--isa=sh4","-o",t/"stub.o",asm)
        run(a.prefix+"ld","-EL","-shared","--hash-style=sysv","-soname","libc.so.2","-o",t/"libc.so.2",t/"stub.o")
        script=t/"exports.map"
        script.write_text("{global: "+"; ".join(EXPORTS)+"; local: *;};\n")
        name="libcic_protocol.experimental.so";so=t/name
        run(a.prefix+"ld","-EL","-shared","--hash-style=sysv","-z","norelro","-z","nocombreloc",
            "-z","max-page-size=4096","-z","common-page-size=4096","-z","defs","-Bsymbolic",
            "-soname",name,"--version-script",script,"-o",so,combined,t/"libc.so.2")
        raw=so.read_bytes()
        if raw[:7]!=b"\x7fELF\x01\x01\x01" or struct.unpack_from("<HH",raw,16)!=(3,42) or struct.unpack_from("<I",raw,36)[0]!=9:
            raise ValueError("not little-endian SH4 DSO")
        dynamic=run(a.prefix+"readelf","-dW",so)
        if re.findall(r"\(NEEDED\).*?\[([^\]]+)\]",dynamic)!=["libc.so.2"] or "(HASH)" not in dynamic or any(x in dynamic for x in ("GNU_HASH","TEXTREL","RUNPATH","RPATH","INIT_ARRAY","RELR")):
            raise ValueError("unexpected loader metadata")
        actual=imports(a.prefix,so,True)
        if actual!=required or "GLIBC" in run(a.prefix+"readelf","-VW",so):
            raise ValueError("unexpected imports or Linux symbol versions")
        # Confirm actual exports and only portable APIs (no hidden crypto/logger).
        exported={l.split()[-1] for l in run(a.prefix+"nm","-D","--defined-only",so).splitlines() if l.strip()}
        import fnmatch
        if not {"aa_wl_run","ap_wpa2_pbkdf2_pmk","cp_byte_bridge_step"}<=exported or any(not any(fnmatch.fnmatch(x,p) for p in EXPORTS) for x in exported):
            raise ValueError("unexpected exports: "+str(exported))
        tests=[]
        if a.qemu:
            # Test the exact combined SH4 objects using a separate Linux
            # static test runner. Never label that runner or libc as QNX.
            cases=[
                ("wpa2",P/"test_wpa2.c",[],[]),
                ("aa-bootstrap",ROOT/"aa/tests/test_aa_wl_bootstrap.c",[],[]),
                ("aa-worker",ROOT/"aa/tests/test_aa_wl_worker.c",[],[]),
                ("bridge",ROOT/"cpl/tests/test_byte_bridge.c",[C/"radio_service/cp_local_byte_io.c"],[]),
                ("ap-profile-dhcp",ROOT/"cpl/tests/test_ap_profile_dhcp.c",[C/"net/cp_dhcpd.c"],["-DCP_DHCPD_PACKET_ONLY"]),
            ]
            for test_name,test,extra,defs in cases:
                exe=t/(test_name+".linux-sh4")
                run(a.cc,"-m4","-ml","-std=gnu99","-static","-Os","-pthread",
                    "-D_POSIX_C_SOURCE=200809L","-Wall","-Wextra","-Werror",
                    *["-I"+str(x) for x in (P,A,C,C/"radio_service",C/"common")],
                    *defs,test,*extra,combined,"-o",exe)
                output=subprocess.check_output([a.qemu,str(exe)],text=True,timeout=60)
                print(test_name+": "+output.strip())
                tests.append({"name":test_name,"output":output.strip(),"platform":"Linux SH4 QEMU"})
        a.out.mkdir(parents=True)
        (a.out/name).write_bytes(raw)
        report={"sha256":hashlib.sha256(raw).hexdigest(),"compiler":run(a.cc,"--version").splitlines()[0],
                "imports":sorted(actual),"exports":sorted(exported),"relocations":sorted(set(re.findall(r"\bR_SH_\w+",run(a.prefix+"readelf","-rW",so)))),
                "source_count":len(sources),"emulation_tests":tests,"runtime_verified":False,"status":"EXPERIMENTAL_NOT_FOR_DEPLOYMENT"}
        (a.out/"abi-report.json").write_text(json.dumps(report,indent=2)+"\n")
        print(json.dumps(report,indent=2))
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc",default="sh4-linux-gnu-gcc")
    p.add_argument("--prefix",default="sh4-linux-gnu-")
    p.add_argument("--mbedtls",type=Path,default=ROOT/"aa/third_party/mbedtls")
    p.add_argument("--qemu",help="Optional qemu-sh4 executable for Linux SH4 regression of exact portable objects")
    p.add_argument("--out",type=Path,required=True)
    build(p.parse_args())

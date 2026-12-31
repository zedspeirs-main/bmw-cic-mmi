#!/usr/bin/env python3
"""Build standalone experimental QNX 6.3.2 SH4 radio processes, no SDK.
Only link-time trap stubs are generated. Never distribute those as libraries.
The actual CIC must supply libc, libsocket and libusbdi at runtime.
"""
import argparse
from pathlib import Path
import json
import re
import struct
import tempfile
from build_radio_sh4 import (ROOT,C,ABI,ALLOWED,USB_LIBC,USB_IMPORTS,ENGINE_LIBC,run,symbols)
from build_radio_service import provider_sources,SUPERVISOR,PAIR
from check_cic_imports import info,audit
from field_abi_profile import inputs,add_args,candidate_audit

SOCKET_IMPORTS={"socketpair","getpeername","getsockopt","send","recv"}
POSIX_IMPORTS={"_exit","_init_libc","open","close","read","write","fcntl",
               "poll","stat64","lstat64","fstat64","geteuid","access","mkstemp",
               "fchmod","fsync","link","unlink","rename","sigaction","sigemptyset",
               "sigaddset","sigprocmask","signal","kill","waitpid","fork","execv",
               "pipe","sysconf","lseek","strcpy","strrchr","isatty","tcflush","__divdi3","__moddi3","__umoddi3"}
def build(a):
    if a.out.exists():raise ValueError("use a new output directory")
    if a.compile_only:
        if a.libc or a.baseline or a.abi_profile or a.socket_lib or a.usb_lib:
            raise ValueError("compile-only mode does not consume ABI inputs")
    else:
        libc,baseline,abi_source=inputs(a,False)
    inc=run(a.cc,"-print-file-name=include").strip()
    flags=["-m4","-ml","-Wa,--isa=sh4","-std=c99","-Os","-fPIC","-mdiv=call-div1",
           "-ffreestanding","-fno-builtin","-fno-stack-protector","-fno-unwind-tables",
           "-fno-asynchronous-unwind-tables","-nostdinc","-isystem",inc,
           "-Wall","-Wextra","-Werror","-D__QNX__","-DCIC_SDK_FREE_USB",
           "-DCP_RADIO_AP_ONLY","-DCP_RADIO_STANDALONE_SIGPIPE",
           '-DMBEDTLS_CONFIG_FILE="crypto_config.h"']
    flags+=["-I"+str(p) for p in (ABI,C,C/"common",ROOT/"tools/portable-core",C/"lwip_port",
            C/"radio_service",ROOT/"shared",ROOT/"cpl/third_party/lwip/src/include",
            a.mbedtls/"include",a.mbedtls/"library")]
    # Use the same pinned radio engine sources as the DSO, plus its real
    # IPC, projection listener, bond store and session entry point.
    programs={"cic_radio_provider":[p for p in provider_sources(a.mbedtls.resolve()) if p.name!="cp_log.c"]
              +[ROOT/"tools/portable-core/protocol_log.c"],
              "cic_radio_supervisor":SUPERVISOR+[ROOT/"shared/radio_seed.c",ABI/"aa_zeroize.c"]+
                  [a.mbedtls/"library"/(n+".c") for n in ("md","sha1","sha256","constant_time","platform_util")],
              "cic_radio_pair":[p for p in PAIR if p.name!="cp_log.c"]+[ROOT/"tools/portable-core/protocol_log.c"]}
    result={}
    with tempfile.TemporaryDirectory() as td:
        t=Path(td)
        for name,sources in programs.items():
            w=t/name;w.mkdir()
            objs=[]
            for i,source in enumerate(sources):
                obj=w/f"{i}.o"
                extra=["-Wno-unused-parameter","-Wno-unused-variable"] if "third_party/lwip" in str(source) else []
                if name.endswith("supervisor"):
                    extra+=["-DCIC_RADIO_SEEDED_ENTROPY","-DMBEDTLS_SHA256_C"]
                run(a.cc,*flags,*extra,"-c",source,"-o",obj);objs.append(obj)
            for source in ("start.S","div32.S"):
                obj=w/(source+".o")
                run(a.prefix+"as","-little","--isa=sh4","-o",obj,ABI/source);objs.append(obj)
            combined=w/"combined.o"
            run(a.prefix+"ld","-EL","-r","-o",combined,*objs)
            required=symbols(a.prefix,combined)-{"_GLOBAL_OFFSET_TABLE_"}
            if a.compile_only:
                result[name]={"imports_unvalidated":sorted(required),"sources":len(sources)}
                continue
            allowed=ALLOWED|USB_LIBC|ENGINE_LIBC|USB_IMPORTS|SOCKET_IMPORTS|POSIX_IMPORTS
            if required-allowed:raise ValueError(f"{name}: unexpected imports {sorted(required-allowed)}")
            groups={"libc.so.2":required-USB_IMPORTS-SOCKET_IMPORTS,
                    "libsocket.so.2":required&SOCKET_IMPORTS,
                    "libusbdi.so.2":required&USB_IMPORTS}
            if groups["libc.so.2"]-libc["exports"]:
                raise ValueError(f"{name}: missing libc {sorted(groups['libc.so.2']-libc['exports'])}")
            if groups["libusbdi.so.2"]-baseline["imports"]-{"usbd_setup_interrupt"}:
                raise ValueError("unexpected USB imports")
            stubs=[]
            for soname,imports in groups.items():
                if not imports:continue
                stub=w/(soname+".S")
                stub.write_text(".text\n"+"\n".join(f".global {s}\n.type {s},@function\n{s}:\n trapa #0\n.size {s},.-{s}" for s in sorted(imports))+"\n")
                obj=w/(soname+".o")
                run(a.prefix+"as","-little","--isa=sh4","-o",obj,stub)
                so=w/soname
                run(a.prefix+"ld","-EL","-shared","--hash-style=sysv","-soname",soname,"-o",so,obj)
                stubs.append(so)
            exe=t/(name+".experimental")
            run(a.prefix+"ld","-EL","--hash-style=sysv","-z","norelro","-z","nocombreloc",
                "-z","max-page-size=4096","-z","common-page-size=4096","-z","defs",
                "--dynamic-linker=/usr/lib/ldqnx.so.2","-Ttext-segment=0x08040000",
                "-e","_start","-o",exe,combined,*stubs)
            d=info(exe); raw=exe.read_bytes()
            if d["kind"]!=2 or struct.unpack_from("<I",raw,36)[0]!=9 or d["imports"]!=required:
                raise ValueError("wrong binary or import set")
            dy=run(a.prefix+"readelf","-dW",exe)
            ph=run(a.prefix+"readelf","-lW",exe)
            if set(d["needed"])!={g for g,v in groups.items() if v} or "(HASH)" not in dy or any(x in dy for x in ("GNU_HASH","TEXTREL","RUNPATH","RPATH","INIT_ARRAY","RELR")):
                raise ValueError("incompatible dynamic metadata")
            if "/usr/lib/ldqnx.so.2" not in ph or not all(l.split()[-1]=="0x1000" for l in ph.splitlines() if l.strip().startswith("LOAD ")):
                raise ValueError("wrong loader or page alignment")
            relocs=set(re.findall(r"\bR_SH_\w+",run(a.prefix+"readelf","-rW",exe)))
            if relocs-{"R_SH_JMP_SLOT","R_SH_GLOB_DAT","R_SH_RELATIVE"}:
                raise ValueError(f"{name}: unsupported relocations {sorted(relocs)}")
            syms=symbols(a.prefix,exe,False,False)
            expected=({"cp_radio_start","cp_radio_ipc_attach","cp_projection_listener_open",
                       "rtl8821c_start_ap","bt_stack_start_service","lwip_socket"} if name.endswith("provider") else ({"main","bt_pair_run","bt_pair_store_enroll"} if name.endswith("pair") else {"main"}))
            if not expected<=syms:raise ValueError("missing program implementation")
            if {"cicplay_start","cp_ctrl_start"}&syms:raise ValueError("legacy radio owner linked")
            libs=[p for p in (a.socket_lib,a.usb_lib) if p]
            ar=candidate_audit(exe,libc,a)
            # If a supplied provider cannot resolve imports, fail the build.
            if any(info(p)["soname"] not in groups for p in libs):raise ValueError("unexpected provider SONAME")
            for p in libs:
                lib=info(p)
                if groups[lib["soname"]]-lib["exports"]:raise ValueError("supplied provider lacks imports")
            result[name]={"size":len(raw),"sha256":d["sha256"],"sources":len(sources),
                          "imports":{k:sorted(v) for k,v in groups.items()},
                          "target_libc_audit_passed":abi_source=="ACTUAL_FIELD_ELF","libc_symbol_check_passed":True,"target_full_audit_passed":ar["passed"] and abi_source=="ACTUAL_FIELD_ELF",
                          "missing_provider_libraries":ar["missing_libraries"],
                          "relocations":sorted(relocs)}
        a.out.mkdir(parents=True)
        if a.compile_only:
            for name in programs:
                (a.out/(name+".o")).write_bytes((t/name/"combined.o").read_bytes())
            (a.out/"object-report.json").write_text(json.dumps({
                "status":"RELOCATABLE_OBJECT_ONLY_NOT_FOR_INSTALLATION","target_runtime_verified":False,
                "programs":result},indent=2)+"\n")
            return
        for name in programs:
            p=t/(name+".experimental");(a.out/p.name).write_bytes(p.read_bytes())
        report={"status":"EXPERIMENTAL_NOT_FOR_DEPLOYMENT","target_runtime_verified":False,
                "libc_sha256":libc["sha256"],"abi_source":abi_source,"programs":result}
        (a.out/"abi-report.json").write_text(json.dumps(report,indent=2)+"\n")
        print(json.dumps(report,indent=2))

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc",default="sh4-linux-gnu-gcc")
    p.add_argument("--prefix",default="sh4-linux-gnu-")
    add_args(p)
    p.add_argument("--compile-only",action="store_true",help="emit relocatable SH4 objects, not executables")
    p.add_argument("--mbedtls",type=Path,default=ROOT/"aa/third_party/mbedtls")
    p.add_argument("--socket-lib",type=Path)
    p.add_argument("--usb-lib",type=Path)
    p.add_argument("--out",type=Path,required=True)
    build(p.parse_args())

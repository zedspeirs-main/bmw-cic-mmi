#!/usr/bin/env python3
"""Experimental standalone build of the actual AA backend + GAL + TLS for CIC SH4.
No SDK or runtime stub libraries included. Never install this build on a CIC blindly."""
import argparse
import importlib.util
import json
from pathlib import Path
import re
import struct
import tempfile
from build_radio_sh4 import ROOT,ABI,run,symbols,USB_IMPORTS
from build_radio_process_sh4 import SOCKET_IMPORTS
from check_cic_imports import info,audit
from check_libcicaa_abi import profile,compare,WIRED,RADIO
from field_abi_profile import inputs,add_args,candidate_audit
A=ROOT/"aa/src/libcicaa"
AA=ROOT/"aa"
PAIR={"cicaa_pair_begin","cicaa_pair_poll","cicaa_pair_confirm","cicaa_pair_cancel"}

def build(a):
    if a.out.exists():raise ValueError("use a new output directory")
    if a.compile_only:
        if a.libc or a.baseline or a.abi_profile or a.socket_lib or a.usb_lib:
            raise ValueError("compile-only mode does not consume ABI inputs")
    else:
        libc,ref,abi_source=inputs(a)
    inc=run(a.cc,"-print-file-name=include").strip()
    flags=["-m4","-ml","-Wa,--isa=sh4","-mdiv=call-div1","-std=c99","-Os","-fPIC",
        "-ffreestanding","-fno-builtin","-fno-stack-protector","-fno-unwind-tables",
        "-fno-asynchronous-unwind-tables","-nostdinc","-isystem",inc,
        "-ffunction-sections","-fdata-sections","-Wall","-Wextra","-Werror=implicit-function-declaration",
        "-D__QNX__","-DCICAA_SDK_FREE","-DCICAA_EXPERIMENTAL_RADIO",
        '-DMBEDTLS_CONFIG_FILE="aa_crypto_config.h"']
    flags+=["-I"+str(p) for p in (ABI,A,AA/"src/common",ROOT/"shared",a.mbedtls/"include",a.mbedtls/"library")]
    names="aa_core aa_usb_qnx cicaa aa_video aa_video_native aa_tcp aa_wl_bootstrap aa_wl_worker aa_radio_ipc aa_radio_projection aa_radio_runtime aa_radio_launcher aa_pair_ui".split()
    exports=WIRED|RADIO|PAIR
    store_sources=[]
    if a.phone_manager:
        flags+=["-DCICAA_PHONE_MANAGER","-I"+str(ROOT/"cpl/src"),"-I"+str(ROOT/"cpl/src/radio_service")]
        names+=["aa_phone_manage"]
        store_sources=[ROOT/"cpl/src/radio_service/bt_pair_store.c"]
        exports|={"cicaa_phone_snapshot_v1","cicaa_phone_change_v1","cicaa_phone_name_v1","cicaa_phone_display_v1","cicaa_phone_display_name_v1"}
    with tempfile.TemporaryDirectory() as td:
        t=Path(td)
        spec=importlib.util.spec_from_file_location("aa_sdk_build",AA/"tools/build.py")
        module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
        patched=module.patched_sources(t,a.mbedtls)
        sources=[patched.get(p.name,p) for p in sorted((a.mbedtls/"library").glob("*.c")) if p.name not in ("net_sockets.c","timing.c")]
        sources += store_sources+[A/(n+".c") for n in names]+[ABI/"aa_zeroize.c",ROOT/"shared/radio_seed.c"]
        objs=[]
        for i,p in enumerate(sources):
            o=t/f"{i}.o";run(a.cc,*flags,"-c",p,"-o",o);objs.append(o)
        for helper in ("div32.S","aa_helpers.S"):
            obj=t/(helper+".o");run(a.prefix+"as","-little","--isa=sh4","-o",obj,ABI/helper);objs.append(obj)
        combined=t/"combined.o";run(a.prefix+"ld","-EL","-r","-o",combined,*objs)
        required=symbols(a.prefix,combined)-{"_GLOBAL_OFFSET_TABLE_"}
        if a.compile_only:
            syms=symbols(a.prefix,combined,False,False)
            if not (exports|{"aa_session","aa_radio_runtime_open","mbedtls_ssl_handshake"})<=syms:
                raise ValueError("missing real AA implementation")
            a.out.mkdir(parents=True)
            (a.out/"aa-backend.o").write_bytes(combined.read_bytes())
            (a.out/"object-report.json").write_text(json.dumps({
                "status":"RELOCATABLE_OBJECT_ONLY_NOT_FOR_INSTALLATION","target_runtime_verified":False,
                "phone_manager":a.phone_manager,"imports_unvalidated":sorted(required)},indent=2)+"\n")
            return
        groups={"libc.so.2":required-USB_IMPORTS-SOCKET_IMPORTS,
                "libusbdi.so.2":required&USB_IMPORTS,"libsocket.so.2":required&SOCKET_IMPORTS}
        missing=groups["libc.so.2"]-libc["exports"]
        if missing:raise ValueError("unresolved actual libc imports: "+str(sorted(missing)))
        if groups["libusbdi.so.2"]-ref["imports"]:raise ValueError("USB imports absent from wired reference")
        stubs=[]
        for soname,imports in groups.items():
            if not imports:continue
            asm=t/(soname+".S")
            asm.write_text(".text\n"+"\n".join(f".global {s}\n.type {s},@function\n{s}:\n trapa #0\n.size {s},.-{s}" for s in sorted(imports))+"\n")
            o=t/(soname+".o");run(a.prefix+"as","-little","--isa=sh4","-o",o,asm)
            so=t/soname;run(a.prefix+"ld","-EL","-shared","--hash-style=sysv","-soname",soname,"-o",so,o);stubs.append(so)
        syms=symbols(a.prefix,combined,False,False)
        if not (exports|{"aa_session","aa_radio_runtime_open","mbedtls_ssl_handshake"})<=syms:
            raise ValueError("missing actual AA implementation")
        name="libcicaa.experimental.so";out=t/name
        script=t/"exports.map"
        script.write_text("{global: "+"; ".join(sorted(exports))+"; local: *;};\n")
        run(a.prefix+"ld","-EL","-shared","--hash-style=sysv","-z","norelro","-z","nocombreloc",
            "-z","max-page-size=4096","-z","common-page-size=4096","-z","defs","-Bsymbolic-functions","--gc-sections",
            "--version-script",script,"-soname",name,"-o",out,combined,*stubs)
        d=profile(out);raw=out.read_bytes()
        present=symbols(a.prefix,out,False,False)
        if not {"aa_session","aa_radio_runtime_open","mbedtls_ssl_handshake","radio_seed_generate"}<=present:
            raise ValueError("linked DSO discarded required code")
        if d["kind"]!=3 or d["elf_flags"]!=9 or d["load_alignments"]!=[4096] or d["linux_versions"]:
            raise ValueError("wrong SH4 DSO metadata")
        if d["exports"]!=exports:raise ValueError("bad public API")
        if set(d["dynamic_tags"])-set(ref["dynamic_tags"]) or set(d["relocations"])-set(ref["relocations"]):
            raise ValueError(f"new loader tags {set(d['dynamic_tags'])-set(ref['dynamic_tags'])} or relocations {set(d['relocations'])-set(ref['relocations'])}")
        actual={k:sorted(set(v)&d["imports"]) for k,v in groups.items()}
        for p in (a.socket_lib,a.usb_lib):
            if p:
                lib=info(p)
                if lib["soname"] not in actual or set(actual[lib["soname"]])-lib["exports"]:
                    raise ValueError("provider mismatch")
        ar=candidate_audit(out,libc,a)
        report={"status":"EXPERIMENTAL_NOT_FOR_DEPLOYMENT","target_runtime_verified":False,"phone_manager":a.phone_manager,"abi_source":abi_source,
                "sha256":d["sha256"],"size":len(raw),"sources":len(sources),
                "imports":actual,"exports":sorted(d["exports"]),"target_libc_audit_passed":abi_source=="ACTUAL_FIELD_ELF","libc_symbol_check_passed":True,
                "target_full_audit_passed":ar["passed"] and abi_source=="ACTUAL_FIELD_ELF","missing_provider_libraries":ar["missing_libraries"],
                "comparison":compare(ref,d,True),
                "wired_entropy_requires_real_random_device_or_provisioned_seed":True,"microphone_and_speech_disabled":True}
        a.out.mkdir(parents=True)
        (a.out/name).write_bytes(raw)
        (a.out/"abi-report.json").write_text(json.dumps(report,indent=2)+"\n")
        print(json.dumps(report,indent=2))

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc",default="sh4-linux-gnu-gcc")
    p.add_argument("--prefix",default="sh4-linux-gnu-")
    add_args(p)
    p.add_argument("--compile-only",action="store_true",help="emit a relocatable SH4 object, not a loadable DSO")
    p.add_argument("--mbedtls",type=Path,default=AA/"third_party/mbedtls")
    p.add_argument("--socket-lib",type=Path)
    p.add_argument("--usb-lib",type=Path)
    p.add_argument("--phone-manager",action="store_true")
    p.add_argument("--out",type=Path,required=True)
    build(p.parse_args())

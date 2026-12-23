#!/usr/bin/env python3
"""SDK-free QNX SH4 RTL8821CU driver DSO, optional experimental USB transport."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import tempfile
from check_cic_imports import audit, info

ROOT=Path(__file__).resolve().parents[1]
C=ROOT/"cpl/src"
ABI=ROOT/"tools/radio-sh4-abi"
SOURCES=[C/"wireless/rtl8821c.c",C/"wireless/rtl8821c_tables.c",C/"bt/bt_rtl_fw.c",
         ROOT/"tools/portable-core/protocol_log.c"]
ALLOWED={"fopen","fclose","fseek","ftell","fread","snprintf","malloc","free",
         "memcpy","memset","memcmp","nanosleep"}
NAME="libcic_radio_hw.experimental.so"
USB_NAME="libcic_radio_transport.experimental.so"
ENGINE_NAME="libcic_radio_engine.experimental.so"
USB_LIBC={"calloc","clock_gettime","memmove","pthread_cond_broadcast","pthread_cond_destroy",
          "pthread_cond_init","pthread_cond_timedwait","pthread_mutex_destroy","pthread_mutex_init",
          "pthread_mutex_lock","pthread_mutex_unlock"}
USB_IMPORTS={"usbd_abort_pipe","usbd_alloc","usbd_alloc_urb","usbd_attach","usbd_close_pipe",
             "usbd_connect","usbd_detach","usbd_device_descriptor","usbd_disconnect","usbd_free",
             "usbd_free_urb","usbd_interface_descriptor","usbd_io","usbd_open_pipe",
             "usbd_parse_descriptors","usbd_setup_bulk","usbd_setup_interrupt","usbd_setup_vendor",
             "usbd_urb_status"}

ENGINE_LIBC={"__get_errno_ptr","__udivdi3",
    "atoi","fgets","fprintf","isdigit","islower","isspace","isxdigit","mkdir",
    "pthread_attr_destroy","pthread_attr_init","pthread_attr_setdetachstate",
    "pthread_attr_setstacksize","pthread_cond_signal","pthread_cond_wait",
    "pthread_condattr_destroy","pthread_condattr_init","pthread_condattr_setclock",
    "pthread_create","pthread_equal","pthread_getspecific","pthread_join",
    "pthread_key_create","pthread_mutexattr_destroy","pthread_mutexattr_init",
    "pthread_mutexattr_settype","pthread_once","pthread_self","pthread_setspecific",
    "pthread_sigmask","sigfillset","sscanf","strcmp","strerror","strlen","strncmp","vsnprintf","abort"}
ENGINE_EXPORTS=("cp_wireless_start_ap","cp_wireless_stop","cp_wireless_ap_*",
    "cp_wireless_ssid","cp_wireless_passphrase","cp_wireless_bssid",
    "cp_wireless_ipv4","cp_wireless_ipv6","cp_wireless_channel",
    "bt_stack_start_service","bt_stack_stop","bt_stack_bd_addr","bt_stack_mac",
    "bt_stack_drop_link","cp_ap_*","bt_pair_*","cp_byte_bridge_*","lwip_socket",
    "lwip_bind","lwip_listen","lwip_accept","lwip_recv","lwip_send","lwip_close",
    "lwip_setsockopt","lwip_getsockopt","lwip_fcntl","lwip_getpeername","lwip_shutdown",
    "lwip_connect","lwip_select","lwip_poll")
def run(*a):
    return subprocess.check_output([str(x) for x in a],text=True)

def symbols(prefix,path,dynamic=False,undefined=True):
    return {l.split()[-1] for l in run(prefix+"nm",*(["-D"] if dynamic else []),
            *(["-u"] if undefined else ["--defined-only"]),path).splitlines() if l.strip()}

def build(a):
    if a.out.exists():raise ValueError("use a new output directory")
    if a.radio_engine:a.usb_transport=True
    name=ENGINE_NAME if a.radio_engine else (USB_NAME if a.usb_transport else NAME)
    sources=SOURCES+[C/"cic/usb_rtl8821cu_qnx.c"] if a.usb_transport else SOURCES
    allowed=ALLOWED | USB_LIBC | USB_IMPORTS if a.usb_transport else ALLOWED
    if a.usb_transport and not a.baseline:raise ValueError("--baseline is required for transport")
    if a.radio_engine:
        from build_radio_service import provider_sources
        # The QNX IPC/syscall boundary remains separate. These are all actual
        # AP+Bluetooth+lwIP sources, with no network or radio test doubles.
        excluded={"cp_radio_service_main.c","cp_log.c","cp_radio_ipc.c",
                  "cp_local_byte_io.c","bt_pair_store.c","cp_radio_session.c",
                  "cp_projection_listener.c"}
        sources=[p for p in provider_sources(a.mbedtls.resolve()) if p.name not in excluded]
        sources.append(ROOT/"tools/portable-core/protocol_log.c")
        allowed |= ENGINE_LIBC
    # Use GCC's own freestanding fixed-width types, no Linux userspace headers.
    inc=run(a.cc,"-print-file-name=include").strip()
    flags=["-m4","-ml","-Wa,--isa=sh4","-std=c99","-Os","-fPIC",
           "-ffreestanding","-fno-builtin","-fno-stack-protector","-fno-unwind-tables",
           "-fno-asynchronous-unwind-tables","-nostdinc","-isystem",inc,
           "-Wall","-Wextra","-Werror","-I"+str(ABI),"-I"+str(C/"common")]
    if a.usb_transport:flags+=["-D__QNX__","-DCIC_SDK_FREE_USB","-I"+str(C)]
    if a.radio_engine:
        flags+=["-mdiv=call-div1","-DCP_RADIO_AP_ONLY",'-DMBEDTLS_CONFIG_FILE="crypto_config.h"']
        flags+=["-I"+str(p) for p in (ROOT/"tools/portable-core",C/"lwip_port",
            C/"radio_service",ROOT/"shared",ROOT/"cpl/third_party/lwip/src/include",
            a.mbedtls/"include",a.mbedtls/"library")]
    with tempfile.TemporaryDirectory() as td:
        t=Path(td);objs=[]
        for i,source in enumerate(sources):
            o=t/f"{i}.o"
            # Pinned lwIP builds an unused IPv6 router-solicit routine with
            # this configuration; only those third-party warnings are relaxed.
            extra=["-Wno-unused-parameter","-Wno-unused-variable"] if "third_party/lwip" in str(source) else []
            run(a.cc,*flags,*extra,"-c",source,"-o",o);objs.append(o)
        if a.radio_engine:
            div=t/"div32.o"
            run(a.prefix+"as","-little","--isa=sh4","-o",div,ABI/"div32.S")
            objs.append(div)
        libgcc=run(a.cc,"-m4","-ml","-print-libgcc-file-name").strip()
        combined=t/"combined.o"
        # Link compiled compiler support when available, never stub a support routine.
        run(a.prefix+"ld","-EL","-r","-o",combined,*objs,*([libgcc] if Path(libgcc).is_file() else []))
        required=symbols(a.prefix,combined)-{"_GLOBAL_OFFSET_TABLE_"}
        if not required<=allowed:
            raise ValueError(f"unverified imports: {sorted(required-allowed)}")
        usb=required & USB_IMPORTS
        libc=required-usb
        baseline_missing=set()
        if a.usb_transport:
            baseline=info(a.baseline)
            if baseline["sha256"] != "11a37ce29df5e09a25a40422cb7e63c7e04583d74f0e8669183918800c7fbbaa":
                raise ValueError("unrecognized field AA baseline")
            if "libusbdi.so.2" not in baseline["needed"]:
                raise ValueError("baseline does not depend on libusbdi.so.2")
            baseline_missing=usb-baseline["imports"]
            if baseline_missing-{"usbd_setup_interrupt"}:
                raise ValueError(f"unexpected USB imports: {sorted(baseline_missing)}")
        def link_stub(soname,imports):
            asm=t/(soname+".S")
            asm.write_text(".text\n"+"\n".join(
                f".global {s}\n.type {s},@function\n{s}:\n trapa #0\n.size {s},.-{s}"
                for s in sorted(imports))+"\n")
            obj=t/(soname+".o")
            run(a.prefix+"as","-little","--isa=sh4","-o",obj,asm)
            run(a.prefix+"ld","-EL","-shared","--hash-style=sysv","-soname",soname,
                "-o",t/soname,obj)
            return t/soname
        stubs=[link_stub("libc.so.2",libc)]
        if usb:stubs.append(link_stub("libusbdi.so.2",usb))
        script=t/"exports.map"
        script.write_text("{global: rtl8821c_*; bt_rtl_*; "+
            ("cp_rtl_qnx_*; " if usb else "")+
            ("; ".join(ENGINE_EXPORTS)+"; " if a.radio_engine else "")+"local: *;};\n")
        so=t/name
        run(a.prefix+"ld","-EL","-shared","--hash-style=sysv","-z","norelro","-z","nocombreloc",
            "-z","max-page-size=4096","-z","common-page-size=4096","-z","defs","-Bsymbolic",
            "-soname",name,"--version-script",script,"-o",so,combined,*stubs)
        raw=so.read_bytes()
        if raw[:7]!=b"\x7fELF\x01\x01\x01" or struct.unpack_from("<HH",raw,16)!=(3,42) or struct.unpack_from("<I",raw,36)[0]!=9:
            raise ValueError("wrong SH4 ELF")
        dy=run(a.prefix+"readelf","-dW",so)
        if re.findall(r"\(NEEDED\).*?\[([^\]]+)\]",dy)!=(["libc.so.2","libusbdi.so.2"] if usb else ["libc.so.2"]) or "(HASH)" not in dy or any(x in dy for x in ("GNU_HASH","TEXTREL","RUNPATH","RPATH","INIT_ARRAY","RELR")):
            raise ValueError("incompatible loader metadata")
        if symbols(a.prefix,so,True)!=required:
            raise ValueError("changed imports")
        exports=symbols(a.prefix,so,True,False)
        import fnmatch
        if a.radio_engine and not {"cp_wireless_start_ap","bt_stack_start_service","lwip_socket","lwip_accept","cp_byte_bridge_step"}<=exports:
            raise ValueError("radio engine exports incomplete")
        if not {"rtl8821c_init_dir","rtl8821c_start_ap","rtl8821c_deinit",
                "bt_rtl_usb_load_dir","rtl8821c_parse_fw","bt_rtl_extract_patch"}<=exports or any(not (x.startswith(("rtl8821c_","bt_rtl_","cp_rtl_qnx_") if usb else ("rtl8821c_","bt_rtl_")) or (a.radio_engine and any(fnmatch.fnmatch(x,p) for p in ENGINE_EXPORTS))) for x in exports):
            raise ValueError("wrong export set")
        audited=False
        if usb:
            if not libc<=info(a.libc)["exports"]:
                raise ValueError(f"missing libc imports: {sorted(libc-info(a.libc)['exports'])}")
            if a.usb_lib:
                if info(a.usb_lib)["soname"]!="libusbdi.so.2":raise ValueError("wrong USB library SONAME")
                result=audit(so,[a.libc,a.usb_lib])
                if not result["passed"]:raise ValueError(f"target USB import audit failed: {result}")
                audited=True
            if not {"cp_rtl_qnx_open","cp_rtl_qnx_close","cp_rtl_qnx_watch_start"}<=exports:
                raise ValueError("transport exports incomplete")
        else:
            result=audit(so,[a.libc])
            if not result["passed"]:raise ValueError("actual CIC libc import audit failed")
        a.out.mkdir(parents=True)
        (a.out/name).write_bytes(raw)
        report={"sha256":hashlib.sha256(raw).hexdigest(),"size":len(raw),
            "imports":sorted(required),"exports":sorted(exports),
            "relocations":sorted(set(re.findall(r"\bR_SH_\w+",run(a.prefix+"readelf","-rW",so)))),
            "target_libc_sha256":hashlib.sha256(a.libc.read_bytes()).hexdigest(),
            "target_import_audit_passed":not bool(usb) or audited, "target_libc_import_audit_passed":True,"target_runtime_verified":False,
            "radio_engine_included":a.radio_engine,"source_count":len(sources),
            "usb_transport_included":bool(usb),"usb_provider_audited":audited,
            "usb_imports_present_in_baseline":sorted(usb-baseline_missing),
            "usb_imports_not_in_baseline":sorted(baseline_missing),
            "baseline_sha256":hashlib.sha256(a.baseline.read_bytes()).hexdigest() if a.usb_transport else None,"status":"EXPERIMENTAL_NOT_FOR_DEPLOYMENT"}
        (a.out/"abi-report.json").write_text(json.dumps(report,indent=2)+"\n")
        print(json.dumps(report,indent=2))

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc",default="sh4-linux-gnu-gcc")
    p.add_argument("--prefix",default="sh4-linux-gnu-")
    p.add_argument("--libc",type=Path,required=True)
    p.add_argument("--out",type=Path,required=True)
    p.add_argument("--usb-transport",action="store_true")
    p.add_argument("--baseline",type=Path)
    p.add_argument("--radio-engine",action="store_true",help="include AP, Bluetooth and lwIP, excluding process/IPC boundary")
    p.add_argument("--mbedtls",type=Path,default=ROOT/"aa/third_party/mbedtls")
    p.add_argument("--usb-lib",type=Path,help="optional actual target libusbdi.so.2 dump for full import audit")
    build(p.parse_args())

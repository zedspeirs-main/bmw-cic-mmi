#!/usr/bin/env python3
"""Build a QNX SH4 passive-display candidate, without a QNX SDK.

Only emit an experimental executable and ABI report. Link-only trap stubs
are temporary; no Linux CRT, target libraries, installer ZIP or deploy.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
ABI=ROOT/"tools/radio-sh4-abi"
sys.path.insert(0,str(ROOT/"tools"))

GROUPS={
    "libc.so.2":set("_init_libc _exit access unlink fopen fclose fgets fprintf snprintf memset memcpy memcmp strlen strcmp strncmp strchr strcpy clock_gettime nanosleep signal".split()),
    "libgf.so.1":set("gf_dev_attach gf_display_attach gf_surface_attach_by_sid gf_surface_free gf_surface_get_info gf_context_create gf_context_set_surface gf_context_set_fgcolor gf_draw_begin gf_draw_end gf_draw_rect gf_draw_flush".split()),
    "libproject_qnxapp_collect_srvlayermanager_client.so":set("lmgrComponentConnect lmgrComponentDisconnect lmgrRegisterDisplayable lmgrUnregisterDisplayable lmgrGetVfb lmgrUpdateVfb lmgrShowDisplayables".split()),
}
MENU_LIBC=set("devctl opendir readdir closedir __get_errno_ptr open close read write lseek getpid printf puts sprintf sscanf vsnprintf atoi strrchr strcspn fflush fscanf fwrite popen pclose pthread_create pthread_join pthread_mutex_init pthread_mutex_destroy pthread_mutex_lock pthread_mutex_unlock usleep sleep sync rename mkdir stat64 strncpy strnlen strstr memmove".split())
def run(*args):
    return subprocess.check_output([str(x) for x in args],text=True)

def imports(prefix,obj,dynamic=False):
    return {l.split()[-1] for l in run(prefix+"nm",*(["-D"] if dynamic else []),"-u",obj).splitlines() if l.strip()}

def build(a):
    if a.out.exists(): raise ValueError("use a new output directory")
    from check_cic_imports import info,audit
    menu=getattr(a,"menu",False)
    groups={k:v.copy() for k,v in GROUPS.items()}
    if menu: groups["libc.so.2"].update(MENU_LIBC)
    inc=run(a.cc,"-print-file-name=include").strip()
    with tempfile.TemporaryDirectory() as td:
        w=Path(td)
        objs=[]
        for source in (["instmenu.c","menu_abi_probe.c"] if menu else ["splash.c"]):
            obj=w/(source+".o")
            run(a.cc,"-m4","-ml","-Wa,--isa=sh4","-std=c99","-Os","-mdiv=call-div1",
            "-ffreestanding","-fno-builtin","-fno-stack-protector","-fno-pic","-fno-pie",
            "-fno-unwind-tables","-fno-asynchronous-unwind-tables","-nostdinc",
            "-isystem",inc,"-I"+str(ABI),"-Wall","-Wextra","-Werror",
            *(["-DBMWS_SDK_FREE",'-DIM_VERSION="0.1-preview"',"-isystem",str(ROOT/"cpl/src/plugin"),"-Wno-unused-function"] if menu else []),
            "-c",HERE/source,"-o",obj)
            objs.append(obj)
        # Reuse the already audited SH4 helpers rather than importing a
        # Linux GCC runtime symbol into the QNX executable.
        for name in ("start.S","div32.S","aa_helpers.S"):
            o=w/(name+".o")
            run(a.prefix+"as","-little","--isa=sh4","-o",o,ABI/name)
            objs.append(o)
        combined=w/"combined.o"
        run(a.prefix+"ld","-EL","-r","-o",combined,*objs)
        wanted=imports(a.prefix,combined)-{"_GLOBAL_OFFSET_TABLE_"}
        if wanted-set.union(*groups.values()):
            raise ValueError("unknown imports: "+str(sorted(wanted-set.union(*groups.values()))))
        needed={name:syms&wanted for name,syms in groups.items()}
        needed={name:syms for name,syms in needed.items() if syms}
        if set(needed)!=set(groups):
            raise ValueError("missing required provider")
        stubs=[]
        for name,syms in needed.items():
            src=w/(name+".S");o=w/(name+".o");so=w/name
            src.write_text(".text\n"+"\n".join(f".global {s}\n.type {s},@function\n{s}:\n trapa #0\n.size {s},.-{s}" for s in sorted(syms))+"\n")
            run(a.prefix+"as","-little","--isa=sh4","-o",o,src)
            run(a.prefix+"ld","-EL","-shared","--hash-style=sysv","-soname",name,"-o",so,o)
            stubs.append(so)
        exe=w/("bmws-instmenu.experimental" if menu else "bmws-splash.experimental")
        run(a.prefix+"ld","-EL","--hash-style=sysv","-z","norelro","-z","nocombreloc",
            "-z","max-page-size=4096","-z","common-page-size=4096","-z","defs",
            "--dynamic-linker=/usr/lib/ldqnx.so.2","-Ttext-segment=0x08040000",
            "-e","_start","-o",exe,combined,*stubs)
        d=info(exe); raw=exe.read_bytes()
        dy=run(a.prefix+"readelf","-dW",exe)
        ph=run(a.prefix+"readelf","-lW",exe)
        relocs=set(re.findall(r"\bR_SH_\w+",run(a.prefix+"readelf","-rW",exe)))
        if d["kind"]!=2 or struct.unpack_from("<I",raw,36)[0]!=9 or d["imports"]!=wanted:
            raise ValueError("wrong SH4 executable or imports")
        if set(d["needed"])!=set(needed) or "(HASH)" not in dy or any(x in dy for x in ("GNU_HASH","TEXTREL","RUNPATH","RPATH","INIT_ARRAY","RELR")):
            raise ValueError("unexpected loader metadata")
        if "/usr/lib/ldqnx.so.2" not in ph or not all(l.split()[-1]=="0x1000" for l in ph.splitlines() if l.strip().startswith("LOAD ")):
            raise ValueError("wrong loader/alignment")
        if relocs-{"R_SH_JMP_SLOT","R_SH_GLOB_DAT","R_SH_RELATIVE"}:
            raise ValueError("unexpected relocations: "+str(sorted(relocs)))
        if "GLIBC" in run(a.prefix+"readelf","-VW",exe):
            raise ValueError("Linux libc leaked into target executable")
        # A supplied target provider must actually export the symbols. Never
        # mistake the generated link stubs for audited target libraries.
        supplied={}
        for path in a.provider:
            provider=info(path)
            name=provider["soname"]
            if name in supplied: raise ValueError("duplicate provider "+name)
            supplied[name]=provider
            if name in needed and needed[name]-provider["exports"]:
                raise ValueError("target provider lacks symbols: "+name)
        target_audit=audit(exe,a.provider) if a.provider else None
        report={"status":"EXPERIMENTAL_NOT_FOR_DEPLOYMENT","target_runtime_verified":False,
                "mode":"PROCFS_SELF_PROBE_ONLY" if menu else "PASSIVE_SPLASH",
                "sha256":hashlib.sha256(raw).hexdigest(),"size":len(raw),
                "imports":{k:sorted(v) for k,v in needed.items()},
                "relocations":sorted(relocs),"target_provider_audit":target_audit}
        a.out.mkdir(parents=True)
        (a.out/exe.name).write_bytes(raw)
        (a.out/"abi-report.json").write_text(json.dumps(report,indent=2)+"\n")
        print(json.dumps(report,indent=2))

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc",default="sh4-linux-gnu-gcc")
    p.add_argument("--prefix",default="sh4-linux-gnu-")
    p.add_argument("--provider",action="append",default=[],type=Path)
    p.add_argument("--menu",action="store_true",help="link full menu; only the read-only self-probe is reachable")
    p.add_argument("--out",required=True,type=Path)
    build(p.parse_args())

#!/usr/bin/env python3
"""Build full interactive preview using the project's existing QNX Tool wrapper.

No flash package or copie_scr.sh is emitted.
"""
import argparse
import hashlib
import json
from pathlib import Path
import sys
import tempfile

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/"aa/tools"))
from build import Tool,stub_lib
from build_splash import GROUPS

def build(out,version):
    if out.exists():raise ValueError("use a new output directory")
    if not version or not all(c.isascii() and (c.isalnum() or c in ".-") for c in version):
        raise ValueError("invalid version")
    t=Tool()
    with tempfile.TemporaryDirectory() as td:
        w=Path(td)
        gf=stub_lib(t,w,"libgf.so.1",GROUPS["libgf.so.1"])
        lmgr=stub_lib(t,w,"libproject_qnxapp_collect_srvlayermanager_client.so",GROUPS["libproject_qnxapp_collect_srvlayermanager_client.so"])
        obj=w/"instmenu.o"
        t.run("ntosh-gcc-3.3.5",["-m4","-ml","-std=gnu99","-D_QNX_SOURCE","-Os","-Wall",
                                  '-DIM_VERSION="'+version+'"',"-I"+str(ROOT/"cpl/src/plugin"),
                                  "-c",HERE/"instmenu.c","-o",obj])
        exe=w/"bmws-instmenu.experimental"
        t.run("ntosh-gcc-3.3.5",["-m4","-ml",obj,lmgr,gf,"-o",exe])
        raw=exe.read_bytes()
        if raw[:7]!=b"\x7fELF\x01\x01\x01" or raw[16:20]!=b"\x02\x00\x2a\x00":
            raise ValueError("expected little-endian SH ELF32 executable")
        out.mkdir(parents=True)
        (out/exe.name).write_bytes(raw)
        (out/"build-report.json").write_text(json.dumps({"status":"EXPERIMENTAL_NOT_FOR_DEPLOYMENT","target_runtime_verified":False,
            "sha256":hashlib.sha256(raw).hexdigest(),"size":len(raw),"version":version},indent=2)+"\n")
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out",type=Path,required=True)
    p.add_argument("--version",default="0.1-preview")
    a=p.parse_args()
    build(a.out,a.version)

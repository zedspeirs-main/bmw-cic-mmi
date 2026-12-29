#!/usr/bin/env python3
"""Build a one-shot, read-only CIC ABI probe stick from CI build outputs."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys
import zipfile

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/"aa/tools"))

def package(candidate, out, commit):
    from encdec_sh import transform
    if out.exists(): raise ValueError("use a fresh output file")
    exe=(candidate/"bmws-instmenu.experimental").read_bytes()
    report=(candidate/"abi-report.json").read_bytes()
    d=json.loads(report)
    if (d.get("status")!="EXPERIMENTAL_NOT_FOR_DEPLOYMENT"
        or d.get("mode")!="PROCFS_SELF_PROBE_ONLY"
        or d.get("target_runtime_verified") is not False
        or d.get("sha256")!=hashlib.sha256(exe).hexdigest()
        or d.get("size")!=len(exe)):
        raise ValueError("probe/report mismatch")
    if (len(exe)<52 or exe[:7]!=b"\x7fELF\x01\x01\x01"
        or struct.unpack_from("<HH",exe,16)!=(2,42)
        or struct.unpack_from("<I",exe,36)[0]!=9
        or b"/usr/lib/ldqnx.so.2\0" not in exe):
        raise ValueError("not a QNX SH4 executable")
    wrapper=(HERE/"probe-wrapper.sh").read_bytes()
    hook=transform(wrapper)
    if transform(hook)!=wrapper: raise ValueError("hook roundtrip failed")
    files={
        "copie_scr.sh":hook,
        "CICBOOT.TXT":b"PENDING\n",
        "BMWSPROBE/PROBE.ID":b"BMWS_MENU_ABI_PROBE_V2\n",
        "MMIMODE.TXT":b"PROBE\n",
        "BMWSPROBE/bmws-instmenu.experimental":exe,
        "BMWSPROBE/ABI-REPORT.JSON":report,
        "BMWSPROBE/BUILD.TXT":(commit+"\n").encode("ascii"),
        "BMWSPROBE/run-probe.sh":(HERE/"run-probe.sh").read_bytes(),
        "BMWSPROBE/LICENSE.md":(HERE/"LICENSE.md").read_bytes(),
        "BMWSPROBE/NOTICE.md":(HERE/"NOTICE.md").read_bytes(),
        "OLVASS_EL.txt":(
            "BMWS Retrofit CIC - nativ telepito ABI ellenorzes R2\n"
            "Ez NEM telepito! Nem irja a CIC alkalmazasait, kodolasat, parositasait.\n"
            "Nem foglalja le a kijelzot es nem indit ujra. Allo autoban teszteld.\n"
            "1. Ures FAT32 pendrive gyokerbe csomagold ki.\n"
            "2. Bekapcsolt CIC-nel tedd a kesztyutarto USB portjaba.\n"
            "3. Varj legalabb 40 masodpercet. Ne huzd ki futas kozben.\n"
            "4. Kuldd el a CICBOOT.TXT es BMWSABI.TXT fajlokat.\n"
            "A pendrive csak egyszer fut: MMIMODE.TXT DONE ertekre valt.\n"
            "A sikeres probe sem jelenti, hogy az interaktiv menu mar hasznalhato.\n"
        ).encode("ascii"),
    }
    out.parent.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(out,"x",zipfile.ZIP_DEFLATED) as z:
        for name,data in sorted(files.items()): z.writestr(name,data)
    with zipfile.ZipFile(out) as z:
        if z.testzip() or set(z.namelist())!=set(files) or any(z.read(n)!=d for n,d in files.items()):
            raise ValueError("probe ZIP roundtrip failed")
    print("PROBE_ZIP_SHA256",hashlib.sha256(out.read_bytes()).hexdigest())

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--candidate",required=True,type=Path)
    p.add_argument("--out",required=True,type=Path)
    p.add_argument("--commit",required=True)
    a=p.parse_args()
    package(a.candidate,a.out,a.commit)

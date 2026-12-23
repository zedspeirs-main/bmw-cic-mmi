#!/usr/bin/env python3
"""Build a read-only CIC USB stage-1 diagnostic, not an installer."""
import argparse
import hashlib
import json
from pathlib import Path
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"aa/tools"))
from encdec_sh import transform

def build(out):
    if out.exists():
        raise ValueError("output exists; choose a fresh path")
    plain=(ROOT/"tools/cic-probe/usb_inventory.sh").read_bytes()
    encoded=transform(plain)
    assert transform(encoded)==plain
    readme=(ROOT/"tools/cic-probe/USB-OLVASS-EL.txt").read_bytes()
    files={"copie_scr.sh":encoded,"CICDIAG/START.TXT":b"CIC-MMI-DIAG-1\n",
           "OLVASS_EL.txt":readme}
    manifest={"format":1,"stage":"inventory-only","auto_probe":False,
              "firmware_write":False,"files":{k:hashlib.sha256(v).hexdigest() for k,v in files.items()}}
    files["CICDIAG/PACKAGE.JSON"]=(json.dumps(manifest,indent=2)+"\n").encode()
    out.parent.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(out,"x",zipfile.ZIP_DEFLATED) as z:
        for name,data in files.items():
            entry=zipfile.ZipInfo(name,date_time=(2026,1,1,0,0,0))
            entry.compress_type=zipfile.ZIP_DEFLATED
            z.writestr(entry,data)
    with zipfile.ZipFile(out) as z:
        assert z.testzip() is None and set(z.namelist())==set(files)
        assert all(z.read(n)==data for n,data in files.items())
    print(out)
    print("SHA256 "+hashlib.sha256(out.read_bytes()).hexdigest())

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out",type=Path,required=True)
    build(p.parse_args().out)

if __name__=="__main__":
    main()

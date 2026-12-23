#!/usr/bin/env python3
"""Package a statically gated, HMI-only 0.1.0 alpha for the 1.1.1 baseline.
The USB defaults to read-only CHECK; no automatic installation or reboot.
"""
import argparse
import hashlib
import json
from pathlib import Path
import tempfile
import sys
import zipfile
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/"aa/tools"))
from encdec_sh import transform
from build_sdk_free import elf_profile, compare_profiles

BASE_SHA="82736ddbb0200dd16fd9f7b56d520baab03b88457c225da8ccaba9c2d1c3f4f1"
BASE_FILES=("AAPlugin.so","AAPlugin.xml","AAPlugin.manifest","libcicaa.so","cicaalive","dspload")
HERE=Path(__file__).resolve().parent

def sha(data):
    return hashlib.sha256(data).hexdigest()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--baseline",type=Path,required=True)
    p.add_argument("--candidate",type=Path,required=True)
    p.add_argument("--out",type=Path,required=True)
    p.add_argument("--prefix",default="sh4-linux-gnu-")
    a=p.parse_args()
    if sha(a.baseline.read_bytes())!=BASE_SHA:
        raise ValueError("Only the exact upstream 1.1.1 archive is accepted")
    with zipfile.ZipFile(a.baseline) as z:
        base={n:z.read("AAP/"+n) for n in BASE_FILES}
        notices={n:z.read(n) for n in ("AAPLUGIN-LICENSE.md","AAPLUGIN-NOTICE.md","MBEDTLS-LICENSE.txt")}
    candidate=a.candidate.read_bytes()
    with tempfile.TemporaryDirectory() as td:
        old=Path(td)/"AAPlugin.so"
        old.write_bytes(base["AAPlugin.so"])
        ref=elf_profile(old,a.prefix+"readelf",a.prefix+"nm")
        new=elf_profile(a.candidate,a.prefix+"readelf",a.prefix+"nm")
        comparison=compare_profiles(new,ref)
    if comparison["blockers"]:
        raise ValueError("ABI comparison blocked: "+str(comparison))
    xml=(ROOT/"aa/src/plugin/AAPlugin.xml").read_text()
    xml=xml.replace('text="Android Auto"','text="BMW CIC MMI"')
    ET.fromstring(xml)
    report={"build":"0.1.0-alpha-hmi","runtime_verified":False,
            "scope":"HMI only; legacy 1.1.1 wired backend and DSP unchanged",
            "baseline_archive_sha256":BASE_SHA,"candidate_sha256":sha(candidate),
            "candidate_comparison":comparison,
            "baseline_sha256":{n:sha(b) for n,b in base.items()}}
    files={"copie_scr.sh":transform((HERE/"launcher.sh").read_bytes()),
           "MMIMODE.TXT":b"CHECK\n","CICBOOT.TXT":b"PENDING\n",
           "CICMMI/ALPHA.ID":b"CICMMI-HMI-0.1.0-ALPHA\n",
           "CICMMI/alpha.sh":(HERE/"alpha.sh").read_bytes(),
           "CICMMI/BACKUP/README.TXT":b"Verified original files will be saved here before install.\n",
           "CICMMI/NEXT/AAPlugin.so":candidate,
           "CICMMI/NEXT/AAPlugin.xml":xml.encode(),
           "CICMMI/ABI-REPORT.JSON":(json.dumps(report,indent=2)+"\n").encode(),
           "OLVASS_EL.txt":(HERE/"OLVASS_EL.txt").read_bytes()}
    files.update({"CICMMI/BASE/"+n:b for n,b in base.items()})
    files.update({"LICENSES/"+n:b for n,b in notices.items()})
    with zipfile.ZipFile(a.out,"x",zipfile.ZIP_DEFLATED) as z:
        for n,b in files.items():z.writestr(n,b)
    with zipfile.ZipFile(a.out) as z:
        assert not z.testzip() and all(z.read(n)==b for n,b in files.items())
    print("ZIP SHA256",sha(a.out.read_bytes()))
    print("HMI SHA256",sha(candidate))

if __name__=="__main__":
    main()

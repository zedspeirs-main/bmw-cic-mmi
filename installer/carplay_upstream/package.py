#!/usr/bin/env python3
"""Build a guarded first co-install alpha from pinned release binaries.

No MFi keys in ZIP. It is not a full native dual-backend release.
"""
import argparse
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import zipfile
from stage import stage, AA_PREFIX, AA_SHA, require, sha

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "aa" / "tools"))
from encdec_sh import transform

def build(cp, aa, out):
    require(not out.exists(), "Refusing to overwrite an existing ZIP")
    with tempfile.TemporaryDirectory() as tmp:
        staged = Path(tmp)/"stage"
        stage(cp, aa, staged)
        files = {f.relative_to(staged/"PAYLOAD").as_posix(): f.read_bytes()
                 for f in (staged/"PAYLOAD").rglob("*") if f.is_file()}
        ref = staged/"AA-REFERENCE"
        files.update({
            "BMWS/ID": b"BMWS-CIC-CPL-PR2-1\n",
            "BMWS/AA-OLD.xml": (ref/"AAPlugin.xml").read_bytes(),
            "BMWS/AA-NEW.xml": (staged/"CANDIDATE/AAPlugin.xml").read_bytes(),
            "BMWS/AA.manifest": (ref/"AAPlugin.manifest").read_bytes(),
            "BMWS/AA-217.so": (ref/"AAPlugin.so").read_bytes(),
            "BMWS/cpl.sh": (staged/"SOURCE/cpl.sh").read_bytes().replace(b"USB=/fs/usb0\n", b"USB=${BMWS_USB:-/fs/usb0}\n"),
            "BMWS/install.sh": (HERE/"install.sh").read_bytes(),
            "BMWS/PROVENANCE.json": (staged/"PROVENANCE.json").read_bytes(),
            "copie_scr.sh": transform((HERE/"copie_scr.plain.sh").read_bytes()),
            "MMIMODE.TXT": b"INSTALL\n",
            "CICBOOT.TXT": b"PENDING\n",
            "OLVASS_EL.txt": (HERE/"OLVASS_EL.txt").read_bytes(),
        })
        require(sha(aa.read_bytes()) == AA_SHA, "AA archive changed")
        with zipfile.ZipFile(aa) as z:
            files["BMWS/AA-216.so"] = z.read(AA_PREFIX+"BASE216/AAPlugin.so")
            for name in ("libcicaa.so", "cicaalive", "dspload"):
                files["BMWS/AA-RUNTIME/"+name] = z.read(AA_PREFIX+"RUNTIME/"+name)
            for name in z.namelist():
                if name.startswith("LICENSES/") and not name.endswith("/"):
                    files["AA-"+name] = z.read(name)
        end=b'prog "95 READING CIC INFO"\\ncpl_info\\nflush\\n'
        assert files["CPL/install.sh"].endswith(end)
        files["CPL/install.sh"]=files["CPL/install.sh"][:-len(end)]+b'if [ -n "$CPL_SKIP_INFO" ]; then\\n    echo CICINFO_SKIPPED\\nelse\\n    prog "95 READING CIC INFO"\\n    cpl_info\\nfi\\nflush\\n'
        files["BMWS/SIZES.TXT"] = "".join(
            f"{len(data)} {name}\n" for name,data in sorted(files.items())
            if name.startswith(("CPL/", "CPLSET/", "ICONS/", "BMWS/AA-")) or name in ("BMWS/cpl.sh", "BMWS/AA.manifest")).encode()
        files["SHA256.JSON"] = (json.dumps({name:sha(data) for name,data in sorted(files.items())},indent=2)+"\n").encode()
        require(not any(n.startswith("MFI/") for n in files), "Private identity must never be embedded")
        require(transform(files["copie_scr.sh"]) == (HERE/"copie_scr.plain.sh").read_bytes(), "Encoder round trip failed")
        out.parent.mkdir(parents=True, exist_ok=True)
        with zipfile.ZipFile(out, "x", zipfile.ZIP_DEFLATED) as z:
            for name,data in sorted(files.items()):
                z.writestr(name,data)
        with zipfile.ZipFile(out) as z:
            require(z.testzip() is None, "Built ZIP CRC")
        print("PACKAGED", out, "files", len(files), "sha256", sha(out.read_bytes()))

if __name__ == "__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--carplay",type=Path,required=True)
    p.add_argument("--aa",type=Path,required=True)
    p.add_argument("--out",type=Path,required=True)
    a=p.parse_args()
    build(a.carplay,a.aa,a.out)

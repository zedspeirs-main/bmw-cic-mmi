#!/usr/bin/env python3
"""Build a read-only USB preflight from a hash-verified R4 AA matched review."""
import argparse
import json
from pathlib import Path
import sys
import zipfile

from prepare_r4_aa_upgrade import prepare, PROFILE
from check_r4_native_abi import audit, PROFILE as ELF_PROFILE
from tempfile import TemporaryDirectory
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "aa/tools"))
from encdec_sh import transform


def build(r4, review, commit, output):
    if output.exists():
        raise ValueError("output exists")
    result = audit(review, json.loads(ELF_PROFILE.read_text()), commit)
    if not result["static_compatibility_passed"]:
        raise ValueError("R4 native compatibility gate failed")
    with TemporaryDirectory() as tmp:
        stage = Path(tmp) / "stage.zip"
        prepare(r4, review, stage, commit, json.loads(PROFILE.read_text()))
        with zipfile.ZipFile(stage) as src, zipfile.ZipFile(
                output, "x", compression=zipfile.ZIP_DEFLATED) as z:
            for name in src.namelist():
                if name.startswith("BMWSUP/"):
                    z.writestr(name, src.read(name))
            wrapper = (ROOT / "installer/r4-aa-preflight-copie_scr.plain.sh").read_bytes()
            z.writestr("copie_scr.sh", transform(wrapper))
            z.writestr("BMWSUP/preflight.sh", (ROOT / "installer/r4-aa-preflight.sh").read_bytes())
            z.writestr("MMIMODE.TXT", "CHECK\n")
            z.writestr("R4-NATIVE-ABI-REVIEW.json", json.dumps(result, indent=2)+"\n")
            z.writestr("OLVASS_EL.txt", """BMWS Retrofit CIC - AA32 céloldali előellenőrzés
Ez NEM telepítő. Nem módosítja a CIC fájljait, nem indít újra.
A FAT32 pendrive gyökerébe bontsd ki, álló autóban dugd be.
Várd meg a CICBOOT.TXT végén a WRAPPER_EXIT sort.
A CICBOOT.TXT és az ABIOUT könyvtár a céloldali ABI-ellenőrzéshez kell;
küldd vissza őket egy ZIP-ben. A mentett telefonok és a CarPlay változatlanok.
A gyári könyvtárak saját eszközöd privát hibakereséséhez, ne publikáld őket.
Ha újra futtatnád, előbb mentsd el az ABIOUT könyvtárat, majd töröld azt
a pendrive-ról, és az MMIMODE.TXT tartalma legyen CHECK.
""".encode())
    with zipfile.ZipFile(output) as z:
        if z.testzip() is not None or any(n.startswith("MFI/") for n in z.namelist()):
            raise ValueError("invalid output")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--r4", type=Path, required=True)
    p.add_argument("--review", type=Path, required=True)
    p.add_argument("--commit", required=True)
    p.add_argument("--out", type=Path, required=True)
    a = p.parse_args()
    build(a.r4, a.review, a.commit, a.out)

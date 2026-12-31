#!/usr/bin/env python3
"""Build a narrow 0.2.17 HMI-only vehicle-test ZIP from the verified CI output."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
import zipfile

HERE = Path(__file__).resolve().parent
BASE_HASH = "09e807da2ea9909e9a7be29ff051294b1ab359e722959bf576564b6bc2913140"
CI_HASH = "a7f9b68445409f5bfe4684c8855bdbbce1eb43cb65bb3d7e64634004b79e01f5"
CANDIDATE_HASH = "ec9505b87ef83c7d7fadf60de144527403d245cbc809e48f3c48ac8039f883e6"
REFERENCE_HASH = "5d4ba8dae74d34b307ebc93f36f59b6e88db24e01b02ae98c45bbaac21ead002"
COMMIT = "be278f509c09305e6f712a3954dd1a994e6c71c4"
RUN = 51773193572
PREFIX = "CICMMI217/"
RADIO = ["libcicaa.launch214.so", "cic_radio_provider212", "cic_radio_supervisor212",
         "cic_radio_pair_ui213", "pair21.sh", "firmware/rtl8821c_config.bin",
         "firmware/rtl8821c_fw.bin", "firmware/rtw8821c_fw.bin"]

def sha(data):
    return hashlib.sha256(data).hexdigest()

def require(ok, msg):
    if not ok:
        raise ValueError(msg)

def elf_profile(path):
    data = path.read_bytes()
    require(data[:7] == b"\x7fELF\x01\x01\x01", "Not ELF32 little endian")
    require(struct.unpack_from("<HH", data, 16) == (3, 42), "Not Renesas SH DSO")
    entry, off = struct.unpack_from("<II", data, 24)
    flags = struct.unpack_from("<I", data, 36)[0]
    size, count = struct.unpack_from("<HH", data, 42)
    require(size == 32 and off + count * size <= len(data), "Bad PHDR")
    hdr = [struct.unpack_from("<8I", data, off + i * size) for i in range(count)]
    def readelf(*args):
        return subprocess.check_output(["readelf", *args, str(path)], text=True)
    dyn = readelf("-dW")
    sym = readelf("--dyn-syms", "-W")
    require(re.search(r"\b20\s+OBJECT\s+GLOBAL\s+DEFAULT\s+\d+\s+pluginAppInfo\s*$", sym, re.M),
            "Wrong plugin descriptor")
    for e in ("aap_create", "aap_destroy"):
        require(re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+" + e + r"\s*$", sym, re.M),
                "Missing entry point " + e)
    require("(SONAME)" in dyn and "[AAPlugin.so]" in dyn, "Wrong SONAME")
    return dict(flags=flags, entry=entry, segments=[h[0] for h in hdr],
                alignment=[h[7] for h in hdr if h[0] == 1],
                needed=re.findall(r"\(NEEDED\).*?\[([^\]]+)\]", dyn),
                tags=sorted(set(re.findall(r"\(([A-Z_0-9]+)\)", dyn))),
                imports=sorted(set(re.findall(r"\bUND\s+(\S+)\s*$", sym, re.M))),
                relocations=sorted(set(re.findall(r"\bR_SH_\w+", readelf("-rW")))))

def package(base, ci, out):
    require(sha(base.read_bytes()) == BASE_HASH, "Wrong baseline ZIP")
    require(sha(ci.read_bytes()) == CI_HASH, "Wrong GitHub CI artifact")
    with zipfile.ZipFile(base) as b, zipfile.ZipFile(ci) as c:
        old = b.read("CICMMI216/NEXT/AAPlugin.so")
        new = c.read("AAPlugin.experimental.so")
        require(sha(old) == REFERENCE_HASH and sha(new) == CANDIDATE_HASH and old != new, "Wrong HMI hash")
        with tempfile.TemporaryDirectory() as d:
            p, q = Path(d)/"old.so", Path(d)/"new.so"
            p.write_bytes(old); q.write_bytes(new)
            old_prof, new_prof = elf_profile(p), elf_profile(q)
        for k in ("flags","entry","segments","alignment","needed","tags","relocations"):
            require(old_prof[k] == new_prof[k], "ELF mismatch: " + k)
        require(not set(new_prof["imports"]) - set(old_prof["imports"]), "New native imports")
        files = {
            PREFIX+"BASE216/AAPlugin.so": old,
            PREFIX+"NEXT/AAPlugin.so": new,
            PREFIX+"BASE216/AAPlugin.xml": b.read("CICMMI216/BASE215/AAPlugin.xml"),
            PREFIX+"BASE216/AAPlugin.manifest": b.read("CICMMI216/BASE215/AAPlugin.manifest"),
            PREFIX+"RADIO/ALPHA.ID": b.read("CICMMI216/RADIO/ALPHA.ID"),
            PREFIX+"ALPHA.ID": b"CICMMI-0.2.17-ALPHA\n",
            PREFIX+"BACKUP/README.TXT": b"Exact previous 0.2.16 HMI is bundled under BASE216.\n",
            PREFIX+"alpha.sh": (HERE/"alpha.sh").read_bytes(),
            PREFIX+"ABI-CI.JSON": c.read("abi-report.json"),
            "MMIMODE.TXT": b"INSTALL\n",
            "CICBOOT.TXT": b"PENDING\n",
            "OLVASS_EL.txt": (HERE/"OLVASS_EL.txt").read_bytes(),
        }
        for f in ("libcicaa.so","cicaalive","dspload"):
            files[PREFIX+"RUNTIME/"+f] = b.read("CICMMI216/RUNTIME/"+f)
        for f in RADIO:
            files[PREFIX+"RADIO/"+f] = b.read("CICMMI216/RADIO/"+f)
        for f in b.namelist():
            if f.startswith("LICENSES/") and not f.endswith("/"):
                files[f] = b.read(f)
    # Reuse the repository's existing CIC script encoder.
    sys.path.insert(0, str(HERE.parents[1]/"aa/tools"))
    from encdec_sh import transform
    plain = (HERE/"copie_scr.plain.sh").read_bytes()
    files["copie_scr.sh"] = transform(plain)
    require(transform(files["copie_scr.sh"]) == plain, "Encoding roundtrip failed")
    files[PREFIX+"ABI-COMPARE.JSON"] = (json.dumps(dict(
        source_commit=COMMIT, workflow_run=RUN, old_sha256=REFERENCE_HASH,
        new_sha256=CANDIDATE_HASH, old=old_prof, new=new_prof,
        status="STATIC_ABI_PASS_VEHICLE_TEST_PENDING", runtime_verified=False),
        indent=2)+"\n").encode()
    files[PREFIX+"SHA256.JSON"] = (json.dumps({k:sha(v) for k,v in sorted(files.items())},indent=2)+"\n").encode()
    with zipfile.ZipFile(out,"w",zipfile.ZIP_DEFLATED) as z:
        for name, data in sorted(files.items()):
            z.writestr(name,data)
    with zipfile.ZipFile(out) as z:
        require(z.testzip() is None, "ZIP verification failed")
        for name, data in files.items():
            require(z.read(name)==data, "ZIP content mismatch: "+name)
    print("PACKAGE_OK",out,sha(out.read_bytes()))

if __name__ == "__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("baseline",type=Path); p.add_argument("ci",type=Path); p.add_argument("out",type=Path)
    a=p.parse_args()
    package(a.baseline,a.ci,a.out)

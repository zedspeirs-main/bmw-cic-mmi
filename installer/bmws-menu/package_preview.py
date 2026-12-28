#!/usr/bin/env python3
"""Stage a read-only BMWS display + RC1 compatibility-check USB preview.

Requires audited real CIC providers, the exact field RC1 archive, and a
matching SH4 build report. It never packages the original flashing script.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys
import zipfile

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
RC1_SHA="09e807da2ea9909e9a7be29ff051294b1ab359e722959bf576564b6bc2913140"
sys.path.insert(0,str(ROOT/"aa/tools"))
sys.path.insert(0,str(ROOT/"tools"))

def sha(data):
    return hashlib.sha256(data).hexdigest()

def readonly_alpha(original):
    """Reuse the exact compatibility checks, not the transaction functions."""
    s=original.decode("ascii")
    split='RW=0\nSTAGING=0\n'
    begin='[ -d "$PKG" ] && [ ! -L "$PKG" ]'
    end='if [ "$MODE" = CHECK ]; then say "PREFLIGHT=PASS"; exit 0; fi'
    if any(s.count(x)!=1 for x in (split,begin,end)):
        raise ValueError("unexpected RC1 script layout")
    prefix=s.split(split,1)[0]
    checks=begin+s.split(begin,1)[1].split(end,1)[0]
    if not checks.endswith("\n"):
        raise ValueError("invalid check boundary")
    return (prefix+'''say() { echo "$*"; }
die() { say "ERROR=$*"; say "ALPHA_EXIT=1"; exit 1; }
regular() { [ -f "$1" ] && [ ! -L "$1" ]; }
same() { regular "$1" && regular "$2" && cmp "$1" "$2" >/dev/null 2>&1; }
[ "$MODE" = CHECK ] || die "READONLY_CHECK_ONLY"
'''+checks+'''say "PREFLIGHT=PASS"
say "ALPHA_EXIT=0"
exit 0
''').encode("ascii")

def validate_candidate(candidate,providers):
    from check_cic_imports import info,audit
    from build_splash import GROUPS
    exe=candidate/"bmws-splash.experimental"
    raw=exe.read_bytes()
    report=json.loads((candidate/"abi-report.json").read_text())
    if report.get("status")!="EXPERIMENTAL_NOT_FOR_DEPLOYMENT" or report.get("target_runtime_verified") is not False:
        raise ValueError("unexpected build report")
    if report.get("sha256")!=sha(raw) or report.get("size")!=len(raw):
        raise ValueError("candidate/report mismatch")
    d=info(exe)
    if d["kind"]!=2 or struct.unpack_from("<I",raw,36)[0]!=9 or set(d["needed"])!=set(GROUPS):
        raise ValueError("unexpected SH4 candidate")
    if d["imports"]-set.union(*GROUPS.values()):
        raise ValueError("unexpected candidate imports")
    # Verify exact symbol ownership as well as dependency closure against
    # actual car provider files; a CI link-stub report is not enough.
    by={}
    for path in providers:
        p=info(path)
        key=p["soname"]
        if key in by:raise ValueError("duplicate target provider "+key)
        by[key]=p
    for name,symbols in GROUPS.items():
        if name not in by or (symbols&d["imports"])-by[name]["exports"]:
            raise ValueError("missing target exports from "+name)
    check=audit(exe,providers)
    if not check["passed"]:raise ValueError("target provider audit failed")
    return raw,json.dumps(check,indent=2).encode()+b"\n"

def collect_payload(rc1):
    if sha(rc1.read_bytes())!=RC1_SHA:
        raise ValueError("RC1 archive does not match the field-tested SHA256")
    with zipfile.ZipFile(rc1) as z:
        if z.testzip() is not None:raise ValueError("RC1 CRC error")
        files={n:z.read(n) for n in z.namelist()
               if n.startswith(("CICMMI216/","LICENSES/")) and not n.endswith("/")}
    files["CICMMI216/alpha.sh"]=readonly_alpha(files["CICMMI216/alpha.sh"])
    return files

def package(a):
    if a.out.exists():raise ValueError("use a fresh output path")
    from encdec_sh import transform
    files=collect_payload(a.rc1)
    raw,audit_report=validate_candidate(a.candidate,a.provider)
    files["BMWSMENU/bmws-splash.experimental"]=raw
    files["BMWSMENU/PROVIDER-REPORT.JSON"]=audit_report
    for n in ("launch-passive.sh","dispatch.sh","LICENSE.md","NOTICE.md"):
        files["BMWSMENU/"+n]=(HERE/n).read_bytes()
    files["BMWSMENU/READONLY.ID"]=b"BMWS_READONLY_PREVIEW\n"
    wrapper=(HERE/"preview-wrapper.sh").read_bytes()
    files["copie_scr.sh"]=transform(wrapper)
    assert transform(files["copie_scr.sh"])==wrapper
    files["CICBOOT.TXT"]=b"PENDING\n"
    files["OLVASS_EL.txt"]=("BMWS Retrofit CIC - fejlesztoi kijelzo preview\n"
      "Kizarolag allo tesztauton. Nem telepit, nem frissit, nem indit ujra.\n"
      "Csak a 0.2.16 RC1 kompatibilitasat ellenorzi.\n"
      "A BMW gyari kijelzore valo visszaterest meg ellenorizni kell.\n"
      "Eredmeny: CICBOOT.TXT, BMWSUI.TXT, BMWSINSTALL.TXT, BMWSSPLASH.TXT.\n"
      "Ez NEM Android Auto vagy CarPlay telepito.\n").encode()
    with zipfile.ZipFile(a.out,"x",zipfile.ZIP_DEFLATED) as z:
        for name,data in sorted(files.items()):z.writestr(name,data)
    with zipfile.ZipFile(a.out) as z:
        if z.testzip() or any(z.read(n)!=d for n,d in files.items()):
            raise ValueError("preview archive failed roundtrip")
    print("READONLY_PREVIEW_SHA256",sha(a.out.read_bytes()))

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--rc1",type=Path,required=True)
    p.add_argument("--candidate",type=Path,required=True)
    p.add_argument("--provider",type=Path,action="append",required=True)
    p.add_argument("--out",type=Path,required=True)
    package(p.parse_args())

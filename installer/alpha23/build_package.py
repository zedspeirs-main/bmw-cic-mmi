from pathlib import Path
import hashlib,json,sys,zipfile
ROOT=Path(__file__).resolve().parents[2];W=ROOT.parent;H=Path(__file__).parent
sys.path.insert(0,str(ROOT/"aa/tools"))
from encdec_sh import transform
sha=lambda b:hashlib.sha256(b).hexdigest()
prior=Path(sys.argv[2]) if len(sys.argv)>2 else W/"deliverables/BMW-CIC-MMI-0.2.2-alpha.zip"
files={}
p="CICMMI23/"
with zipfile.ZipFile(prior) as z:
    for n in z.namelist():
        if n.startswith(("CICMMI22/BASE/","CICMMI22/BASE10/","CICMMI22/BASE20/","CICMMI22/BASE21/","CICMMI22/NEXT/","CICMMI22/RADIO/","LICENSES/")):
            files[n.replace("CICMMI22/",p,1)]=z.read(n)
    for f in ("ABI-BACKEND.JSON","ABI-RADIO.JSON","ABI-HMI.JSON","cic-loader","RADIO.ID"):
        files[p+f]=z.read("CICMMI22/"+f)
    for n in ("PREPARE.ps1","ELSO_MAG.py","OLVASS_EL.txt"):files[n]=(H/n).read_bytes()
    files[p+"alpha.sh"]=(H/"alpha.sh").read_bytes()
    files.update({"copie_scr.sh":transform((H/"launcher.sh").read_bytes()),"MMIMODE.TXT":b"INSTALL\n","CICBOOT.TXT":b"PENDING\n",p+"ALPHA.ID":b"CICMMI-0.2.3-ALPHA\n",p+"BACKUP/README.TXT":b"Recovery files are created automatically. Keep this folder.\n"})
    files[p+"SHA256.JSON"]=(json.dumps({n:sha(b) for n,b in sorted(files.items())},indent=2)+"\n").encode()
    out=Path(sys.argv[1])
    with zipfile.ZipFile(out,"x",zipfile.ZIP_DEFLATED) as dst:
        for n,b in sorted(files.items()):dst.writestr(n,b)
    with zipfile.ZipFile(out) as dst:
        assert dst.testzip() is None and all(dst.read(n)==b for n,b in files.items())
        assert transform(dst.read("copie_scr.sh"))==(H/"launcher.sh").read_bytes()
        assert dst.read(p+"NEXT/AAPlugin.xml")==dst.read(p+"BASE10/AAPlugin.xml")
        for n in dst.namelist():
            if n.startswith((p+"NEXT/",p+"RADIO/",p+"BASE")):
                assert dst.read(n)==z.read(n.replace(p,"CICMMI22/",1))
        assert not any(n.endswith("SEED.BIN") for n in dst.namelist())
print(out, out.stat().st_size, sha(out.read_bytes()))

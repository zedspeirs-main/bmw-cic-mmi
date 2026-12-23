from pathlib import Path
import hashlib,json,sys,zipfile
ROOT=Path(__file__).resolve().parents[2];W=ROOT.parent;H=Path(__file__).parent
sys.path.insert(0,str(ROOT/"aa/tools"))
from encdec_sh import transform
sha=lambda b:hashlib.sha256(b).hexdigest()
files={}
prior=W/"deliverables/BMW-CIC-MMI-0.2.1-alpha.zip"
with zipfile.ZipFile(prior) as z:
    for n in z.namelist():
        if n.startswith(("CICMMI21/BASE/","CICMMI21/BASE10/","CICMMI21/BASE20/","CICMMI21/RADIO/","LICENSES/")):
            files[n.replace("CICMMI21/","CICMMI22/",1)]=z.read(n)
    for f in ("AAPlugin.so","AAPlugin.xml"):files["CICMMI22/BASE21/"+f]=z.read("CICMMI21/NEXT/"+f)
    for f in ("ABI-BACKEND.JSON","ABI-RADIO.JSON","cic-loader","RADIO.ID"):
        files["CICMMI22/"+f]=z.read("CICMMI21/"+f)
p="CICMMI22/"
files[p+"NEXT/AAPlugin.xml"]=files[p+"BASE10/AAPlugin.xml"]
files[p+"NEXT/AAPlugin.so"]=(W/"alpha22-hmi/AAPlugin.experimental.so").read_bytes()
files[p+"ABI-HMI.JSON"]=(W/"alpha22-hmi/abi-report.json").read_bytes()
for n in ("PREPARE.ps1","ELSO_MAG.py","OLVASS_EL.txt"):files[n]=(H/n).read_bytes()
files[p+"alpha.sh"]=(H/"alpha.sh").read_bytes()
files.update({"copie_scr.sh":transform((H/"launcher.sh").read_bytes()),"MMIMODE.TXT":b"INSTALL\n","CICBOOT.TXT":b"PENDING\n",p+"ALPHA.ID":b"CICMMI-0.2.2-ALPHA\n",p+"BACKUP/README.TXT":b"Original working HMI files are saved here. Keep this folder.\n"})
files[p+"SHA256.JSON"]=(json.dumps({n:sha(b) for n,b in sorted(files.items())},indent=2)+"\n").encode()
out=Path(sys.argv[1])
with zipfile.ZipFile(out,"x",zipfile.ZIP_DEFLATED) as z:
    for n,b in sorted(files.items()):z.writestr(n,b)
with zipfile.ZipFile(out) as z:
    assert z.testzip() is None and all(z.read(n)==b for n,b in files.items())
    assert z.read(p+"NEXT/AAPlugin.xml")==z.read(p+"BASE10/AAPlugin.xml")
    assert transform(z.read("copie_scr.sh"))==(H/"launcher.sh").read_bytes()
    assert not any(n.endswith("SEED.BIN") for n in z.namelist())
print(out, out.stat().st_size, sha(out.read_bytes()))

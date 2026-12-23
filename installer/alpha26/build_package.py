from pathlib import Path
import hashlib,json,sys,zipfile
ROOT=Path(__file__).resolve().parents[2];W=ROOT.parent;H=Path(__file__).parent
sys.path.insert(0,str(ROOT/"aa/tools"))
from encdec_sh import transform
sha=lambda b:hashlib.sha256(b).hexdigest()
prior=Path(sys.argv[2]) if len(sys.argv)>2 else W/"deliverables/BMW-CIC-MMI-0.2.5-alpha.zip"
files={}
p="CICMMI26/"
with zipfile.ZipFile(prior) as z:
    for n in z.namelist():
        if n.startswith(("CICMMI25/BASE/","CICMMI25/BASE10/","CICMMI25/BASE20/","CICMMI25/BASE21/","CICMMI25/BASE22/","CICMMI25/BASE24/","CICMMI25/NEXT/","CICMMI25/RADIO/","LICENSES/")):
            files[n.replace("CICMMI25/",p,1)]=z.read(n)
    for f in ("ABI-BACKEND.JSON","ABI-RADIO.JSON","ABI-HMI.JSON","cic-loader","RADIO.ID"):
        files[p+f]=z.read("CICMMI25/"+f)
    for f in ("AAPlugin.so","AAPlugin.xml"):
        files[p+"BASE25/"+f]=z.read("CICMMI25/NEXT/"+f)
    files[p+"NEXT/AAPlugin.so"]=(W/"alpha26-hmi/AAPlugin.experimental.so").read_bytes()
    files[p+"ABI-HMI.JSON"]=(W/"alpha26-hmi/abi-report.json").read_bytes()
    new_payload={
        p+"RADIO/libcicaa.launch26.so": W/"aa-backend26/libcicaa.experimental.so",
        p+"RADIO/cic_radio_supervisor26": W/"radio-sh4-26/cic_radio_supervisor.experimental",
        p+"ABI-BACKEND.JSON": W/"aa-backend26/abi-report.json",
        p+"ABI-RADIO.JSON": W/"radio-sh4-26/abi-report.json",
    }
    for n,path in new_payload.items():files[n]=path.read_bytes()
    for n in ("PREPARE.ps1","ELSO_MAG.py","OLVASS_EL.txt"):files[n]=(H/n).read_bytes()
    files[p+"alpha.sh"]=(H/"alpha.sh").read_bytes()
    files.update({"copie_scr.sh":transform((H/"launcher.sh").read_bytes()),"MMIMODE.TXT":b"INSTALL\n","CICBOOT.TXT":b"PENDING\n",p+"ALPHA.ID":b"CICMMI-0.2.6-ALPHA\n",p+"BACKUP/README.TXT":b"Recovery files are created automatically. Keep this folder.\n"})
    files[p+"SHA256.JSON"]=(json.dumps({n:sha(b) for n,b in sorted(files.items())},indent=2)+"\n").encode()
    out=Path(sys.argv[1])
    with zipfile.ZipFile(out,"x",zipfile.ZIP_DEFLATED) as dst:
        for n,b in sorted(files.items()):dst.writestr(n,b)
    with zipfile.ZipFile(out) as dst:
        assert dst.testzip() is None and all(dst.read(n)==b for n,b in files.items())
        assert transform(dst.read("copie_scr.sh"))==(H/"launcher.sh").read_bytes()
        assert dst.read(p+"NEXT/AAPlugin.xml")==dst.read(p+"BASE10/AAPlugin.xml")
        for n in dst.namelist():
            if n.startswith(p+"BASE25/"):
                assert dst.read(n)==z.read(n.replace(p+"BASE25/","CICMMI25/NEXT/",1))
            elif n not in new_payload and n.startswith((p+"RADIO/",p+"BASE")) or n==p+"NEXT/AAPlugin.xml":
                assert dst.read(n)==z.read(n.replace(p,"CICMMI25/",1))
        assert not any(n.endswith("SEED.BIN") for n in dst.namelist())
print(out, out.stat().st_size, sha(out.read_bytes()))

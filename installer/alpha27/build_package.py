from pathlib import Path
import hashlib,json,sys,zipfile
ROOT=Path(__file__).resolve().parents[2];W=ROOT.parent;H=Path(__file__).parent
sys.path.insert(0,str(ROOT/"aa/tools"))
from encdec_sh import transform
sha=lambda b:hashlib.sha256(b).hexdigest()
prior=Path(sys.argv[2]) if len(sys.argv)>2 else W/"deliverables/BMW-CIC-MMI-0.2.6-alpha.zip"
files={}
p="CICMMI27/"
with zipfile.ZipFile(prior) as z:
    for n in z.namelist():
        if n.startswith(("CICMMI26/BASE/","CICMMI26/BASE10/","CICMMI26/BASE20/","CICMMI26/BASE21/","CICMMI26/BASE22/","CICMMI26/BASE24/","CICMMI26/BASE25/","CICMMI26/NEXT/","CICMMI26/RADIO/","LICENSES/")):
            files[n.replace("CICMMI26/",p,1)]=z.read(n)
    for f in ("ABI-BACKEND.JSON","ABI-RADIO.JSON","ABI-HMI.JSON","cic-loader","RADIO.ID"):
        files[p+f]=z.read("CICMMI26/"+f)
    for f in ("AAPlugin.so","AAPlugin.xml"):
        files[p+"BASE26/"+f]=z.read("CICMMI26/NEXT/"+f)
    files[p+"NEXT/AAPlugin.so"]=(W/"alpha27-hmi/AAPlugin.experimental.so").read_bytes()
    files[p+"ABI-HMI.JSON"]=(W/"alpha27-hmi/abi-report.json").read_bytes()
    new_payload={
        p+"RADIO/libcicaa.launch27.so": W/"aa-backend27/libcicaa.experimental.so",
        p+"RADIO/cic_radio_supervisor27": W/"radio-sh4-27/cic_radio_supervisor.experimental",
        p+"RADIO/cic_radio_provider27": W/"radio-sh4-27/cic_radio_provider.experimental",
        p+"ABI-BACKEND.JSON": W/"aa-backend27/abi-report.json",
        p+"ABI-RADIO.JSON": W/"radio-sh4-27/abi-report.json",
    }
    for n,path in new_payload.items():files[n]=path.read_bytes()
    for n in ("PREPARE.ps1","ELSO_MAG.py","OLVASS_EL.txt"):files[n]=(H/n).read_bytes()
    files[p+"alpha.sh"]=(H/"alpha.sh").read_bytes()
    files.update({"copie_scr.sh":transform((H/"launcher.sh").read_bytes()),"MMIMODE.TXT":b"INSTALL\n","CICBOOT.TXT":b"PENDING\n",p+"ALPHA.ID":b"CICMMI-0.2.7-ALPHA\n",p+"BACKUP/README.TXT":b"Recovery files are created automatically. Keep this folder.\n"})
    files[p+"SHA256.JSON"]=(json.dumps({n:sha(b) for n,b in sorted(files.items())},indent=2)+"\n").encode()
    out=Path(sys.argv[1])
    with zipfile.ZipFile(out,"x",zipfile.ZIP_DEFLATED) as dst:
        for n,b in sorted(files.items()):dst.writestr(n,b)
    with zipfile.ZipFile(out) as dst:
        assert dst.testzip() is None and all(dst.read(n)==b for n,b in files.items())
        assert transform(dst.read("copie_scr.sh"))==(H/"launcher.sh").read_bytes()
        assert dst.read(p+"NEXT/AAPlugin.xml")==dst.read(p+"BASE10/AAPlugin.xml")
        for n in dst.namelist():
            if n.startswith(p+"BASE26/"):
                assert dst.read(n)==z.read(n.replace(p+"BASE26/","CICMMI26/NEXT/",1))
            elif n not in new_payload and n.startswith((p+"RADIO/",p+"BASE")) or n==p+"NEXT/AAPlugin.xml":
                assert dst.read(n)==z.read(n.replace(p,"CICMMI26/",1))
        assert not any(n.endswith("SEED.BIN") for n in dst.namelist())
print(out, out.stat().st_size, sha(out.read_bytes()))

from pathlib import Path
import hashlib,json,sys,zipfile
ROOT=Path(__file__).resolve().parents[2]; W=ROOT.parent; H=Path(__file__).parent
sys.path.insert(0,str(ROOT/"aa/tools"))
from encdec_sh import transform
sha=lambda b:hashlib.sha256(b).hexdigest()
prior=W/"deliverables/BMW-CIC-MMI-0.1.1-alpha.zip"
files={}
with zipfile.ZipFile(prior) as z:
    for f in ("AAPlugin.so","AAPlugin.xml","AAPlugin.manifest","libcicaa.so","cicaalive","dspload"):
        files["CICMMI21/BASE/"+f]=z.read("CICMMI11/"+("NEXT/" if f in ("AAPlugin.so","AAPlugin.xml") else "BASE/")+f)
    for f in ("AAPlugin.so","AAPlugin.xml"):
        files["CICMMI21/BASE10/"+f]=z.read("CICMMI11/BASE/"+f)
    for f in z.namelist():
        if f.startswith("LICENSES/"):files[f]=z.read(f)
with zipfile.ZipFile(W/"deliverables/BMW-CIC-MMI-0.2.0-alpha.zip") as z:
    for f in ("AAPlugin.so","AAPlugin.xml"):files["CICMMI21/BASE20/"+f]=z.read("CICMMI20/NEXT/"+f)
def add(name,path):files[name]=path.read_bytes()
p="CICMMI21/"
build=W/"alpha21-hmi-release"; radio=W/"radio-sh4-pair-ui-final"; aa=W/"aa-backend-pair-ui-release"
for name,source in (("AAPlugin.so","AAPlugin.experimental.so"),("AAPlugin.xml","AAPlugin.xml")):add(p+"NEXT/"+name,build/source)
add(p+"cic-loader",build/"cic-loader")
add(p+"RADIO/libcicaa.pairui.so",aa/"libcicaa.experimental.so")
for n in ("cic_radio_provider","cic_radio_supervisor"):add(p+"RADIO/"+n,radio/(n+".experimental"))
add(p+"RADIO/cic_radio_pair_ui",radio/"cic_radio_pair.experimental")
add(p+"RADIO/pair21.sh",H/"pair21.sh")
for n in ("rtl8821c_config.bin","rtl8821c_fw.bin","rtw8821c_fw.bin"):add(p+"RADIO/firmware/"+n,ROOT/"com/wireless/realtek"/n)
add("LICENSES/LICENCE.rtlwifi-firmware.txt",ROOT/"com/wireless/realtek/LICENCE.rtlwifi-firmware.txt")
for n,d in (("HMI",build),("BACKEND",aa),("RADIO",radio)):add(p+"ABI-"+n+".JSON",d/"abi-report.json")
for n in ("PREPARE.ps1","ELSO_MAG.py","OLVASS_EL.txt"):add(n,H/n)
add(p+"alpha.sh",H/"alpha.sh")
files.update({"copie_scr.sh":transform((H/"launcher.sh").read_bytes()),"MMIMODE.TXT":b"INSTALL\n","CICBOOT.TXT":b"PENDING\n",p+"ALPHA.ID":b"CICMMI-0.2.1-ALPHA\n",p+"RADIO.ID":b"CICMMI-0.2.0-ALPHA\n",p+"BACKUP/README.TXT":b"Original HMI files are saved here. Keep this folder.\n"})
files[p+"SHA256.JSON"]=(json.dumps({n:sha(b) for n,b in sorted(files.items())},indent=2)+"\n").encode()
out=Path(sys.argv[1])
with zipfile.ZipFile(out,"x",zipfile.ZIP_DEFLATED) as z:
    for n,b in sorted(files.items()):z.writestr(n,b)
with zipfile.ZipFile(out) as z:
    assert z.testzip() is None and all(z.read(n)==b for n,b in files.items())
    assert transform(z.read("copie_scr.sh"))==(H/"launcher.sh").read_bytes()
    assert not any(n.endswith("SEED.BIN") for n in z.namelist())
print(out, out.stat().st_size, sha(out.read_bytes()))

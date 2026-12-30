#!/usr/bin/env python3
"""Build a C1A-only clean dual-menu candidate with no credentials or entropy."""
import argparse, hashlib, json, pathlib, sys, tempfile, zipfile
HERE=pathlib.Path(__file__).resolve().parent
RC1="09e807da2ea9909e9a7be29ff051294b1ab359e722959bf576564b6bc2913140"
R4="18879d02977a2b95c37e2f56c6ad4bf377b613108f32813840bdc5af1abcfaff"
NATIVE="bc4c655e46583529280b7b85568c141d38cece71949ab99d0fd3a825a3e558e7"
PLUGIN="d61d211e67254e9f5bd4232f722983a7a4cb9a3cf0f27a72275f7bf0a99a5c56"
def digest(b): return hashlib.sha256(b).hexdigest()
def checked(path,sha):
    if digest(path.read_bytes())!=sha: raise ValueError(f"Incorrect pinned ZIP: {path.name}")
    return zipfile.ZipFile(path)
def build(rc1,r4,native,out):
    from encdec_sh import transform
    if out.exists(): raise ValueError("Output already exists")
    p={}
    with checked(rc1,RC1) as a, checked(r4,R4) as c, checked(native,NATIVE) as n:
        pre="CICMMI216/"
        p["flash/AAP/AAPlugin.so"]=a.read(pre+"NEXT/AAPlugin.so")
        p["flash/AAP/AAPlugin.manifest"]=a.read(pre+"BASE215/AAPlugin.manifest")
        xml=a.read(pre+"BASE215/AAPlugin.xml")
        if xml.count(b'text="BMW CIC MMI"')!=2: raise ValueError("AA descriptor")
        p["flash/AAP/AAPlugin.xml"]=xml.replace(b'text="BMW CIC MMI"',b'text="Android Auto"')
        for f in ("cicaalive","dspload","libcicaa.so"):
            p["hdd/aap/"+f]=a.read(pre+"RUNTIME/"+f)
        for f in ("ALPHA.ID","cic_radio_pair_ui213","cic_radio_provider212","cic_radio_supervisor212","libcicaa.launch214.so"):
            p["hdd/aap/radio/"+f]=a.read(pre+"RADIO/"+f)
        for f in ("rtl8821c_config.bin","rtl8821c_fw.bin","rtw8821c_fw.bin"):
            p["hdd/aap/radio/firmware/"+f]=a.read(pre+"RADIO/firmware/"+f)
            p["hdd/cpl/fw/"+f]=c.read("CPL/fw/"+f)
        p["hdd/aap/radio/backend21.on"]=b"ENABLED\n"
        p["hdd/aap/radio/autoconnect.off"]=b""
        report=json.loads(n.read("abi-report.json"))
        if report["sha256"]!=PLUGIN or digest(n.read("CPPlugin.experimental.so"))!=PLUGIN or report["runtime_verified"] is not False:
            raise ValueError("CP native build mismatch")
        p["flash/CPL/CPPlugin.so"]=n.read("CPPlugin.experimental.so")
        for f in ("CPPlugin.manifest","CPPlugin.xml"):
            p["flash/CPL/"+f]=n.read(f)
        p["hdd/cpl/CPPlugin.xml"]=n.read("CPPlugin.xml")
        for f in ("cicaalive","dspload","auxsrc","libcicplay.so"):
            p["hdd/cpl/"+f]=c.read("CPL/"+f)
        p["hdd/cpl/h264blob.bin"]=c.read("CPL/h264blob_2363004.bin")
        for f in ("autostart.off","name.txt","drive.txt","buttons.txt","maxfps.txt","logs.on"):
            p["hdd/cpl/"+f]=c.read("CPLSET/"+f)
        for f in ("icon_104.png","icon_156.png","icon_256.png"):
            p["hdd/cpl/icons/"+f]=c.read("ICONS/"+f)
        licenses={f:a.read(f) for f in a.namelist() if f.startswith("LICENSES/")}
        licenses.update({"CP-LICENSES/"+f:c.read(f) for f in ("LICENSE","NOTICE","LICENCE.rtlwifi-firmware.txt")})
    files={"BMWSCLEAN/"+k:v for k,v in p.items()}
    files.update(licenses)
    files["BMWSCLEAN/SIZES.TXT"]="".join(f"{len(v)} {k}\n" for k,v in sorted(p.items())).encode()
    files["BMWSCLEAN/PROVENANCE.json"]=json.dumps({"rc1_sha256":RC1,"r4_sha256":R4,"native_artifact_sha256":NATIVE,"native_build":report,"target":"C1A DSP 2363004","runtime_verified":False,"payload_count":len(p),"installer_revision":"R2"},indent=2).encode()
    for f in ("install.sh","BACKUP.TXT","ID"):
        files["BMWSCLEAN/"+f]=(HERE/f).read_bytes()
    for f in ("PREPARE.py","PREPARE.ps1","OLVASS_EL.txt"):
        files[f]=(HERE/f).read_bytes()
    files["copie_scr.sh"]=transform((HERE/"hook.sh").read_bytes())
    files["MMIMODE.TXT"]=b"INSTALL\n"
    files["CICBOOT.TXT"]=b"PENDING\n"
    files["SHA256.TXT"]="".join(f"{digest(v)}  {k}\n" for k,v in sorted(files.items())).encode()
    forbidden={"hu.key","hu.crt","certificate.p7b","identity.pk8","entropy.bin","ready211.on","bt_bonds.txt"}
    assert not any(pathlib.PurePosixPath(k).name.lower() in forbidden for k in files)
    with zipfile.ZipFile(out,"x",zipfile.ZIP_DEFLATED) as z:
        for k,v in files.items(): z.writestr(k,v)
    with zipfile.ZipFile(out) as z:
        assert z.testzip() is None
        assert transform(z.read("copie_scr.sh"))==(HERE/"hook.sh").read_bytes()
    print(f"Payload files: {len(p)}; ZIP {out.name} {out.stat().st_size} bytes SHA256 {digest(out.read_bytes())}")
if __name__=="__main__":
    a=argparse.ArgumentParser(description=__doc__)
    for name in ("rc1","r4","native","out"): a.add_argument(name,type=pathlib.Path)
    v=a.parse_args(); build(v.rc1,v.r4,v.native,v.out)


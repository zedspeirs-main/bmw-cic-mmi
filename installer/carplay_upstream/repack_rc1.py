"""Repackage the already saved upstream binaries. No target code rebuilt."""
import hashlib,json,zipfile,sys
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parents[1]/"aa/tools"))
from encdec_sh import transform
def digest(b):return hashlib.sha256(b).hexdigest()
def build(old,rc1,out):
    assert digest(old.read_bytes())=="c8baba0e7a961ee5f80a31a83499f2ce24d945e2392a2a5ff7926d7b42eb46f3"
    assert digest(rc1.read_bytes())=="09e807da2ea9909e9a7be29ff051294b1ab359e722959bf576564b6bc2913140"
    with zipfile.ZipFile(old) as z, zipfile.ZipFile(rc1) as a:
        assert z.testzip() is None and a.testzip() is None
        files={n:z.read(n) for n in z.namelist()}
        pairs=[("CICMMI216/NEXT/AAPlugin.so","BMWS/AA-216.so"),("CICMMI216/BASE215/AAPlugin.xml","BMWS/AA-OLD.xml"),("CICMMI216/BASE215/AAPlugin.manifest","BMWS/AA.manifest")]
        pairs.extend(("CICMMI216/RUNTIME/"+n,"BMWS/AA-RUNTIME/"+n) for n in ("libcicaa.so","cicaalive","dspload"))
        assert all(a.read(x)==files[y] for x,y in pairs)
    original=files["BMWS/cpl.sh"]
    assert original.count(b"USB=/fs/usb0\n")==1
    files["BMWS/cpl.sh"]=original.replace(b"USB=/fs/usb0\n",b"USB=${BMWS_USB:-/fs/usb0}\n")
    files["BMWS/install.sh"]=(HERE/"install.sh").read_bytes()
    hook=(HERE/"copie_scr.plain.sh").read_bytes()
    files["copie_scr.sh"]=transform(hook)
    assert transform(files["copie_scr.sh"])==hook
    end=b'prog "95 READING CIC INFO"\\ncpl_info\\nflush\\n'
    assert files["CPL/install.sh"].endswith(end)
    files["CPL/install.sh"]=files["CPL/install.sh"][:-len(end)]+b'if [ -n "$CPL_SKIP_INFO" ]; then\\n    echo CICINFO_SKIPPED\\nelse\\n    prog "95 READING CIC INFO"\\n    cpl_info\\nfi\\nflush\\n'
    files["BMWS/SIZES.TXT"]="".join(f"{len(data)} {name}\n" for name,data in sorted(files.items()) if name.startswith(("CPL/","CPLSET/","ICONS/","BMWS/AA-")) or name in ("BMWS/cpl.sh","BMWS/AA.manifest")).encode()
    files["OLVASS_EL.txt"]=(HERE/"OLVASS_EL.txt").read_bytes()
    files.pop("SHA256.JSON")
    files["SHA256.JSON"]=(json.dumps({n:digest(b) for n,b in sorted(files.items())},indent=2)+"\n").encode()
    assert not any(n.startswith("MFI/") for n in files)
    with zipfile.ZipFile(out,"x",zipfile.ZIP_DEFLATED) as z:
        for n,b in sorted(files.items()):z.writestr(n,b)
    with zipfile.ZipFile(out) as z:assert z.testzip() is None
if __name__=="__main__":build(*map(Path,sys.argv[1:]))

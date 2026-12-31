"""Repack R3 without changing native files, optional local authorized MFi."""
import hashlib,json,zipfile,sys
from pathlib import Path
HERE=Path(__file__).resolve().parent
def sha(data): return hashlib.sha256(data).hexdigest()
def build(source,output):
    with zipfile.ZipFile(source) as z:
        assert z.testzip() is None
        files={n:z.read(n) for n in z.namelist()}
    old=json.loads(files.pop('SHA256.JSON'))
    assert set(old)==set(files) and all(sha(data)==old[n] for n,data in files.items())
    files['BMWS/install.sh']=(HERE/'install.sh').read_bytes()
    # Do not replace native binaries or the known hook.
    original=files['CPL/install.sh']
    end=b'prog "95 READING CIC INFO"\ncpl_info\nflush\n'
    assert original.endswith(end)
    files['CPL/install.sh']=original[:-len(end)]+b'if [ -n "$CPL_SKIP_INFO" ]; then\n    echo CICINFO_SKIPPED\nelse\n    prog "95 READING CIC INFO"\n    cpl_info\nfi\nflush\n'
    files['BMWS/SIZES.TXT']=''.join(f'{len(d)} {n}\n' for n,d in sorted(files.items()) if n.startswith(('CPL/','CPLSET/','ICONS/','BMWS/AA-')) or n in ('BMWS/cpl.sh','BMWS/AA.manifest')).encode()
    doc=files['OLVASS_EL.txt'].decode().replace('R3 integrációs','R4 integrációs')
    doc+='\nR4: a telepítés végén elhagyja a felesleges rendszerinformáció-gyűjtést.\nA pontosan egyező, saját, már telepített C1A CarPlay fájlokat nem írja felül.\nA korábban félbeszakadt telepítés után újraindított CIC-en folytatja az AA XML véglegesítését.\n'
    files['OLVASS_EL.txt']=doc.encode()
    files['SHA256.JSON']=(json.dumps({n:sha(d) for n,d in sorted(files.items())},indent=2)+'\n').encode()
    with zipfile.ZipFile(output,'x',zipfile.ZIP_DEFLATED) as z:
        for n,d in sorted(files.items()): z.writestr(n,d)
    with zipfile.ZipFile(source) as a, zipfile.ZipFile(output) as b:
        assert b.testzip() is None
        diff={n for n in a.namelist() if a.read(n)!=b.read(n)}
        assert diff=={'BMWS/install.sh','CPL/install.sh','BMWS/SIZES.TXT','OLVASS_EL.txt','SHA256.JSON'},diff
if __name__=='__main__':build(*map(Path,sys.argv[1:]))

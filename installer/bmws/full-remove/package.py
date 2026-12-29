#!/usr/bin/env python3
import hashlib, pathlib, sys, zipfile
HERE=pathlib.Path(__file__).resolve().parent
from encdec_sh import transform
rc1=pathlib.Path(sys.argv[1]);out=pathlib.Path(sys.argv[2])
with zipfile.ZipFile(rc1) as z:
    helper=z.read('CICMMI216/RUNTIME/dspload')
    assert len(helper)==6048 and helper[:4]==b'\x7fELF'
    licenses={n:z.read(n) for n in z.namelist() if n.startswith('LICENSES/')}
hook=(HERE/'hook.sh').read_bytes(); assert transform(transform(hook))==hook
files={'copie_scr.sh':transform(hook),'BMWSREMOVE/ID':b'BMWS_REMOVE_R1\n','BMWSREMOVE/remove.sh':(HERE/'remove.sh').read_bytes(),'BMWSREMOVE/dspload':helper,'OLVASS_EL.txt':(HERE/'OLVASS_EL.txt').read_bytes(),'MMIMODE.TXT':b'REMOVE\n','CICBOOT.TXT':b'PENDING\n',**licenses}
files['SHA256.TXT']=''.join(f'{hashlib.sha256(v).hexdigest()}  {n}\n' for n,v in sorted(files.items())).encode()
with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED) as z:
    for n,v in files.items(): z.writestr(n,v)
with zipfile.ZipFile(out) as z:
    assert z.testzip() is None
    assert transform(z.read('copie_scr.sh'))==hook
    assert z.read('MMIMODE.TXT')==b'REMOVE\n'
    assert not any('identity.pk8' in n or 'certificate.p7b' in n for n in z.namelist())
print(out, out.stat().st_size, hashlib.sha256(out.read_bytes()).hexdigest())

import pathlib,sys,zipfile
here=pathlib.Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent.parent/'artifacts/pkg-tool'))
from encdec_sh import transform
out=pathlib.Path(sys.argv[1])
hook=(here/'hook.sh').read_bytes()
with zipfile.ZipFile(out,'x',zipfile.ZIP_DEFLATED) as z:
    z.writestr('copie_scr.sh',transform(hook))
    z.writestr('HMIAUDIT/ID','BMWS-CIC-HMI-REGISTRATION-AUDIT\n')
    z.writestr('HMIAUDIT/audit.sh',(here/'audit.sh').read_bytes())
    z.writestr('HMIOUT/READY.TXT','Prepared output directory\n')
    z.writestr('MMIMODE.TXT','CHECK\n')
    z.writestr('CICBOOT.TXT','PENDING\n')
    z.writestr('OLVASS_EL.txt',(here/'README.md').read_bytes())
with zipfile.ZipFile(out) as z:
    assert z.testzip() is None
    assert transform(z.read('copie_scr.sh'))==hook

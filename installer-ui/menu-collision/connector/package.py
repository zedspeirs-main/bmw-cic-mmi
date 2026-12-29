import sys, zipfile, pathlib, xml.etree.ElementTree as ET
here=pathlib.Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent.parent/'artifacts/pkg-tool'))
from encdec_sh import transform
src=pathlib.Path(sys.argv[1])
out=pathlib.Path(sys.argv[2])
mapping={'BMWS/AA-216.so':'AA-216.so','BMWS/AA.manifest':'AA.manifest','BMWS/AA-NEW.xml':'AA-NEW.xml','CPL/CPPlugin.so':'CPPlugin.so','CPL/CPPlugin.manifest':'CPPlugin.manifest','CPL/CPPlugin.xml':'CP-OLD.xml'}
with zipfile.ZipFile(src) as z:
    payload={v:z.read(k) for k,v in mapping.items()}
    for n in z.namelist():
        if n.startswith('AA-LICENSES/') or n in ('LICENSE','NOTICE','CPL-LICENSE.md','CPL-NOTICE.md','AAPLUGIN-LICENSE.md','AAPLUGIN-NOTICE.md'):
            payload['../'+n]=z.read(n)
old=payload['CP-OLD.xml']
assert old.count(b'applicationWeight="0"')==1
new=old.replace(b'applicationWeight="0"',b'applicationWeight="1"')
assert new.replace(b'applicationWeight="1"',b'applicationWeight="0"')==old
assert ET.fromstring(new).find('pluginApp').get('applicationWeight')=='1'
payload['CP-NEW.xml']=new
manifest=payload.pop('AA.manifest')
assert manifest.count(b'<id>0</id>')==1
payload['AA-0.manifest']=manifest
payload['AA-124.manifest']=manifest.replace(b'<id>0</id>',b'<id>124</id>')
assert ET.fromstring(payload['AA-124.manifest']).find('./config/dependencies/pluginAppConnector/id').text=='124'
assert payload['AA-124.manifest'].replace(b'<id>124</id>',b'<id>0</id>')==manifest
assert ET.fromstring(payload['CPPlugin.manifest']).find('./config/dependencies/pluginAppConnector/id').text=='137'
payload['OWNER']=b'BMWS-CIC-CPL-PR2-1\n'
payload['ID']=b'BMWS-CIC-MENU-CONNECTOR-R2\n'
payload['install.sh']=(here/'install.sh').read_bytes()
hook=(here/'hook.sh').read_bytes()
assert transform(transform(hook))==hook
with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED) as z:
    for n,b in payload.items():
        z.writestr(n[3:] if n.startswith('../') else 'MENUFIX/'+n,b)
    z.writestr('copie_scr.sh',transform(hook))
    z.writestr('CICBOOT.TXT','PENDING\n')
    z.writestr('MMIMODE.TXT','INSTALL\n')
    z.writestr('OLVASS_EL.txt',(here/'README.md').read_bytes())
with zipfile.ZipFile(out) as z:
    assert z.testzip() is None
    assert not any('mfi' in n.lower() for n in z.namelist())

import os,pathlib,subprocess,tempfile,zipfile,sys
p=pathlib.Path(sys.argv[1])
with tempfile.TemporaryDirectory() as td:
    r=pathlib.Path(td)
    usb=r/'usb'
    with zipfile.ZipFile(p) as z: z.extractall(usb)
    flash=r/'flash'
    aa=r/'aa'
    cp=r/'cp'
    b=r/'bin';libs=r/'libs'
    for d in [flash/'AAP',flash/'CPL',flash/'A4AApp',aa/'radio',aa/'logs',cp/'logs',b,libs]:d.mkdir(parents=True)
    for n in ('AAP/AAPlugin.manifest','AAP/AAPlugin.xml','AAP/AAPlugin.so','CPL/CPPlugin.manifest','CPL/CPPlugin.so','A4AApp/A4AApp.manifest'):(flash/n).write_text(n)
    (aa/'radio/hmi22.boot').write_text('HMI_CREATE_ENTER\nHMI_INIT_DONE\n')
    (aa/'logs/plugin.log').write_text('HMI: hello\npairkey=ignore\n')
    (cp/'logs/plugin.log').write_text('cpl.menu.loaded\npassword=ignore\n')
    (cp/'CPPlugin.xml').write_text('<pluginApps/>')
    (libs/'HmiMain').write_bytes(b'firmware executable mock')
    for n in ('libAppFramework.A.so','libCoreFramework.A.so'):(libs/n).write_bytes(n.encode())
    for name,payload in [('pidin','echo HmiMain AAPlugin.so CPPlugin.so'),('sloginfo','echo AAPlugin registration failed; echo VIN=ignore'),('sync',':'),('sleep','/bin/sleep 0.02')]:
        f=b/name;f.write_text('#!/bin/sh\n'+payload+'\n');f.chmod(0o755)
    s=(usb/'HMIAUDIT/audit.sh').read_text()
    for a,c in [('/usr/Hmi/data/ro/Plugins',flash),('/mnt/EFS_RO/Hmi/data/ro/Plugins',flash),('/mnt/hbdebug/aap',aa),('/mnt/hbdebug/cpl',cp),('/usr/Hmi/bin/HmiMain',libs/'HmiMain'),('/lib/dll/',str(libs)+'/'),('PATH=/bin:',f'PATH={b}:/bin:')]:
        s=s.replace(a,str(c))
    f=r/'audit.sh';f.write_text(s)
    snap={x:x.read_bytes() for d in (flash,aa,cp,libs) for x in d.rglob('*') if x.is_file()}
    proc=subprocess.run(['bash',str(f),str(usb)],capture_output=True,text=True)
    assert proc.returncode==0,(proc.stdout,proc.stderr)
    assert 'COPY_FAILURES=0' in proc.stdout,proc.stdout
    assert 'AUDIT_COMPLETE=YES' in proc.stdout
    assert 'password=ignore' not in proc.stdout and 'pairkey=ignore' not in proc.stdout
    out=usb/'HMIOUT'
    assert (out/'HmiMain').read_bytes()==(libs/'HmiMain').read_bytes()
    assert 'AAPlugin registration failed' in (out/'HMISLOG.TXT').read_text()
    assert 'VIN=ignore' not in (out/'HMISLOG.TXT').read_text()
    assert all(x.read_bytes()==y for x,y in snap.items())
    print('host audit scenario PASS; no source files changed; filtered SLOG; binary copies verified')
    (libs/'HmiMain').unlink()
    proc=subprocess.run(['bash',str(f),str(usb)],capture_output=True,text=True)
    assert proc.returncode==0 and 'COPY_FAILURES=1' in proc.stdout
    print('missing executable reported; partial audit completed')

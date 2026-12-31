import os,pathlib,tempfile,subprocess,zipfile,sys
with tempfile.TemporaryDirectory() as td:
    r=pathlib.Path(td)
    with zipfile.ZipFile(sys.argv[1]) as z: z.extractall(r/'usb')
    ref=r/'usb/MENUFIX'
    flash=r/'flash'
    reg=flash/'Hmi/data/ro/Plugins'
    aa=reg/'AAP'; cp=reg/'CPL'; ah=r/'hdd/aap'; ch=r/'hdd/cpl'
    for d in (aa,cp,ah/'radio',ch,r/'bin',reg/'A4AApp'): d.mkdir(parents=True)
    for n,d in [('AA-216.so',aa/'AAPlugin.so'),('AA-0.manifest',aa/'AAPlugin.manifest'),('AA-NEW.xml',aa/'AAPlugin.xml'),('CPPlugin.so',cp/'CPPlugin.so'),('CPPlugin.manifest',cp/'CPPlugin.manifest'),('CP-NEW.xml',ch/'CPPlugin.xml'),('OWNER',ch/'bmws.owner')]: d.write_bytes((ref/n).read_bytes())
    for p in (ah/'radio/autoconnect.off',ch/'autostart.off'): p.touch()
    (reg/'A4AApp/A4AApp.manifest').write_text('<id>124</id>')
    for n,b in [('pidin','echo procnto'),('sleep',':'),('sync',':'),('mount','echo "$@" >> "$TRACE"; exit 0')]:
        p=r/'bin'/n;p.write_text('#!/bin/sh\n'+b+'\n');p.chmod(0o755)
    s=(ref/'install.sh').read_text()
    for a,b in [('/mnt/EFS_RO',flash),('/mnt/hbdebug/aap',ah),('/mnt/hbdebug/cpl',ch),('PATH=/bin:',f'PATH={r}/bin:/bin:')]: s=s.replace(a,str(b))
    p=r/'install.sh';p.write_text(s)
    trace=r/'mount.trace'
    env=dict(os.environ,TRACE=str(trace))
    def run(mode,expected,marker):
        out=subprocess.run(['bash',str(p),mode,str(r/'usb')],capture_output=True,text=True,env=env)
        assert out.returncode==expected,(out.stdout,out.stderr)
        assert marker in out.stdout,out.stdout
        return out.stdout
    def check(n):
        assert (aa/'AAPlugin.manifest').read_bytes()==(ref/f'AA-{n}.manifest').read_bytes()
        assert (ch/'CPPlugin.xml').read_bytes()==(ref/'CP-NEW.xml').read_bytes()
        assert (reg/'A4AApp/A4AApp.manifest').read_text()=='<id>124</id>'
    log=run('INSTALL',0,'AA_CONNECTOR_AFTER=124');assert 'OTHER_MANIFEST_ID124=' in log;check(124)
    assert 'FLASH_READONLY=PASS' in log and 'REBOOT_READY=YES' in log
    mount_before=trace.read_text()
    run('INSTALL',0,'AA_CONNECTOR_ALREADY_SET=YES');assert trace.read_text()==mount_before
    run('ROLLBACK',0,'AA_CONNECTOR_AFTER=0');check(0)
    (ah/'autoconnect.on').touch()
    run('INSTALL',1,'ERROR=AA_AUTOCONNECT_ON');check(0)
    (ah/'autoconnect.on').unlink()
    (aa/'AAPlugin.manifest').chmod(0o644)
    (aa/'AAPlugin.manifest').write_text('unexpected')
    run('INSTALL',1,'ERROR=AA_MANIFEST_UNKNOWN')
    (aa/'AAPlugin.manifest').write_bytes((ref/'AA-0.manifest').read_bytes())
    # First rename fails, emergency restoration can succeed.
    f=r/'bin/mv';f.write_text('#!/bin/sh\nif [ ! -e "$TRACE.mv" ]; then touch "$TRACE.mv"; exit 1; fi\nexec /bin/mv "$@"\n');f.chmod(0o755)
    run('INSTALL',1,'EMERGENCY_ROLLBACK=PASS');check(0)
    f.unlink()
    # Projection busy never touches flash.
    (r/'bin/pidin').write_text('#!/bin/sh\necho procnto cicaalive\n')
    mount_before=trace.read_text()
    run('INSTALL',1,'ERROR=PROJECTION_BUSY');assert trace.read_text()==mount_before;check(0)
    print('7 host scenarios PASS (install, idempotency, rollback, unsafe state, unknown manifest, failed rename, active projection)')

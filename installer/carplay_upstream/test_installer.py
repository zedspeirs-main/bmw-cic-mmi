"""Simulate installer admission/rollback with a fake QNX filesystem.

Uses real package files but never executes any SH4 binary, mounts a live
filesystem, or uses a real MFi identity. This is not a QNX target test.
"""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

HERE = Path(__file__).resolve().parent
SCRIPT = (HERE / "install.sh").read_text()

def test(zip_path, baseline):
    with tempfile.TemporaryDirectory() as td:
        root=Path(td)
        usb=root/"usb"
        usb.mkdir()
        with zipfile.ZipFile(zip_path) as z:
            z.extractall(usb)
        aap=root/"flash/Hmi/data/ro/Plugins/AAP"
        aap.mkdir(parents=True)
        aah=root/"hbdebug/aap"
        aah.mkdir(parents=True)
        cph=root/"hbdebug/cpl"
        cpl=aap.parent/"CPL"
        pkg=usb/"BMWS"
        for name,src in (("AAPlugin.so",f"AA-{baseline}.so"),("AAPlugin.xml","AA-OLD.xml"),("AAPlugin.manifest","AA.manifest")):
            shutil.copyfile(pkg/src,aap/name)
        for f in (pkg/"AA-RUNTIME").iterdir(): shutil.copyfile(f,aah/f.name)
        aa_original=(aap/"AAPlugin.so").read_bytes()
        xml_original=(aap/"AAPlugin.xml").read_bytes()
        (aah/"radio").mkdir()
        for name in ("backend21.on","ready211.on"):
            (aah/"radio"/name).touch()
        bin=root/"bin"
        bin.mkdir()
        for name,content in {"mount":"#!/bin/sh\nexit 0\n","sync":"#!/bin/sh\nexit 0\n",
                             "sleep":"#!/bin/sh\nexit 0\n",
                             "pidin":f"#!/bin/sh\necho procnto\n[ ! -f '{root/'old-installer'}' ] || echo '/bin/ksh /fs/usb0/BMWS/cpl.sh'\n[ ! -f '{root/'busy'}' ] || echo cicaalive\nexit 0\n",
                             "df":"#!/bin/sh\necho 'disk 32768 32000 768 98% /fake'\n"}.items():
            f=bin/name; f.write_text(content); f.chmod(0o755)
        # Exact rewrite of every device/root path; no production test flags.
        src=SCRIPT.replace("/fs/usb0",str(usb)).replace("/mnt/EFS_RO",str(root/"flash")).replace("/mnt/hbdebug",str(root/"hbdebug")).replace("/mnt/hbuser",str(root/"hbuser")).replace("/tmp/cpl_dspload",str(root/"helper")).replace("/tmp/cpl_dsp.bin",str(root/"dsp")).replace("/bin/ksh","/bin/bash")
        src=src.replace("PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:", "PATH="+str(bin)+":/bin:/usr/bin:")
        driver=root/"install.sh"
        driver.write_text(src)
        def run(mode,expected,marker):
            r=subprocess.run(["bash",str(driver),mode,str(usb)],capture_output=True,text=True)
            assert r.returncode==expected and marker in r.stdout,(mode,r.returncode,r.stdout,r.stderr)
            assert (aap/"AAPlugin.so").read_bytes()==aa_original
            return r.stdout
        off=aah/"radio/autoconnect.off"
        on=aah/"autoconnect.on"
        saved=aah/".autoconnect.on.bmws-cpl.saved"
        on.write_bytes(b"ORIGINAL\n")
        def original_pref():
            assert not off.exists() and not saved.exists() and on.read_bytes()==b"ORIGINAL\n"
        original_pref()
        run("INSTALL",1,"ADD_AUTHORIZED_MFI_PAIR")
        assert not cph.exists()
        original_pref()
        # Synthetic placeholders only to exercise presence checks. Never
        # place these in a shipped package or run them against a phone.
        (usb/"MFI").mkdir()
        for name in ("certificate.p7b","identity.pk8"):
            (usb/"MFI"/name).write_text("TEST ONLY")
        run("CHECK",0,"PREFLIGHT=PASS")
        assert not cph.exists()
        original_pref()
        # Replace the upstream shell with the simulator, preserving its
        # expected byte length so the size gate still runs.
        size=(pkg/"cpl.sh").stat().st_size
        fake=f"""#!/bin/bash
set -e
mkdir -p '{cph}/mfi' '{cph}/fw' '{cph}/icons' '{cpl}'
cp '{usb}/CPL/'CPPlugin.so '{usb}/CPL/'CPPlugin.manifest '{cpl}/'
cp '{usb}/CPL/'CPPlugin.xml '{usb}/CPL/'libcicplay.so '{usb}/CPL/'cicaalive '{usb}/CPL/'dspload '{usb}/CPL/'auxsrc '{cph}/'
cp '{usb}/MFI/'* '{cph}/mfi/'
touch '{cph}/autostart.off'
cp '{usb}/CPL/fw/'* '{cph}/fw/'
cp '{usb}/ICONS/'*.png '{cph}/icons/'
cp '{usb}/CPL/h264blob_2363004.bin' '{cph}/h264blob.bin'
truncate -s 3448740 '{cph}/dvd_dm642_cpl.bin'
echo called >> '{root}/upstream-calls'
touch "$CPL_DEFER_REBOOT"
[ ! -f '{root}/fail' ] || exit 86
exit 0
"""
        assert len(fake)<size
        (pkg/"cpl.sh").write_bytes(fake.encode()+b"\n"+b"#"*(size-len(fake)-1))
        (root/"busy").touch()
        run("INSTALL",1,"PROJECTION_BUSY_UNPLUG_PHONE_AND_ADAPTER")
        assert not cph.exists()
        original_pref()
        (root/"busy").unlink()
        run("INSTALL",0,"INSTALL_RESULT=PASS")
        assert off.read_text().strip()=="BMWS_CPL_R3_MANUAL_ONLY"
        assert not on.exists() and saved.read_bytes()==b"ORIGINAL\n"
        assert (aap/"AAPlugin.xml").read_bytes()==(pkg/"AA-NEW.xml").read_bytes()
        assert (cpl/"CPPlugin.so").exists()
        # Emulate interrupted R3: CP installed but XML still old.
        (aap/"AAPlugin.xml").chmod(0o644)
        (aap/"AAPlugin.xml").write_bytes(xml_original)
        calls=(root/"upstream-calls").read_bytes()
        (root/"old-installer").touch()
        run("INSTALL",1,"PREVIOUS_CPL_INSTALLER_ACTIVE")
        (root/"old-installer").unlink()
        (root/"helper").touch()  # stale R3 helper; must not be executed or removed
        assert "CPL_ALREADY_INSTALLED=YES" in run("INSTALL",0,"INSTALL_RESULT=PASS")
        assert (root/"upstream-calls").read_bytes()==calls
        assert (root/"helper").exists()
        (root/"helper").unlink()
        assert (aap/"AAPlugin.xml").read_bytes()==(pkg/"AA-NEW.xml").read_bytes()
        # Verify mismatched installed DSP is not overwritten.
        dsp=cph/"dvd_dm642_cpl.bin"
        dsp.write_bytes(b"bad")
        run("INSTALL",1,"RESUME_DSP_SIZE")
        assert dsp.read_bytes()==b"bad"
        with dsp.open("wb") as target: target.truncate(3448740)
        run("INSTALL",0,"CPL_ALREADY_INSTALLED=YES")
        assert (root/"upstream-calls").read_bytes()==calls
        run("ROLLBACK",0,"ROLLBACK_RESULT=PASS")
        assert not (cpl/"CPPlugin.so").exists()
        assert (aap/"AAPlugin.xml").read_bytes()==xml_original
        assert (cph/"mfi/identity.pk8").exists()
        original_pref()
        # Simulated upstream error after flash write must restore.
        (root/"fail").touch()
        run("INSTALL",1,"EMERGENCY_ROLLBACK=PASS")
        assert not (cpl/"CPPlugin.so").exists()
        assert not (usb/"BMWS.REBOOT").exists()
        assert (aap/"AAPlugin.xml").read_bytes()==xml_original
        original_pref()
        (root/"fail").unlink()
        # A user-created off marker must survive success and rollback unchanged.
        off.write_bytes(b"USER\n")
        run("INSTALL",0,"INSTALL_RESULT=PASS")
        assert off.read_bytes()==b"USER\n" and not on.exists()
        run("ROLLBACK",0,"ROLLBACK_RESULT=PASS")
        assert off.read_bytes()==b"USER\n" and not saved.exists()
        off.unlink()
        original_pref()
        # Truncated payload rejected before any further flash writes.
        f=usb/"CPL/CPPlugin.so"
        f.write_bytes(f.read_bytes()[:-1])
        run("INSTALL",1,"PAYLOAD_SIZE:CPL/CPPlugin.so")
        assert not (cpl/"CPPlugin.so").exists()
        original_pref()
        print(f"PASS {baseline}: automatic pause, MFi gate, CHECK, busy restore, install, preserved AA, rollback preference restore, failed update restore, user off retained, truncation")
if __name__=="__main__":
    for baseline in (216,217): test(Path(sys.argv[1]),baseline)


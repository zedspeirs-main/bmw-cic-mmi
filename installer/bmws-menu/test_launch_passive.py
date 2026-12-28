import os
from pathlib import Path
import subprocess
import tempfile
import unittest

HERE=Path(__file__).resolve().parent

class PassiveLauncherTests(unittest.TestCase):
    def run_case(self, mode, check_result="pass", stale=False, action="check", transaction=False, readonly=False, no_change=False, menu_stale=""):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            usb=root/"usb"
            tmp=root/"tmp"
            pay=usb/"BMWSMENU"
            pay.mkdir(parents=True)
            tmp.mkdir()
            # Fake target renderer: only records whether the terminal state was observed.
            # The real script exercises the real process/receipt/lock handoff.
            renderer=pay/"bmws-splash.experimental"
            renderer.write_text("""#!/bin/sh
if [ "$TEST_MODE" = 'early-exit' ]; then exit 3; fi
if [ "$TEST_MODE" = 'no-ready' ]; then
    trap 'printf "%s\\n" DISPLAY_RESTORED=YES DISPLAY_TERMINAL=INCOMPLETE > "$TEST_TMP/bmws_splash_receipt"; exit 1' TERM
    while :; do sleep 0.1; done
fi
printf '%s\\n' DISPLAY_READY=YES > "$TEST_TMP/bmws_splash_ready"
while :; do
    if [ "$TEST_MODE" = 'lost-during-write' ] && grep -x INSTALL "$TEST_USB/calls" >/dev/null 2>&1; then exit 3; fi
    read -r line < "$TEST_TMP/bmws_inst_progress"
    case "$line" in
      '100 '*) terminal=SUCCESS; break;;
      'ERR '*) terminal=ERROR; break;;
    esac
    sleep 0.05
done
rm -f "$TEST_TMP/bmws_splash_ready"
if [ "$TEST_MODE" = 'restore-fail' ]; then exit 1; fi
if [ "$TEST_MODE" = 'wrong-terminal' ]; then terminal=INCOMPLETE; fi
printf '%s\\n' DISPLAY_RESTORED=YES "DISPLAY_TERMINAL=$terminal" > "$TEST_TMP/bmws_splash_receipt"
exit 0
""")
            if transaction: (pay/"TRANSACTION.ID").write_text("BMWS_RC1_TRANSACTION_DEV\n")
            if readonly: (pay/"READONLY.ID").write_text("BMWS_READONLY_PREVIEW\n")
            (pay/"dispatch.sh").write_bytes((HERE/"dispatch.sh").read_bytes())
            pkg=usb/"CICMMI216"
            pkg.mkdir()
            (pkg/"alpha.sh").write_text("""#!/bin/sh
printf '%s\\n' "$1" >> "$2/calls"
case "$1" in
CHECK)
    if [ "$TEST_CHECK" = pass ]; then printf '%s\\n' PREFLIGHT=PASS ALPHA_EXIT=0; exit 0; fi
    printf '%s\\n' ERROR=CHECK ALPHA_EXIT=1; exit 1 ;;
INSTALL|ROLLBACK)
    printf '%s\\n' BACKUP=PASS
    if [ "$TEST_MODE" = 'lost-during-write' ]; then sleep 2; fi
    if [ "$TEST_NO_CHANGE" = yes ]; then
        printf '%s\\n' NO_CHANGE=YES "${1}_RESULT=PASS" ALPHA_EXIT=0
    else
        printf '%s\\n' FLASH_READONLY=PASS "${1}_RESULT=PASS" CIC_RESTART_READY ALPHA_EXIT=0
    fi ;;
*) exit 99 ;;
esac
""")
            if stale:(tmp/"bmws_splash.lock").write_text("previous")
            if menu_stale:(tmp/menu_stale).write_text("previous")
            p=subprocess.run(["sh",str(HERE/"launch-passive.sh"),str(usb),str(tmp),"sh",action],
                             env=dict(os.environ,TEST_TMP=str(tmp),TEST_USB=str(usb),TEST_MODE=mode,TEST_CHECK=check_result,TEST_NO_CHANGE="yes" if no_change else "no"),
                             capture_output=True,text=True,timeout=30)
            log=(usb/"BMWSUI.TXT").read_text() if (usb/"BMWSUI.TXT").exists() else ""
            calls=(usb/"calls").read_text().splitlines() if (usb/"calls").exists() else []
            files=sorted(f.name for f in tmp.iterdir())
            return p.returncode,log,calls,files

    def test_check_pass_and_restoration(self):
        rc,log,calls,files=self.run_case("success")
        self.assertEqual((rc,calls,files),(0,["CHECK"],[]),log)
        self.assertIn("PREVIEW_RESULT=PASS",log)
        self.assertIn("DISPLAY_CLEANUP_CONFIRMED=1",log)
    def test_check_failure_visible(self):
        rc,log,calls,files=self.run_case("success","fail")
        self.assertEqual((rc,calls,files),(1,["CHECK"],[]),log)
        self.assertIn("ERROR_DISPLAYED=YES",log)
        self.assertNotIn("PREVIEW_RESULT=PASS",log)
    def test_early_renderer_exit_no_dispatch(self):
        rc,log,calls,files=self.run_case("early-exit")
        self.assertEqual((rc,calls),(1,[]),log)
        self.assertIn("SESSION_GUARD_RETAINED=YES",log)
        self.assertIn("bmws_splash.lock",files)
    def test_restore_failure_preserves_guard(self):
        rc,log,calls,files=self.run_case("restore-fail")
        self.assertEqual((rc,calls),(1,["CHECK"]),log)
        self.assertIn("SESSION_GUARD_RETAINED=YES",log)
        self.assertIn("bmws_splash.lock",files)
    def test_wrong_terminal_fails(self):
        rc,log,calls,files=self.run_case("wrong-terminal")
        self.assertEqual((rc,calls,files),(1,["CHECK"],[]),log)
        self.assertIn("ERROR=TERMINAL_NOT_CONFIRMED",log)
    def test_transaction_not_enabled_by_default(self):
        rc,log,calls,files=self.run_case("success",action="aa")
        self.assertEqual((rc,calls,files),(2,[],[]))
    def test_readonly_marker_vetoes_transaction(self):
        rc,log,calls,files=self.run_case("success",action="aa",transaction=True,readonly=True)
        self.assertEqual((rc,calls,files),(2,[],[]))
    def test_install_receipt(self):
        rc,log,calls,files=self.run_case("success",action="aa",transaction=True)
        self.assertEqual((rc,calls,files),(0,["CHECK","INSTALL"],[]),log)
        self.assertIn("TRANSACTION_RESULT=INSTALLED",log)
        self.assertIn("REBOOT_ELIGIBLE=YES",log)
    def test_rollback_receipt(self):
        rc,log,calls,files=self.run_case("success",action="rollback",transaction=True)
        self.assertEqual((rc,calls,files),(0,["CHECK","ROLLBACK"],[]),log)
        self.assertIn("TRANSACTION_RESULT=ROLLED_BACK",log)
    def test_display_failure_does_not_hide_committed_transaction(self):
        rc,log,calls,files=self.run_case("restore-fail",action="aa",transaction=True)
        self.assertEqual((rc,calls),(1,["CHECK","INSTALL"]),log)
        self.assertIn("TRANSACTION_RESULT=INSTALLED",log)
        self.assertIn("REBOOT_ELIGIBLE=NO",log)
        self.assertIn("bmws_splash.lock",files)
    def test_renderer_crash_during_write_does_not_abort_payload(self):
        rc,log,calls,files=self.run_case("lost-during-write",action="aa",transaction=True)
        self.assertEqual((rc,calls),(1,["CHECK","INSTALL"]),log)
        self.assertIn("TRANSACTION_RESULT=INSTALLED",log)
        self.assertIn("REBOOT_ELIGIBLE=NO",log)
        self.assertIn("bmws_splash.lock",files)
    def test_no_change_does_not_request_restart(self):
        rc,log,calls,files=self.run_case("success",action="aa",transaction=True,no_change=True)
        self.assertEqual((rc,calls,files),(0,["CHECK","INSTALL"],[]),log)
        self.assertIn("TRANSACTION_RESULT=NO_CHANGE",log)
        self.assertIn("REBOOT_ELIGIBLE=NO",log)
    def test_menu_guard_blocks_passive(self):
        for f in ("bmws_menu.lock","bmws_inst.state","bmws_instmenu","bmws_menu_receipt","bmws_inst_choice"):
            rc,log,calls,files=self.run_case("success",menu_stale=f)
            self.assertEqual((rc,calls,files),(2,[],[f]),log)
    def test_stale_guard_not_replaced(self):
        rc,log,calls,files=self.run_case("success",stale=True)
        self.assertEqual((rc,calls,files),(2,[],["bmws_splash.lock"]),log)

if __name__=="__main__":unittest.main()

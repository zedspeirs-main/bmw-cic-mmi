import os
from pathlib import Path
import subprocess
import tempfile
import unittest

HERE=Path(__file__).resolve().parent

class MenuHandoffTests(unittest.TestCase):
    def run_case(self, choice="check", mode="readonly", fault="", stale=""):
        with tempfile.TemporaryDirectory() as d:
            base=Path(d); usb=base/"usb"; tmp=base/"tmp"; pay=usb/"BMWSMENU"
            pay.mkdir(parents=True); tmp.mkdir()
            if mode in ("readonly","both"):
                (pay/"READONLY.ID").write_text("BMWS_READONLY_PREVIEW\n")
            if mode in ("write","both"):
                (pay/"TRANSACTION.ID").write_text("BMWS_RC1_TRANSACTION_DEV\n")
            if stale:(tmp/stale).write_text("old")
            (pay/"bmws-instmenu.experimental").write_text('''#!/bin/sh
echo "$1" > "$TEST_USB/menu-mode"
echo "$TEST_CHOICE" > "$TEST_TMP/bmws_inst_choice"
case "$TEST_FAULT" in
crash) exit 3 ;;
no-receipt) exit 0 ;;
stale-state) echo old > "$TEST_TMP/bmws_inst.state" ;;
esac
echo MENU_RESTORED=YES > "$TEST_TMP/bmws_menu_receipt"
[ "$TEST_FAULT" != bad-exit ]
''')
            (pay/"launch-passive.sh").write_text('''#!/bin/sh
for f in bmws_menu.lock bmws_inst.state bmws_instmenu bmws_menu_receipt bmws_inst_choice; do
    [ ! -e "$2/$f" ] || exit 91
done
echo "$4" >> "$1/passive-calls"
[ "$TEST_FAULT" != passive-fail ]
''')
            env=dict(os.environ,TEST_TMP=str(tmp),TEST_USB=str(usb),TEST_CHOICE=choice,TEST_FAULT=fault)
            p=subprocess.run(["sh",str(HERE/"launch-preview.sh"),str(usb),str(tmp),"sh"],env=env,capture_output=True,text=True,timeout=15)
            def read(name):
                f=usb/name
                return f.read_text().strip() if f.exists() else ""
            return p.returncode, read("menu-mode"), read("passive-calls"), read("BMWSMENUUI.TXT"), sorted(x.name for x in tmp.iterdir())
    def test_check_handoff(self):
        rc,mode,calls,log,files=self.run_case()
        self.assertEqual((rc,mode,calls,files),(0,"select-check","check",[]),log)
    def test_cancel_no_passive(self):
        rc,mode,calls,log,files=self.run_case("cancel")
        self.assertEqual((rc,calls,files),(0,"",[]),log)
    def test_write_veto_on_readonly(self):
        for mode in ("readonly","both"):
            rc,menu,calls,log,files=self.run_case("aa",mode)
            self.assertEqual((rc,menu,calls,files),(1,"select-check","",[]),log)
            self.assertIn("WRITE_CHOICE_VETOED",log)
    def test_transaction_modes(self):
        for action in ("aa","rollback"):
            rc,menu,calls,log,files=self.run_case(action,"write")
            self.assertEqual((rc,menu,calls,files),(0,"select-write",action,[]),log)
    def test_no_marker(self):
        self.assertEqual(self.run_case(mode="none")[:3],(2,"",""))
    def test_unconfirmed_cleanup(self):
        for fault in ("crash","no-receipt","stale-state"):
            rc,menu,calls,log,files=self.run_case(fault=fault)
            self.assertEqual((rc,calls),(1,""),log)
            self.assertIn("bmws_menu.lock",files)
            self.assertIn("MENU_GUARD_RETAINED=YES",log)
    def test_nonzero_native_even_with_receipt(self):
        rc,menu,calls,log,files=self.run_case(fault="bad-exit")
        self.assertEqual((rc,calls),(1,""),log)
    def test_stale_session_not_overwritten(self):
        for f in ("bmws_menu.lock","bmws_inst.state","bmws_splash.lock"):
            rc,menu,calls,log,files=self.run_case(stale=f)
            self.assertEqual((rc,menu,calls,files),(2,"","",[f]))
    def test_invalid_choice(self):
        rc,menu,calls,log,files=self.run_case("aa\nrollback","write")
        self.assertEqual((rc,calls),(1,""),log)
    def test_passive_failure_propagates(self):
        rc,menu,calls,log,files=self.run_case(fault="passive-fail")
        self.assertEqual((rc,calls,files),(1,"check",[]),log)

if __name__=="__main__":unittest.main()

"""Host-only sandbox tests of the real upgrade shell control flow."""
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import unittest

from build_upgrade import COMPONENTS, build, verify


def elf(suffix):
    header = bytearray(52)
    header[:7] = b"\x7fELF\x01\x01\x01"
    struct.pack_into("<HH", header, 16, 3, 42)
    return bytes(header) + suffix.encode()


HELPER = b'#!/bin/sh\n[ "$1" = verify ] && cmp -s "$2" "$3"\n'


class UpgradeTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.pkg = self.root / "fs/usb0/CICMMI"
        self.choices = {}
        self.installed = {}
        for comp, (required, targets) in COMPONENTS.items():
            base, nxt = (self.root / (comp + k) for k in ("-base", "-next"))
            base.mkdir()
            nxt.mkdir()
            self.choices[comp] = (base, nxt)
            hdd = self.root / "mnt/hbdebug" / comp.lower()
            flash = self.root / "mnt/EFS_RO/Hmi/data/ro/Plugins" / comp
            hdd.mkdir(parents=True)
            flash.mkdir(parents=True)
            (hdd / ("dvd_dm642_" + ("aa" if comp == "AAP" else "cpl") + ".bin")).write_bytes(b"DSP")
            (hdd / "language.hu").write_bytes(b"")
            (hdd / "user-settings.txt").write_bytes(b"keep")
            for name in required:
                content = HELPER if name == "dspload" else elf("old-" + name) if name.endswith(".so") else name.encode()
                (base / name).write_bytes(content)
                (nxt / name).write_bytes(elf("new-" + name) if name in targets else content)
                folder = flash if name.startswith(("AAPlugin.", "CPPlugin.")) else hdd
                path = folder / name
                path.write_bytes(content)
                path.chmod(0o755)
                self.installed[comp + "/" + name] = path

        self.bin = self.root / "bin"
        self.bin.mkdir()
        for name, script in {
            "mount": '#!/bin/sh\necho "$*" >> "$TEST_MOUNT_LOG"\nexit 0\n',
            "mv": '#!/bin/sh\ncase "$*" in *"$TEST_FAIL_TARGET"*) '
                  'if [ -n "$TEST_FAIL_TARGET" ] && [ ! -e "$TEST_FAIL_ONCE" ]; then '
                  'touch "$TEST_FAIL_ONCE"; exit 1; fi;; esac\nexec /bin/mv "$@"\n',
            "cp": '#!/bin/sh\ncase "$*" in *"$TEST_FAIL_COPY"*) '
                  'if [ -n "$TEST_FAIL_COPY" ]; then exit 1; fi;; esac\nexec /bin/cp "$@"\n',
            "sync": '#!/bin/sh\nexit 0\n',
        }.items():
            f = self.bin / name
            f.write_text(script)
            f.chmod(0o755)

    def package(self, components=("AAP", "CPL")):
        build(self.pkg, {c: self.choices[c] for c in components})
        verify(self.pkg)
        # Only the test copy has a fake root and mocked system commands.
        s = (self.pkg / "upgrade.sh").read_text()
        s = s.replace("ROOT=\n", f"ROOT={self.root}\n", 1)
        s = s.replace("PATH=/bin:", f"PATH={self.bin}:/bin:", 1)
        self.testscript = self.root / "test-upgrade.sh"
        self.testscript.write_text(s)

    def run_script(self, mode, **kwargs):
        env = dict(os.environ, TEST_MOUNT_LOG=str(self.root / "mount.log"),
                   TEST_FAIL_ONCE=str(self.root / "fail.once"), TEST_FAIL_TARGET="",
                   TEST_FAIL_COPY="")
        env.update(kwargs)
        return subprocess.run(["sh", str(self.testscript), mode], text=True, env=env,
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT)

    def approved(self):
        (self.pkg / "ALLOW_APPLY").touch()

    def baseline(self):
        for name, path in self.installed.items():
            comp, file = name.split("/")
            self.assertEqual(path.read_bytes(), (self.choices[comp][0] / file).read_bytes())

    def assert_settings(self):
        for comp in COMPONENTS:
            p = self.root / "mnt/hbdebug" / comp.lower()
            self.assertEqual((p / "user-settings.txt").read_bytes(), b"keep")
            self.assertTrue((p / "language.hu").is_file())

    def test_check_read_only_and_approval_required(self):
        self.package()
        checked = self.run_script("check")
        self.assertEqual(checked.returncode, 0, checked.stdout)
        self.assertFalse((self.root / "mount.log").exists())
        self.assertFalse((self.pkg / "backup").exists())
        self.assertNotEqual(self.run_script("apply").returncode, 0)
        self.baseline()

    def test_apply_and_rollback_both(self):
        self.package()
        self.approved()
        r = self.run_script("apply")
        self.assertEqual(r.returncode, 0, r.stdout)
        for comp, (_, mutable) in COMPONENTS.items():
            for name in mutable:
                self.assertEqual(self.installed[f"{comp}/{name}"].read_bytes(),
                                 (self.choices[comp][1] / name).read_bytes())
        self.assertTrue((self.pkg / "backup/READY").is_file())
        self.assert_settings()
        self.assertNotEqual(self.run_script("apply").returncode, 0)
        r = self.run_script("rollback")
        self.assertEqual(r.returncode, 0, r.stdout)
        self.baseline()
        self.assert_settings()

    def test_aa_only_leaves_cp_untouched(self):
        self.package(("AAP",))
        self.approved()
        r = self.run_script("apply")
        self.assertEqual(r.returncode, 0, r.stdout)
        self.assertEqual(self.installed["CPL/CPPlugin.so"].read_bytes(),
                         (self.choices["CPL"][0] / "CPPlugin.so").read_bytes())
        self.assertFalse((self.pkg / "backup/CPL").exists())

    def test_mismatched_runtime_refuses(self):
        self.package()
        self.approved()
        self.installed["AAP/libcicaa.so"].write_bytes(b"different runtime")
        self.assertNotEqual(self.run_script("apply").returncode, 0)
        self.assertFalse((self.root / "mount.log").exists())
        self.assertFalse((self.pkg / "backup").exists())

    def test_failure_after_partial_commit_restores(self):
        self.package()
        self.approved()
        r = self.run_script("apply", TEST_FAIL_TARGET="libcicplay.so.cicmmi.new")
        self.assertNotEqual(r.returncode, 0, r.stdout)
        self.assertIn("UPGRADE_FAILED_ROLLED_BACK", r.stdout)
        self.baseline()
        self.assert_settings()

    def test_backup_failure_no_mount(self):
        self.package()
        self.approved()
        r = self.run_script("apply", TEST_FAIL_COPY="backup/AAP/AAPlugin.so")
        self.assertNotEqual(r.returncode, 0, r.stdout)
        self.assertFalse((self.root / "mount.log").exists())
        self.baseline()

    def test_stage_space_failure_no_original_removed(self):
        self.package()
        self.approved()
        r = self.run_script("apply", TEST_FAIL_COPY="CPPlugin.so.cicmmi.new")
        self.assertNotEqual(r.returncode, 0, r.stdout)
        self.assertIn("UPGRADE_FAILED_ROLLED_BACK", r.stdout)
        self.baseline()

    def test_modified_backup_refuses_rollback(self):
        self.package()
        self.approved()
        r = self.run_script("apply")
        self.assertEqual(r.returncode, 0, r.stdout)
        (self.pkg / "backup/AAP/AAPlugin.so").write_bytes(b"bad")
        r = self.run_script("rollback")
        self.assertNotEqual(r.returncode, 0, r.stdout)

    def test_out_of_scope_change_and_tamper(self):
        (self.choices["AAP"][1] / "libcicaa.so").write_bytes(elf("different"))
        with self.assertRaisesRegex(ValueError, "outside"):
            self.package()
        shutil.copyfile(self.choices["AAP"][0] / "libcicaa.so", self.choices["AAP"][1] / "libcicaa.so")
        self.package()
        (self.pkg / "next/AAP/AAPlugin.so").write_bytes(b"tamper")
        with self.assertRaisesRegex(ValueError, "Hash mismatch"):
            verify(self.pkg)

    def test_rollback_restores_missing_target(self):
        self.package()
        self.approved()
        r = self.run_script("apply")
        self.assertEqual(r.returncode, 0, r.stdout)
        self.installed["CPL/CPPlugin.so"].unlink()
        r = self.run_script("rollback")
        self.assertEqual(r.returncode, 0, r.stdout)
        self.baseline()

    def test_lock_blocks_concurrent_update(self):
        self.package()
        self.approved()
        (self.pkg / ".upgrade.lock").mkdir()
        r = self.run_script("apply")
        self.assertNotEqual(r.returncode, 0, r.stdout)
        self.assertIn("Transaction locked", r.stdout)
        self.assertFalse((self.root / "mount.log").exists())
        self.baseline()

    def test_rollback_rejects_third_party_target(self):
        self.package()
        self.approved()
        r = self.run_script("apply")
        self.assertEqual(r.returncode, 0, r.stdout)
        self.installed["AAP/AAPlugin.so"].chmod(0o755)
        self.installed["AAP/AAPlugin.so"].write_bytes(b"third party")
        r = self.run_script("rollback")
        self.assertNotEqual(r.returncode, 0, r.stdout)
        self.assertEqual(self.installed["AAP/AAPlugin.so"].read_bytes(), b"third party")


if __name__ == "__main__":
    unittest.main()

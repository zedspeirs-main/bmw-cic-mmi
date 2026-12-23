"""Integration of independent radio binaries, using real code and host USB denial.

Run after: python3 tools/build_radio_service.py --out PATH
"""
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import unittest
from contextlib import ExitStack

BUILD = None

class Standalone(unittest.TestCase):
    def test_build_report(self):
        report = json.loads((BUILD / "build-report.json").read_text())
        self.assertEqual(report["platform"], "host NO USB support")
        self.assertFalse(report["target_runtime_verified"])
        for name in ("cic_radio_provider", "cic_radio_pair", "cic_radio_supervisor"):
            self.assertTrue((BUILD/name).is_file())
            needed = subprocess.check_output(["readelf", "-d", BUILD/name], text=True)
            self.assertNotIn("libcicplay", needed)
            self.assertNotIn("AAPlugin", needed)

    def test_usage(self):
        for name in ("cic_radio_provider", "cic_radio_pair", "cic_radio_supervisor"):
            r = subprocess.run([BUILD/name], stdin=subprocess.DEVNULL,
                               capture_output=True, timeout=5)
            self.assertNotEqual(r.returncode, 0)
            self.assertIn(b"usage", r.stderr.lower())

    def provider(self, full_entropy):
        with ExitStack() as stack:
            pairs = [tuple(stack.enter_context(s) for s in socket.socketpair()) for _ in range(3)]
            fds = tuple(pair[0].fileno() for pair in pairs)
            args = [BUILD/"cic_radio_provider", *map(str, fds), "01:00:00:00:00:00",
                    "02:03:04:05:06:07", "4de17a0052cb11e6bdf40800200c9a66",
                    "5", "CIC", "/test/fw", "/test/bonds", "5288"]
            with subprocess.Popen(args, pass_fds=fds, stderr=subprocess.PIPE) as p:
                try:
                    for pair in pairs:
                        pair[0].close()
                    pairs[2][1].sendall(os.urandom(4096 if full_entropy else 10))
                    pairs[2][1].close()
                    _, err = p.communicate(timeout=6)
                    self.assertEqual(p.returncode, 1)
                    self.assertEqual(b"QNX io-usb is not available" in err, full_entropy)
                    for pair in pairs[:2]:
                        pair[1].settimeout(1)
                        self.assertEqual(pair[1].recv(1), b"")
                finally:
                    if p.poll() is None:
                        p.kill()
                        p.wait()

    def test_short_entropy_prevents_usb(self):
        self.provider(False)

    def test_real_provider_refuses_host_usb(self):
        self.provider(True)

if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("usage: verify_radio_service_host.py BUILD_DIR")
    BUILD = Path(sys.argv.pop(1)).resolve()
    unittest.main()

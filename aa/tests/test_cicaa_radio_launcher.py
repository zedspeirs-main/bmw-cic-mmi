"""Full host HMI-worker -> supervisor -> radio service, fake hardware/GAL."""
import fcntl
import os
from pathlib import Path
import resource
import subprocess
import sys
import tempfile
import time

worker, supervisor, provider = map(os.path.abspath, sys.argv[1:])

def limits():
    resource.setrlimit(resource.RLIMIT_NOFILE, (128, 128))
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))

def locked(path, slot):
    try:
        with open(path, "r+b") as f:
            try:
                fcntl.lockf(f, fcntl.LOCK_EX | fcntl.LOCK_NB, 1, slot)
            except BlockingIOError:
                return True
            return False
    except FileNotFoundError:
        return False

def wait_for(predicate):
    end = time.monotonic() + 8
    while time.monotonic() < end:
        if predicate():
            return
        time.sleep(0.02)
    raise AssertionError("ownership timeout")

with tempfile.TemporaryDirectory() as work:
    for name in ("hu.crt", "hu.key"):
        (Path(work) / name).write_bytes(b"test")
    lock = Path(work) / "radio.lock"
    hung = Path(work) / "hung-provider"
    hung.write_text("#!" + sys.executable + "\nimport signal,time\nsignal.signal(signal.SIGTERM,signal.SIG_IGN)\nopen('hung.ready','w').close()\nwhile True: time.sleep(0.1)\n")
    hung.chmod(0o700)
    for mode in range(12):
        env = os.environ.copy()
        if 2 <= mode <= 4:
            env["CIC_TEST_HOLD_USB"] = "1"
        if mode >= 5:
            env["CIC_TEST_SYSTEM_ENTROPY"] = "1"
        p = subprocess.Popen([worker, supervisor, str(hung) if mode == 4 else provider, str(lock), str(mode)],
                             cwd=work, preexec_fn=limits, env=env,
                             stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        try:
            if mode == 3:
                wait_for(lambda: locked(lock, 0) and locked(lock, 1))
                p.kill()
            out, err = p.communicate(timeout=12)
            assert p.returncode == (-9 if mode == 3 else 0), (out, err, p.returncode)
            if mode == 0:
                assert "test entropy marker: 77" in out and "test entropy marker: 78" in out, out
            if mode == 1:
                assert "test entropy marker" not in out, out
            if mode == 5:
                assert "system entropy delivered to provider" in out and "system entropy: full supervised session passed" in out, out
                assert "test entropy marker" not in out, out
            if mode >= 6:
                assert "automatic transport scenario passed" in out, out
                assert ("system entropy delivered to provider" in out)==(mode in (6,7,8)),out
            wait_for(lambda: not locked(lock, 0) and not locked(lock, 1))
        finally:
            if p.poll() is None:
                p.kill()
                p.wait()
    print("HMI launcher: two real supervised sessions, partial TLS seed, cancel, HMI death, forced cleanup refusal system entropy and six automatic transport scenarios passed")

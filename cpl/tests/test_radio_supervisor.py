"""Supervisor integration: real provider + AA processes, simulated radio/TCP."""
import errno
import fcntl
import os
from pathlib import Path
import resource
import signal
import socket
import subprocess
import sys
import tempfile
import time

supervisor, provider, client = map(os.path.abspath, sys.argv[1:])
config = ["01:00:00:00:00:00", "02:03:04:05:06:07",
          "4de17a0052cb11e6bdf40800200c9a66", "5", "CIC", "/test/fw", "/test/bonds", "5288"]
def limits():
    # Keep the portable child close loop short and forbid test core dumps.
    resource.setrlimit(resource.RLIMIT_NOFILE, (128, 128))
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))

def launch(lock, data, attempts=1, hold=False, prov=provider, aa=client, cfg=config):
    src, sink = socket.socketpair()
    try:
        # Seed fixtures are deliberately deterministic; never used on hardware.
        sink.sendall(data)
        sink.close()
        env = os.environ.copy()
        if hold:
            env["CIC_TEST_HOLD_USB"] = "1"
        return subprocess.Popen(
            [supervisor, prov, aa, str(lock), str(src.fileno()), str(attempts), *cfg],
            pass_fds=(src.fileno(),), preexec_fn=limits, env=env,
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    finally:
        src.close()
        sink.close()

def seed(marker):
    return bytes([42, marker]) + bytes(4094)

def collect(proc, timeout=12):
    try:
        out, err = proc.communicate(timeout=timeout)
    except subprocess.TimeoutExpired:
        proc.kill()
        proc.communicate(timeout=5)
        raise
    return proc.returncode, out, err

def locked(path, slot):
    try:
        with open(path, "r+b") as f:
            try:
                fcntl.lockf(f, fcntl.LOCK_EX | fcntl.LOCK_NB, 1, slot)
            except OSError as e:
                if e.errno in (errno.EAGAIN, errno.EACCES):
                    return True
                raise
            fcntl.lockf(f, fcntl.LOCK_UN, 1, slot)
    except FileNotFoundError:
        return False
    return False

def wait_until(fn, timeout=5):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        if fn():
            return
        time.sleep(0.01)
    raise AssertionError("condition timeout")

with tempfile.TemporaryDirectory() as root:
    lock = Path(root) / "radio.lock"
    p = launch(lock, seed(21) + seed(22), attempts=2)
    rc, out, err = collect(p)
    assert rc == 0, (rc, out, err)
    assert out.count("AA IPC client: bootstrap confirmed") == 2, out
    assert "test entropy marker: 21" in out and "test entropy marker: 22" in out, out
    assert not locked(lock, 0) and not locked(lock, 1)
    print("supervisor: two sequential sessions; fresh entropy and cleanup verified")
    # No manual MAC addresses: protected single SSP bond and per-session station binding.
    bonds = Path(root) / "paired"
    bonds.mkdir(mode=0o700)
    bond = bonds / "bt_bonds.txt"
    bond.write_text("01:00:00:00:00:00 " + "34"*16 + " 8\n")
    bond.chmod(0o600)
    auto_cfg = ["paired", "auto", *config[2:6], str(bonds), config[7]]
    rc, out, err = collect(launch(lock, seed(28), cfg=auto_cfg))
    assert rc == 0 and "AA IPC client: bootstrap confirmed" in out, (rc,out,err)
    bond.chmod(0o644)
    rc, out, err = collect(launch(lock, seed(29), cfg=auto_cfg))
    assert rc == 1 and not out, (rc,out,err)
    print("supervisor: paired/auto mode succeeds with protected authenticated bond; insecure store refused")
    # Incomplete entropy must fail before spawning any provider/client.
    rc, out, err = collect(launch(lock, b"short", attempts=2))
    assert rc == 1 and not out, (rc, out, err)

    # Concurrent supervisor and orphan-provider exclusion.
    for sig in (signal.SIGTERM, signal.SIGKILL):
        p = launch(lock, seed(23), hold=True)
        try:
            wait_until(lambda: locked(lock, 0) and locked(lock, 1))
            rc, out, err = collect(launch(lock, seed(24)))
            assert rc == 1 and "owner lock unavailable" in err, (rc, out, err)
            p.send_signal(sig)
            rc, out, err = collect(p)
            assert rc == (0 if sig == signal.SIGTERM else -signal.SIGKILL), (rc, out, err)
            wait_until(lambda: not locked(lock, 0) and not locked(lock, 1))
        finally:
            if p.poll() is None:
                p.kill()
                p.wait(timeout=5)
    print("supervisor: duplicate owner denied, TERM and parent-death watchdog verified")

    # Simulate another provider retaining byte 1 without a supervisor.
    with open(lock, "r+b") as f:
        fcntl.lockf(f, fcntl.LOCK_EX | fcntl.LOCK_NB, 1, 1)
        rc, out, err = collect(launch(lock, seed(25)))
        assert rc == 1 and not out, (rc, out, err)
    # A peer refusing TERM must be killed/reaped and not retried.
    bad = Path(root) / "bad-provider"
    bad.write_text("#!" + sys.executable + "\nimport time\ntime.sleep(0.5)\nraise SystemExit(1)\n")
    bad.chmod(0o700)
    hung = Path(root) / "hung-client"
    hung.write_text("#!" + sys.executable + "\nimport signal,time\nsignal.signal(signal.SIGTERM,signal.SIG_IGN)\nprint('hung client started',flush=True)\nwhile True: time.sleep(0.1)\n")
    hung.chmod(0o700)
    rc, out, err = collect(launch(lock, seed(26)+seed(27), 2, prov=str(bad), aa=str(hung)))
    assert rc == 1 and out.count("hung client started") == 1, (rc, out, err)
    assert "no retry" in err and not locked(lock, 0), (rc, out, err)
    print("supervisor: forced termination stops retry; partial entropy and stale provider rejected")

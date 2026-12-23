import socket
import subprocess
import sys
import tempfile
from pathlib import Path

def frame(kind, data=b""):
    return bytes([1, kind]) + len(data).to_bytes(2, "big") + data

def exact(sock, n):
    b = b""
    while len(b) < n:
        chunk = sock.recv(n - len(b))
        assert chunk
        b += chunk
    return b

def take(sock):
    h = exact(sock, 4)
    assert h[0] == 1
    return h[1], exact(sock, int.from_bytes(h[2:4], "big"))

with tempfile.TemporaryDirectory() as work:
    for name in ("hu.crt", "hu.key"):
        (Path(work) / name).write_bytes(b"test")
    for mode in (0, 1, 2):
        a, b = socket.socketpair()
        c, d = socket.socketpair()
        with a, b, c, d:
            b.settimeout(4)
            d.settimeout(4)
            proc = subprocess.Popen([sys.argv[1], str(a.fileno()), str(c.fileno()), str(mode)],
                                    pass_fds=(a.fileno(), c.fileno()), cwd=work)
            a.close()
            c.close()
            try:
                if mode == 0:
                    cfg = (b"192.168.50.1".ljust(16, b"\0") +
                           b"CIC".ljust(33, b"\0") +
                           b"fresh-session".ljust(64, b"\0") +
                           bytes([2, 3, 4, 5, 6, 7]) + (5288).to_bytes(2, "big"))
                    b.sendall(frame(1, cfg))
                    assert take(b)[0] == 2
                    b.sendall(frame(2, bytes([0, 0, 0, 2])))
                    assert take(b)[0] == 2
                    b.sendall(frame(2, bytes([0, 2, 0, 7, 24, 0, 0, 2, 0, 6, 8, 0])))
                    assert take(b) == (3, b"")
                    b.sendall(frame(4))
                    assert exact(d, 1) == bytes([24])
                    d.sendall(bytes([23]))
                assert proc.wait(timeout=7) == 0
            finally:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait()
print("CICAA worker: wired, wireless, short entropy and cancellation passed")

"""Host simulated hardware; real standalone executable and independent AA client."""
import socket
import subprocess
import sys
from contextlib import ExitStack

daemon, client = sys.argv[1:]
def run(short_entropy=False):
    with ExitStack() as stack:
        ctl, projection, entropy = [
            tuple(stack.enter_context(s) for s in socket.socketpair()) for _ in range(3)
        ]
        descriptors = tuple(pair[0].fileno() for pair in (ctl, projection, entropy))
        args = [daemon, *map(str, descriptors), "01:00:00:00:00:00",
                "02:03:04:05:06:07", "4de17a0052cb11e6bdf40800200c9a66",
                "5", "CIC", "/test/fw", "/test/bonds", "5288"]
        provider = subprocess.Popen(args, pass_fds=descriptors)
        stack.callback(provider.kill)
        for pair in (ctl, projection, entropy):
            pair[0].close()
        # Deterministic entropy only in this simulated hardware test.
        entropy[1].sendall(bytes([42]) * (10 if short_entropy else 4096))
        entropy[1].close()
        if short_entropy:
            assert provider.wait(timeout=5) == 1
            assert ctl[1].recv(1) == b""
            return
        aa = subprocess.Popen([client, str(ctl[1].fileno()), str(projection[1].fileno())],
                              pass_fds=(ctl[1].fileno(), projection[1].fileno()))
        stack.callback(aa.kill)
        ctl[1].close()
        projection[1].close()
        assert aa.wait(timeout=8) == 0
        # A projection EOF is a terminal transport error, not a restart.
        assert provider.wait(timeout=5) == 1

run()
run(short_entropy=True)
print("standalone radio service: subprocess handshake and entropy rejection OK")

def frame(kind, data=b""):
    return bytes([1, kind]) + len(data).to_bytes(2, "big") + data

def exact(sock, n):
    result = b""
    while len(result) < n:
        chunk = sock.recv(n - len(result))
        assert chunk
        result += chunk
    return result

def take(sock):
    h = exact(sock, 4)
    assert h[0] == 1
    return h[1], exact(sock, int.from_bytes(h[2:4], "big"))

def invalid_provider(mode):
    with ExitStack() as stack:
        ctl, projection = [
            tuple(stack.enter_context(s) for s in socket.socketpair()) for _ in range(2)
        ]
        aa = subprocess.Popen([client, str(ctl[0].fileno()), str(projection[0].fileno()), "fail"],
                              pass_fds=(ctl[0].fileno(), projection[0].fileno()))
        stack.callback(aa.kill)
        ctl[0].close()
        projection[0].close()
        peer = ctl[1]
        peer.settimeout(2)
        config = (b"192.168.50.1".ljust(16, b"\0") +
                  b"CIC".ljust(33, b"\0") +
                  b"fresh-session".ljust(64, b"\0") +
                  bytes([2, 3, 4, 5, 6, 7]) + (5288).to_bytes(2, "big"))
        if mode == "timeout":
            pass
        elif mode == "bad-config":
            peer.sendall(frame(1, b"x" * 121))
        else:
            # Config header and body are deliberately fragmented.
            wire = frame(1, config)
            peer.sendall(wire[:2])
            peer.sendall(wire[2:10])
            peer.sendall(wire[10:])
            assert take(peer)[0] == 2
            peer.sendall(frame(2, bytes([0, 0, 0, 2])))
            assert take(peer)[0] == 2
            peer.sendall(frame(2, bytes([0, 2, 0, 7, 24, 0, 0, 2, 0, 6, 8, 0])))
            assert take(peer) == (3, b"")
            if mode == "bad-ack":
                peer.sendall(frame(2, b"x"))
            elif mode == "no-ack":
                peer.close()
        assert aa.wait(timeout=3) == 0

for mode in ("timeout", "bad-config", "bad-ack", "no-ack"):
    invalid_provider(mode)
print("AA IPC client: rejects malformed credentials, ACK and missing provider")

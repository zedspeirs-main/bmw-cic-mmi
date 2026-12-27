#!/usr/bin/env python3
"""Real parent launcher + fake process; no Bluetooth or vehicle interaction."""
import ctypes, pathlib, os, subprocess, tempfile, time
ROOT=pathlib.Path(__file__).resolve().parents[2]
matched=os.environ.get("CICAA_PHONE_MANAGER_TEST")=="1"
with tempfile.TemporaryDirectory() as td:
    r=pathlib.Path(td); radio=r/"radio";radio.mkdir()
    (radio/"backend21.on").touch()
    child=radio/("cic_radio_pair_ui31" if matched else "cic_radio_pair_ui")
    child.write_text("""#!/usr/bin/env python3
import os, socket, time, sys
assert sys.argv[1]=='--hmi'
assert sys.argv[4].endswith('/bonds211' if sys.argv[0].endswith('31') else '/bonds')
s=socket.socket(fileno=3)
mode=open(os.path.join(os.path.dirname(sys.argv[0]),'mode')).read()
if mode=='early':sys.exit(0)
if mode=='bad':s.sendall(b'C12x456\\n');sys.exit(1)
if mode=='hold':
    assert s.recv(1)==b'';sys.exit(1)
s.sendall(b'C00');time.sleep(.03);s.sendall(b'1234\\n')
p=b''
while len(p)<8:
    part=s.recv(8-len(p))
    if not part:sys.exit(1)
    p+=part
sys.exit(0 if p==b'Y001234\\n' else 1)
""");child.chmod(0o700)
    lib=r/"pair.so"
    subprocess.run(["cc","-shared","-fPIC","-Wall","-Wextra","-Werror","-DCICAA_HOST_TEST",*(["-DCICAA_PHONE_MANAGER"] if matched else []),
        '-DAAP_DIR="'+td+'"',"-I"+str(ROOT/"aa/src/common"),"-I"+str(ROOT/"shared"),
        str(ROOT/"aa/src/libcicaa/aa_pair_ui.c"),str(ROOT/"aa/src/libcicaa/aa_tcp.c"),"-pthread","-o",str(lib)],check=True)
    p=ctypes.CDLL(str(lib))
    p.cicaa_pair_poll.argtypes=[ctypes.c_void_p];p.cicaa_pair_confirm.argtypes=[ctypes.c_char_p]
    code=ctypes.create_string_buffer(7)
    def poll_until(states):
        end=time.monotonic()+3
        while time.monotonic()<end:
            state=p.cicaa_pair_poll(code)
            if state in states:return state
            time.sleep(.005)
        raise AssertionError(f"timeout, state {state}")
    def start(mode):
        (radio/"mode").write_text(mode)
        assert p.cicaa_pair_begin()==0
        assert p.cicaa_pair_begin()!=0
    start("normal")
    assert poll_until({2})==2 and code.value==b"001234"
    assert p.cicaa_pair_confirm(b"999999")!=0
    assert p.cicaa_pair_confirm(code.value)==0
    assert p.cicaa_pair_confirm(code.value)!=0
    assert poll_until({4,-1})==4
    start("normal");assert poll_until({2})==2
    p.cicaa_pair_cancel();assert poll_until({-1})==-1
    start("hold");p.cicaa_pair_cancel();assert poll_until({-1})==-1
    start("bad");assert poll_until({-1})==-1
    start("early");assert poll_until({-1})==-1
    (radio/"ready.on").touch();start("normal");assert poll_until({2})==2
    assert p.cicaa_pair_confirm(code.value)==0
    assert poll_until({4,-1})==4
    print("Pair UI parent: fragmented challenge, exact approval, duplicate launch/approval, cancel, malformed message, premature success, already paired: PASS")

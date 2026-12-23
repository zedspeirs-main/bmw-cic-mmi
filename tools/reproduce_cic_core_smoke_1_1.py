#!/usr/bin/env python3
"""Reproduce the exact field-tested 1.1 diagnostic from the 1.0 ZIP.
The _exit import bypasses normal exit handlers for this standalone smoke only.
This does not fix or establish the general QNX CRT shutdown ABI.
"""
from pathlib import Path
import argparse
import struct,hashlib,zipfile
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("source",type=Path,help="Exact CIC-MMI-Core-Smoke-1.0.zip")
parser.add_argument("out",type=Path,help="New output ZIP")
args=parser.parse_args()
assert hashlib.sha256(args.source.read_bytes()).hexdigest()=="9b5e2d7f26dfa92e6354ebcffc63ba9e21293d7d737489f4c5d2b8e621e66ad7"
with zipfile.ZipFile(args.source) as z:
    old=z.read("CICSMOKE/cic-core-smoke")
    dso=z.read("CICSMOKE/libcic_protocol.experimental.so")
assert hashlib.sha256(old).hexdigest()=='8da5294393cd1b7b0d44bf01bef7de4c390e7c0a752db2bc0359bd4a4c610c26'
b=bytearray(old)
u=lambda off:struct.unpack_from('<I',b,off)[0]
p=lambda off,x:struct.pack_into('<I',b,off,x)
def elfhash(s):
    h=0
    for ch in s:
        h=(h<<4)+ch
        g=h&0xf0000000
        if g:h^=g>>24
        h&=~g
    return h
# Confirm exact layout of the tested ELF before relocating strings.
assert b[0x194:0x1c2]==b'\0write\0dlopen\0dlsym\0_init_libc\0exit\0libc.so.2\0'
assert b[0x1c2:0x1c4]==b'\0\0'
assert u(0x134+5*16)==31
new=b[0x194:0x1c2].replace(b'\0exit\0',b'\0_exit\0')
assert len(new)==47
b[0x194:0x194+len(new)]=new
# The exit symbol's offset is unchanged; libc SONAME shifts one byte.
for off in range(0x804,0x89c,8):
    tag=u(off)
    if tag==1:
        assert u(off+4)==36
        p(off+4,37)
    if tag==10:
        assert u(off+4)==46
        p(off+4,47)
# Update the runtime string-table section size.
shoff=u(32); assert shoff==3128
p(shoff+4*40+20,47)
# Rebuild SysV hash table for all dynamic symbols.
nb,nc=u(0x108),u(0x10c)
assert (nb,nc)==(3,6)
buckets=[0]*nb;chains=[0]*nc
for i in range(1,nc):
    off=u(0x134+i*16)
    name=bytes(new[off:]).split(b'\0',1)[0]
    h=elfhash(name)%nb
    if not buckets[h]:buckets[h]=i
    else:
        j=buckets[h]
        while chains[j]:j=chains[j]
        chains[j]=i
for i,v in enumerate(buckets+chains):p(0x110+4*i,v)
# Keep offline symbol metadata consistent without modifying mapped sections.
strhdr=shoff+14*40
stroff,strlen=u(strhdr+16),u(strhdr+20)
st=bytes(b[stroff:stroff+strlen])
assert st.endswith(b'\0exit\0')
st=st[:-5]+b'_exit\0'
p(strhdr+16,len(b));p(strhdr+20,len(st));b.extend(st)
# Code and all relocations remain byte-identical.
assert b[0x1c4:0x804]==old[0x1c4:0x804]
assert b[0x89c:0x8bc]==old[0x89c:0x8bc]
def transform(data):
    seed=0x001be3ac
    def rand():
        nonlocal seed
        prev=seed
        r=((seed>>1)|(seed<<31))&0xffffffff
        r=(r+((r>>16)&255))&0xffffffff
        seed=(r-(((r>>8)&255)<<16))&0xffffffff
        return prev
    rand()
    return bytes(x^(rand()&255) for x in data)
launcher=b'''#!/bin/ksh
for D in "${0%/*}" . /fs/usb0 /fs/usb1 /fs/usb2 /mnt/usb0 /mnt/usb1 /fs/umass0 /fs/umass1 /mnt/umass0 /mnt/umass1
do
    [ -f "$D/CICBOOT.TXT" ] || continue
    read MARKER < "$D/CICBOOT.TXT"
    [ "$MARKER" = "CIC_TEST_PENDING" ] || continue
    echo "SCRIPT_STARTED=YES" > "$D/CICBOOT.TXT"
    echo "USB_MOUNT=$D" >> "$D/CICBOOT.TXT"
    uname -a >> "$D/CICBOOT.TXT" 2>&1
    sync
    echo "NATIVE_WRAPPER_START" >> "$D/CICBOOT.TXT"
    /bin/ksh -x "$D/CICRUN.SH" >> "$D/CICBOOT.TXT" 2>&1
    RC=$?
    echo "WRAPPER_EXIT=$RC" >> "$D/CICBOOT.TXT"
    sync
    exit 0
done
exit 1
'''
runner='''#!/bin/ksh
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
BASE=/fs/usb0/CICSMOKE
TMP_EXE=/tmp/cicmmi-smoke.$$
TMP_DSO=/tmp/libcic_protocol.experimental.so
echo NATIVE_TEST_V1_1_START
uname -a
check_size() (
    EXPECTED="$2"
    set -- $(ls -l "$1")
    echo "FILE_SIZE=$5 EXPECTED=$EXPECTED"
    [ "$5" = "$EXPECTED" ]
)
check_size "$BASE/cic-core-smoke" @SIZE@ || exit 2
check_size "$BASE/libcic_protocol.experimental.so" 37484 || exit 3
if [ -e "$TMP_EXE" ] || [ -e "$TMP_DSO" ]; then
    echo TEMP_FILE_ALREADY_EXISTS
    exit 4
fi
EXE_CREATED=0
DSO_CREATED=0
cleanup() {
    [ "$EXE_CREATED" = 1 ] && rm -f "$TMP_EXE"
    [ "$DSO_CREATED" = 1 ] && rm -f "$TMP_DSO"
}
trap cleanup 0
trap 'exit 1' 1 2 15
EXE_CREATED=1
cp "$BASE/cic-core-smoke" "$TMP_EXE" || exit 5
DSO_CREATED=1
cp "$BASE/libcic_protocol.experimental.so" "$TMP_DSO" || exit 6
cmp "$BASE/cic-core-smoke" "$TMP_EXE" || exit 7
cmp "$BASE/libcic_protocol.experimental.so" "$TMP_DSO" || exit 8
chmod 700 "$TMP_EXE" || exit 9
echo STAGE_CHECK=PASS
sync
(cd /tmp && "$TMP_EXE")
RC=$?
echo "NATIVE_EXIT=$RC"
if [ "$RC" -eq 0 ]; then
    echo NATIVE_RESULT=PASS
else
    echo NATIVE_RESULT=FAIL
fi
sync
exit "$RC"
'''.replace('@SIZE@',str(len(b))).encode()
assert transform(transform(launcher))==launcher
assert hashlib.sha256(dso).hexdigest()=='488f8d0a44d3af9576701d9d65396575dc6373023a1b3105488531c526f9d65b'
files={'copie_scr.sh':transform(launcher),'CICRUN.SH':runner,'CICBOOT.TXT':b'CIC_TEST_PENDING\n','CICSMOKE/cic-core-smoke':bytes(b),'CICSMOKE/libcic_protocol.experimental.so':dso,'OLVASS_EL.txt':b'CIC MMI standalone core smoke 1.1. Experimental _exit differential test. Extract to FAT32 root. Stationary vehicle only. Return CICBOOT.TXT. Does not install AA.\n'}
out=args.out
with zipfile.ZipFile(out,'x',zipfile.ZIP_DEFLATED) as z:
    for name,data in files.items():z.writestr(name,data)
with zipfile.ZipFile(out) as z:
    assert not z.testzip() and all(z.read(n)==d for n,d in files.items())
print('runner size',len(b),'sha',hashlib.sha256(b).hexdigest())
print('zip sha',hashlib.sha256(out.read_bytes()).hexdigest())

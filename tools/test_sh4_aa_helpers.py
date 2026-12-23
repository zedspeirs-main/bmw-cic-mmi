#!/usr/bin/env python3
"""Narrow opcode tests for the actual assembled SH4 AA compiler helpers."""
import argparse
import random
import struct
import subprocess
import tempfile
from pathlib import Path
from test_sh4_div32 import signed,MASK
def execute(code,entry,arg,src=None):
    r=[0x12340000+i for i in range(16)]
    r[4]=arg;r[5]=0x2000;r[15]=0x10000
    old=r[:];mem={}
    if src is not None:
        for i,v in enumerate(src):mem[r[5]+i*4]=v
    pc=entry;t=0;delay=None
    for _ in range(300):
        ins=struct.unpack_from("<H",code,pc)[0]
        n=(ins>>8)&15;m=(ins>>4)&15;imm=signed(ins&255,8)
        nxt=pc+2;past=delay;delay=None
        if ins==9:pass
        elif ins==11:delay=-1
        elif ins&0xf00f==0x2006:r[n]-=4;mem[r[n]]=r[m]
        elif ins&0xf00f==0x6006:r[n]=mem.pop(r[m]);r[m]+=4
        elif ins&0xf00f==0x6002:r[n]=mem[r[m]]
        elif ins&0xf00f==0x2002:mem[r[n]]=r[m]
        elif ins&0xf000==0x5000:r[n]=mem[r[m]+4*(ins&15)]
        elif ins&0xf000==0x1000:mem[r[n]+4*(ins&15)]=r[m]
        elif ins&0xf00f==0x2008:t=int(not(r[n]&r[m]))
        elif ins&0xf000==0xe000:r[n]=imm&MASK
        elif ins&0xf000==0x7000:r[n]=(r[n]+imm)&MASK
        elif ins&0xf0ff==0x4011:t=int(not(r[n]>>31))
        elif ins&0xf0ff==0x4000:t=r[n]>>31;r[n]=(r[n]<<1)&MASK
        elif ins&0xf0ff==0x4001:t=r[n]&1;r[n]>>=1
        elif ins&0xff00 in (0x8900,0x8b00):
            if t==int(ins&0xff00==0x8900):nxt=pc+4+imm*2
        elif ins&0xf000==0xa000:delay=pc+4+signed(ins&0xfff,12)*2
        else:raise AssertionError(hex(ins))
        if past is not None:
            assert delay is None and nxt==pc+2
            if past==-1:
                assert r[1:]==old[1:]
                if src is not None:
                    assert r[0]==old[0]
                    assert [mem[arg+i*4] for i in range(3)]==list(src)
                    assert [mem[0x2000+i*4] for i in range(3)]==list(src)
                return r[0]
            nxt=past
        pc=nxt
    raise AssertionError("instruction limit")
def main():
    p=argparse.ArgumentParser();p.add_argument("--prefix",default="sh4-linux-gnu-");a=p.parse_args()
    with tempfile.TemporaryDirectory() as td:
        o=Path(td)/"a.o";raw=Path(td)/"a.bin"
        subprocess.run([a.prefix+"as","-little","--isa=sh4","-o",o,Path(__file__).parent/"radio-sh4-abi/aa_helpers.S"],check=True)
        subprocess.run([a.prefix+"objcopy","-O","binary","-j",".text",o,raw],check=True)
        syms={x.split()[-1]:int(x.split()[0],16) for x in subprocess.check_output([a.prefix+"nm",o],text=True).splitlines()}
        code=raw.read_bytes();rng=random.Random(632)
        values=[0,0xffffffff]+[1<<i for i in range(32)]+[rng.getrandbits(32) for _ in range(1000)]
        for x in values:
            assert execute(code,syms["__clzsi2"],x)==32-x.bit_length()
            assert execute(code,syms["__ctzsi2"],x)==((x&-x).bit_length()-1 if x else 32)
        for _ in range(100):
            execute(code,syms["__movmemSI12_i4"],0x3000,[rng.getrandbits(32) for i in range(3)])
        print(f"AA SH4 helpers: {len(values)*2+100} opcode tests PASS, register preservation checked")
if __name__=="__main__":main()

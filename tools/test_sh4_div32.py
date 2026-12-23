#!/usr/bin/env python3
"""Check assembled division helpers with a narrow SH4 instruction interpreter.
Not a full SH4 emulator: unsupported opcodes fail, including delay slots.
"""
import argparse
import random
import struct
import subprocess
import tempfile
from pathlib import Path
MASK=0xffffffff
def signed(v,bits=32):
    return v-(1<<bits) if v&(1<<(bits-1)) else v
def execute(code,entry,a,b):
    regs=[0x11220000+i for i in range(16)]
    regs[4]=a;regs[5]=b;regs[15]=0x10000
    original=regs[:];stack={};pc=entry;t=0;delay=None
    for _ in range(500):
        ins=struct.unpack_from("<H",code,pc)[0]
        n=(ins>>8)&15;m=(ins>>4)&15;imm=signed(ins&255,8)
        next_pc=pc+2
        # Delay slots transfer after the next instruction, or finish RTS.
        old_delay=delay;delay=None
        if ins==0x0009:pass
        elif ins==0x000b:delay=-1
        elif ins&0xf00f==0x2006:
            regs[n]-=4;stack[regs[n]]=regs[m]
        elif ins&0xf00f==0x6006:
            regs[n]=stack.pop(regs[m]);regs[m]+=4
        elif ins&0xf00f==0x6003:regs[n]=regs[m]
        elif ins&0xf00f==0x600b:regs[n]=(-regs[m])&MASK
        elif ins&0xf00f==0x200a:regs[n]^=regs[m]
        elif ins&0xf00f==0x2008:t=int(not(regs[n]&regs[m]))
        elif ins&0xf00f==0x3002:t=int(regs[n]>=regs[m])
        elif ins&0xf00f==0x3008:regs[n]=(regs[n]-regs[m])&MASK
        elif ins&0xf000==0xe000:regs[n]=imm&MASK
        elif ins&0xf000==0x7000:regs[n]=(regs[n]+imm)&MASK
        elif ins&0xf0ff==0x4011:t=int(not(regs[n]>>31))
        elif ins&0xf0ff==0x4000:t=regs[n]>>31;regs[n]=(regs[n]<<1)&MASK
        elif ins&0xf0ff==0x4024:t,regs[n]=regs[n]>>31,((regs[n]<<1)|t)&MASK
        elif ins&0xf0ff==0x4010:regs[n]=(regs[n]-1)&MASK;t=int(regs[n]==0)
        elif ins&0xff00 in (0x8900,0x8b00):
            if t==int(ins&0xff00==0x8900):next_pc=pc+4+imm*2
        elif ins&0xf000==0xa000:delay=pc+4+signed(ins&0xfff,12)*2
        else:raise AssertionError(hex(ins))
        if old_delay is not None:
            assert delay is None and next_pc==pc+2
            if old_delay==-1:
                assert not stack and regs[1:]==original[1:]
                return regs[0]
            next_pc=old_delay
        pc=next_pc
    raise AssertionError("instruction limit")
def main():
    p=argparse.ArgumentParser();p.add_argument("--prefix",default="sh4-linux-gnu-");a=p.parse_args()
    with tempfile.TemporaryDirectory() as td:
        o=Path(td)/"div.o";raw=Path(td)/"div.bin"
        subprocess.run([a.prefix+"as","-little","--isa=sh4","-o",o,Path(__file__).parent/"radio-sh4-abi/div32.S"],check=True)
        subprocess.run([a.prefix+"objcopy","-O","binary","-j",".text",o,raw],check=True)
        entries={line.split()[-1]:int(line.split()[0],16) for line in subprocess.check_output([a.prefix+"nm",o],text=True).splitlines()}
        code=raw.read_bytes();rng=random.Random(236)
        edge=[0,1,2,0x7fffffff,0x80000000,0xfffffffe,0xffffffff]
        vectors=[(x,y) for x in edge for y in edge if y]+[(rng.getrandbits(32),rng.randrange(1,1<<32)) for _ in range(1000)]
        for x,y in vectors:
            assert execute(code,entries["__udivsi3"],x,y)==x//y
            sx,sy=signed(x),signed(y)
            expect=abs(sx)//abs(sy)*(-1 if (sx<0)!=(sy<0) else 1)
            assert execute(code,entries["__sdivsi3"],x,y)==expect&MASK
        print(f"SH4 division opcode checks: {len(vectors)*2} PASS (including register preservation)")
if __name__=="__main__":main()

from pathlib import Path
import tempfile,sys
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/"tools"))
from check_cic_imports import info
from build_radio_sh4 import run
abi=ROOT/"tools/radio-sh4-abi"; pre="sh4-linux-gnu-"; cc=pre+"gcc-14"
out=Path(sys.argv[1]).resolve(); libc=info(Path(sys.argv[2]))
with tempfile.TemporaryDirectory() as d:
    t=Path(d)
    run(cc,"-m4","-ml","-Wa,--isa=sh4","-std=c99","-Os","-ffreestanding","-fno-builtin","-fno-pic","-fno-pie","-fno-stack-protector","-nostdinc","-isystem",run(cc,"-print-file-name=include").strip(),"-I"+str(abi),"-c",ROOT/"installer/alpha21/loader.c","-o",t/"main.o")
    run(pre+"as","-little","--isa=sh4","-o",t/"start.o",abi/"start.S")
    imports={"_init_libc","_exit","write","close","alarm","dlopen","dlsym","dlerror"}
    assert imports<=libc["exports"],imports-libc["exports"]
    (t/"stub.S").write_text(".text\n"+"\n".join(f".global {s}\n.type {s},@function\n{s}:\n trapa #0" for s in sorted(imports))+"\n")
    run(pre+"as","-little","--isa=sh4","-o",t/"stub.o",t/"stub.S")
    run(pre+"ld","-EL","-shared","--hash-style=sysv","-soname","libc.so.2","-o",t/"libc.so.2",t/"stub.o")
    run(pre+"ld","-EL","--hash-style=sysv","-z","norelro","-z","nocombreloc","-z","now","-z","max-page-size=4096","-z","common-page-size=4096","--dynamic-linker=/usr/lib/ldqnx.so.2","-Ttext-segment=0x08040000","-e","_start","-o",out,t/"start.o",t/"main.o",t/"libc.so.2")
    actual=info(out);assert actual["imports"]==imports and actual["needed"]==["libc.so.2"]
    print(actual["sha256"])

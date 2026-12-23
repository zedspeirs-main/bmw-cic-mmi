#!/usr/bin/env python3
"""Host tests for the actual seed ratchet (test keys only, never production)."""
import hmac
import fcntl
import os
from pathlib import Path
import subprocess
import tempfile
ROOT=Path(__file__).resolve().parents[1]
def expected(key,n):
    next_key=hmac.digest(key,b"CIC MMI seed state v1","sha256")
    block=b"";out=b""
    for idx in range(1,(n+31)//32+1):
        block=hmac.digest(key,block+b"CIC MMI entropy output v1"+bytes([idx]),"sha256")
        out+=block
    return next_key,out[:n]
def main():
    m=ROOT/"aa/third_party/mbedtls"
    with tempfile.TemporaryDirectory() as td:
        d=Path(td);os.chmod(d,0o700);src=d/"test.c";exe=d/"test"
        src.write_text(r'''
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "radio_seed.h"
static int fail;
int __real_fsync(int);
int __wrap_fsync(int fd){return fail?-1:__real_fsync(fd);}
int main(int argc,char **argv){
  unsigned char out[4096];int r;size_t i;fail=argc==3;
  memset(out,0xa5,sizeof out);r=radio_seed_generate(argv[1],out,sizeof out);
  if(r){for(i=0;i<sizeof out;i++)if(out[i])return 4;return 1;}
  if(fwrite(out,1,sizeof out,stdout)!=sizeof out)return 5;return 0;
}
''')
        subprocess.run(["cc","-std=c99","-D_POSIX_C_SOURCE=200809L","-DMBEDTLS_SHA256_C",
                        '-DMBEDTLS_CONFIG_FILE="crypto_config.h"',"-pthread",
                        *["-I"+str(x) for x in (ROOT/"shared",ROOT/"tools/portable-core",m/"include",m/"library")],
                        str(src),str(ROOT/"shared/radio_seed.c"),str(ROOT/"tools/radio-sh4-abi/aa_zeroize.c"),
                        *[str(m/"library"/(n+".c")) for n in ("md","sha1","sha256","constant_time","platform_util")],
                        "-Wl,--wrap=fsync","-o",str(exe)],check=True)
        seed=d/"entropy.bin";key=bytes(range(1,33));seed.write_bytes(key);seed.chmod(0o600)
        for _ in range(3):
            key,exp=expected(key,4096)
            assert subprocess.check_output([exe,seed])==exp
            assert seed.read_bytes()==key
        seed.chmod(0o644)
        assert subprocess.run([exe,seed],capture_output=True).returncode==1
        assert seed.read_bytes()==key;seed.chmod(0o600)
        link=d/"link";link.symlink_to(seed)
        assert subprocess.run([exe,link],capture_output=True).returncode==1
        hard=d/"hard";os.link(seed,hard)
        assert subprocess.run([exe,seed],capture_output=True).returncode==1;hard.unlink()
        with seed.open("r+b") as lock:
            fcntl.lockf(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
            assert subprocess.run([exe,seed],capture_output=True).returncode==1
        r=subprocess.run([exe,seed,"fail"],capture_output=True)
        assert r.returncode==1 and not r.stdout
        expected_next,_=expected(key,4096)
        key=seed.read_bytes()
        assert key==expected_next
        nxt,exp=expected(key,4096)
        assert subprocess.check_output([exe,seed])==exp and seed.read_bytes()==nxt
        seed.write_bytes(b"short")
        assert subprocess.run([exe,seed],capture_output=True).returncode==1
        seed.write_bytes(bytes(32))
        assert subprocess.run([exe,seed],capture_output=True).returncode==1
        # Exercise the actual supervisor fallback, using a host-only open
        # wrapper simulating absent system random devices.
        src.write_text(r'''
#include <stdarg.h>
#define CIC_RADIO_SEEDED_ENTROPY
#define main supervisor_main
#include "radio_supervisor.c"
#undef main
int __real_open(const char *,int,...);
int __wrap_open(const char *p,int flags,...){
  if(!strcmp(p,"/dev/random")||!strcmp(p,"/dev/urandom")){errno=ENOENT;return -1;}
  if(flags&O_CREAT){va_list v;int mode;va_start(v,flags);mode=va_arg(v,int);va_end(v);return __real_open(p,flags,mode);}
  return __real_open(p,flags);
}
int main(int argc,char **argv){
  unsigned char out[SEED_BYTES];int source;
  (void)argc;
  source=entropy_open("system",argv[1]);
  if(source!=-2||entropy_read(source,out))return 1;
  return fwrite(out,1,sizeof out,stdout)==sizeof out?0:2;
}
''')
        subprocess.run(["cc","-std=c99","-D_POSIX_C_SOURCE=200809L","-DMBEDTLS_SHA256_C",
                        '-DMBEDTLS_CONFIG_FILE="crypto_config.h"',"-pthread",
                        *["-I"+str(x) for x in (ROOT/"supervisor",ROOT/"shared",ROOT/"tools/portable-core",m/"include",m/"library")],
                        str(src),str(ROOT/"shared/radio_seed.c"),str(ROOT/"tools/radio-sh4-abi/aa_zeroize.c"),
                        *[str(m/"library"/(n+".c")) for n in ("md","sha1","sha256","constant_time","platform_util")],
                        "-Wl,--wrap=open","-o",str(exe)],check=True)
        seed.write_bytes(key);seed.chmod(0o600)
        nxt,exp=expected(key,4096)
        assert subprocess.check_output([exe,d/"owner.lock"])==exp and seed.read_bytes()==nxt
        print("Supervisor with missing system random devices: real seeded source PASS")
        print("Seed ratchet: 4 independent HKDF/HMAC vectors, durable advancement, permission/symlink/hardlink/short/zero state rejection, fsync failure withholding: PASS")
if __name__=="__main__":main()

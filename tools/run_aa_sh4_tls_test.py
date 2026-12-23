#!/usr/bin/env python3
"""Actual libcicaa AA/GAL protocol + mbedTLS over simulated phone on Linux SH4."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
A=ROOT/"aa/src/libcicaa"

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc",default="sh4-linux-gnu-gcc")
    p.add_argument("--qemu",default="qemu-sh4")
    p.add_argument("--worker",action="store_true",help="Exercise actual wireless worker and IPC over local sockets")
    p.add_argument("--mbedtls",type=Path,default=ROOT/"aa/third_party/mbedtls")
    a=p.parse_args()
    m=a.mbedtls.resolve()
    with tempfile.TemporaryDirectory() as td:
        t=Path(td)
        # Match the production AA TLS source patch; do not modify submodule.
        patch=ROOT/"aa/patches/mbedtls-3.6.7-x509-utc-offset.patch"
        with (t/"x509.c").open("wb") as f:
            subprocess.run(["patch","-s","-o","-",str(m/"library/x509.c"),str(patch)],stdout=f,check=True)
        sources=[t/"x509.c" if f.name=="x509.c" else f for f in sorted((m/"library").glob("*.c"))
                 if f.name not in ("net_sockets.c","timing.c")]
        sources += [A/"aa_core.c",A/"aa_video.c",A/"aa_video_native.c",ROOT/"tools/portable-core/test_aa_tls.c"]
        flags=["-m4","-ml","-std=gnu99","-Os","-pthread","-DCICAA_HOST_TEST",
               '-DMBEDTLS_CONFIG_FILE="cicaa_config.h"', '-DAAP_DIR="."', '-DAAP_SEED="./seed"']
        flags += ["-I"+str(x) for x in (A,ROOT/"aa/src/common",m/"include",m/"library")]
        if a.worker:
            flags += ['-DCICAA_E2E_WORKER','-DCICAA_EXPERIMENTAL_RADIO',
                      '-I'+str(ROOT/"shared")]
            sources += [A/(n+".c") for n in ("cicaa","aa_radio_launcher","aa_radio_runtime",
                        "aa_radio_projection","aa_radio_ipc","aa_tcp","aa_wl_worker","aa_wl_bootstrap")]
        def compile_one(pair):
            i,src=pair;obj=t/f"{i}.o"
            subprocess.run([a.cc,*flags,"-c",str(src),"-o",str(obj)],check=True)
            return obj
        with ThreadPoolExecutor(max_workers=4) as pool:
            objs=list(pool.map(compile_one,enumerate(sources)))
        exe=t/"aa-tls.linux-sh4"
        subprocess.run([a.cc,"-m4","-ml","-static","-pthread","-o",str(exe),*map(str,objs)],check=True)
        subprocess.run(["openssl","req","-x509","-newkey","rsa:2048","-nodes","-days","1","-subj","/CN=CIC-LAB-ONLY",
                        "-keyout",str(t/"hu.key"),"-out",str(t/"hu.crt")],check=True,
                       stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        subprocess.run([a.qemu,str(exe),str(t/"hu.crt"),str(t/"hu.key")],cwd=t,check=True,timeout=90)
        usbtest=t/"usb-rx.linux-sh4"
        subprocess.run([a.cc,"-m4","-ml","-static","-std=c99","-Os","-Wall","-Wextra","-Werror",
                        "-I"+str(A),str(ROOT/"tools/portable-core/test_usb_rx.c"),"-o",str(usbtest)],check=True)
        subprocess.run([a.qemu,str(usbtest)],cwd=t,check=True,timeout=10)
if __name__=="__main__":
    main()

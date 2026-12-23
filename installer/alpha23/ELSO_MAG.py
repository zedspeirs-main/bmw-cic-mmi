#!/usr/bin/env python3
"""Generate a unique private entropy seed locally. Never publish or reuse it."""
import argparse
import os
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("output",type=Path)
    a=p.parse_args()
    fd=os.open(a.output,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600)
    with os.fdopen(fd,"wb") as f:
        f.write(os.urandom(32));f.flush();os.fsync(f.fileno())
    print("Private 32-byte seed created. Do not share, clone or restore it.")
if __name__=="__main__":main()

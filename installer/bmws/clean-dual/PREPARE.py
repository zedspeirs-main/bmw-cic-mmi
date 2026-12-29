#!/usr/bin/env python3
from pathlib import Path
import hashlib, secrets
root=Path(__file__).resolve().parent
for line in (root/"SHA256.TXT").read_text().splitlines():
    sha,name=line.split("  ",1)
    path=root/name
    if hashlib.sha256(path.read_bytes()).hexdigest()!=sha:
        raise SystemExit("CHECKSUM_FAIL="+name)
print("PACKAGE_SHA256=PASS")
p=root/"BMWSCLEAN"/"ENTROPY.BIN"
with p.open("xb") as f: f.write(secrets.token_bytes(32))
print("ENTROPY_READY=YES")

#!/usr/bin/env python3
"""Stage fresh AA files from the exact vehicle-tested 0.2.16 RC1 ZIP.

Host-only: does not produce a CIC USB installer, restore credentials or bonds,
modify firmware, or enable automatic connections. A target installer must
generate the DSP image from the stock image and copy the user's private AA
credentials locally on CIC.
"""
import argparse
import hashlib
import json
from pathlib import Path
import tempfile
import zipfile

RC1_SHA256 = "09e807da2ea9909e9a7be29ff051294b1ab359e722959bf576564b6bc2913140"
PREFIX = "CICMMI216/"
FILES = {
    "NEXT/AAPlugin.so":"flash/AAP/AAPlugin.so",
    "BASE215/AAPlugin.manifest":"flash/AAP/AAPlugin.manifest",
    "BASE215/AAPlugin.xml":"flash/AAP/AAPlugin.xml",
    **{f"RUNTIME/{name}":f"hdd/aap/{name}" for name in ("cicaalive","dspload","libcicaa.so")},
    **{f"RADIO/{name}":f"hdd/aap/radio/{name}" for name in (
        "ALPHA.ID","cic_radio_pair_ui213","cic_radio_provider212",
        "cic_radio_supervisor212","libcicaa.launch214.so",
        "firmware/rtl8821c_config.bin","firmware/rtl8821c_fw.bin",
        "firmware/rtw8821c_fw.bin")},
}
LICENSES = (
    "AAPLUGIN-LICENSE.md","AAPLUGIN-NOTICE.md","LICENCE.rtlwifi-firmware.txt","MBEDTLS-LICENSE.txt",
)

def digest(data):
    return hashlib.sha256(data).hexdigest()

def stage(zip_path, out):
    if digest(zip_path.read_bytes()) != RC1_SHA256:
        raise ValueError("Not the exact BMWS-CIC-AA-0.2.16-RC1 archive")
    if out.exists() or out.is_symlink():
        raise ValueError("Output must not exist")
    payload={}
    with zipfile.ZipFile(zip_path) as z:
        if len(z.namelist()) != len(set(z.namelist())):
            raise ValueError("Duplicate ZIP entries")
        hashes=json.loads(z.read(PREFIX+"SHA256.JSON"))
        names={PREFIX+k:v for k,v in FILES.items()}
        names.update({"LICENSES/"+n:"LICENSES/"+n for n in LICENSES})
        for src,target in names.items():
            b=z.read(src)
            if not b or digest(b)!=hashes[src]:
                raise ValueError("Archive entry mismatch: "+src)
            payload[target]=b
    # pair21.sh in RC1 is a legacy interactive helper for bonds/ready.on;
    # newer 0.2.16 uses the native HMI pairing executable and bonds211.
    payload["hdd/aap/radio/backend21.on"]=b"ENABLED\n"
    payload["hdd/aap/radio/autoconnect.off"]=b""
    manifest={
        "status":"STAGED_PAYLOAD_ONLY_NOT_AN_INSTALLER",
        "source_zip_sha256":RC1_SHA256,
        "files":{path:digest(b) for path,b in sorted(payload.items())},
        "target_requires":["private existing hu.crt and hu.key from user-authorized on-CIC backup",
                           "new 32-byte entropy.bin (never restore old entropy)",
                           "empty radio/bonds211 directory; absent ready211.on",
                           "stock DSP image checked and patched by RC1 dspload",
                           "transactional flash write with manifest last and rollback"],
        "automatic_connection":False,
        "vehicle_validated_clean_install":False,
    }
    out.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".stage-",dir=out.parent) as temp:
        staging=Path(temp)/"payload"
        staging.mkdir()
        for path,b in payload.items():
            p=staging/path
            p.parent.mkdir(parents=True,exist_ok=True)
            p.write_bytes(b)
        (staging/"hdd/aap/radio/bonds211").mkdir()
        (staging/"STAGE-MANIFEST.json").write_text(json.dumps(manifest,indent=2)+"\n")
        if out.exists() or out.is_symlink():
            raise ValueError("Output appeared while staging")
        staging.rename(out)
    return manifest

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("zip",type=Path)
    p.add_argument("out",type=Path)
    a=p.parse_args()
    print(json.dumps(stage(a.zip,a.out),indent=2))

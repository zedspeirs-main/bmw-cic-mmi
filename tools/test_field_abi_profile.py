#!/usr/bin/env python3
"""CI profile is metadata only; never confuse it with runtime validation."""
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace
from field_abi_profile import load,inputs,LIBC_SHA,BASE_SHA
from check_cic_imports import audit_profiles
# Synthetic fixtures exercise metadata logic without reading/uploading a
# field dump. Source identities are the already-pinned digests, not a
# claim that these test symbols were extracted from those files.
work=tempfile.TemporaryDirectory()
path=Path(work.name)/"fixture.json"
path.write_text(json.dumps({"schema":"cic-sh4-field-abi-v1",
    "libc":{"sha256":LIBC_SHA,"kind":3,"soname":"libc.so.2","exports":["open","close","read","write","dlopen"],"imports":[],"needed":[]},
    "baseline":{"sha256":BASE_SHA,"kind":3,"soname":"libcicaa.so","exports":[],"imports":["usbd_attach"],"needed":["libusbdi.so.2","libc.so.2"]}}))
libc,base=load(path)
assert libc["sha256"]==LIBC_SHA and base["sha256"]==BASE_SHA
assert {"open","close","read","write","dlopen"}<=libc["exports"]
assert "libusbdi.so.2" in base["needed"]
candidate={"path":"test","sha256":"0","needed":["libc.so.2","libusbdi.so.2"],"imports":{"read","usbd_attach"}}
r=audit_profiles(candidate,[libc])
assert not r["passed"] and r["missing_libraries"]==["libusbdi.so.2"]
assert r["missing_strong_imports"]==["usbd_attach"]
assert not r["runtime_verified"]
_,_,source=inputs(SimpleNamespace(abi_profile=path,libc=None,baseline=None))
assert source=="FIELD_SYMBOL_PROFILE"
with tempfile.TemporaryDirectory() as td:
    doc=json.loads(path.read_text());doc["libc"]["sha256"]="invalid"
    wrong=Path(td)/"wrong.json";wrong.write_text(json.dumps(doc))
    try:load(wrong)
    except ValueError:pass
    else:raise AssertionError("incorrect digest accepted")
    try:inputs(SimpleNamespace(abi_profile=path,libc=path,baseline=None))
    except ValueError:pass
    else:raise AssertionError("mixed input accepted")
work.cleanup()
print("Field ABI metadata: pinned source hashes, missing provider, mixed-input rejection PASS")

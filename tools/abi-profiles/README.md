# Approved field ABI interface profile

Generate a metadata snapshot locally from authorized target libraries:

    python3 tools/field_abi_profile.py --libc L-LIBC.SO --baseline LIBCICAA.SO --out profile.json

The approved cic-high-c1a.json snapshot contains only symbol names, loader
interface metadata and source ELF hashes. The native CI workflow uses it
for linking and import checks; it is not a full target ELF audit.
Run the native builder locally with actual --libc and --baseline paths, or
with an authorized --abi-profile path for symbol-only comparison. The
profile cannot prove the identity of the original ELF bytes at build time.
Never package relocatable objects as an installer. Real OEM files and
any other derived ABI metadata must remain local unless explicitly approved.

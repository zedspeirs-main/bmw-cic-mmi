# Private field ABI profile (local only)

Generate a metadata snapshot locally from authorized target libraries:

    python3 tools/field_abi_profile.py --libc L-LIBC.SO --baseline LIBCICAA.SO --out profile.json

The CI workflow without a field ABI produces relocatable objects only.
Run the native builder locally with actual --libc and --baseline paths, or
with an authorized --abi-profile path for symbol-only comparison. The
profile cannot prove the identity of the original ELF bytes at build time.
Never package relocatable objects as an installer. Real OEM files and
private derived ABI metadata must remain local unless explicitly approved.

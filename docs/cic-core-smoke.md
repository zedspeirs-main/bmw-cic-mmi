# CIC USB native core smoke (experimental)

Run the actual SDK-free portable project DSO in an isolated standalone native
process, then collect target library copies using the existing inventory
script. No AA installation, firmware/DSP patch, HMI activation, USB attach,
network service, or restart. The wrapper verifies package/staged POSIX cksums,
copies only its two files into a unique /tmp directory, executes there,
records exit status, cleans its own temp files, and prevents repeat execution.

```sh
python3 tools/build_cic_core_smoke.py --cc sh4-linux-gnu-gcc \
  --qemu qemu-sh4 --out /tmp/CIC-MMI-Core-Smoke-1.0.zip
python3 -m unittest discover -s tools -p test_cic_core_smoke.py
```

Unlike inventory-only stage 1, this deliberately attempts a standalone
experimental executable on the actual device before offline audit, while
leaving the installed system alone. Its five startup imports match symbols
seen in reference aapsplash and AAPlugin. Its QNX interpreter and calling
convention remain provisional. After startup it obtains an alarm, checks the
seven DSO libc imports with dlsym, then loads the real DSO with dlopen. It
runs a known WPA2 PMK vector and the actual AA bootstrap handshake using
only fixture data and an in-memory capture callback. It cannot connect to
a phone or display a UI; no vehicle API is used.

The exact DSO in the package was dynamically loaded with the Linux SH4 QEMU
loader using a Linux test-only libc SONAME alias, not included in the ZIP.
LIBC_IMPORTS, DSO_LOAD, CORE_EXPORTS, WPA2_PMK, AA_BOOTSTRAP all passed.
Five core regression executables also passed (one AF_UNIX case skipped).
Three USB wrapper host tests passed (isolation/one-shot, checksum corruption,
native error capture). The native runner is ET_EXEC/EM_SH/EF_SH4, imports
_init_libc, exit, write, dlopen, dlsym; DT_NEEDED libc.so.2; QNX interpreter
/usr/lib/ldqnx.so.2. No native QNX execution has been observed yet.

Return CICSMOKE and CICDIAG privately. NATIVE_RESULT=PASS indicates only the
isolated core test, not a fully functional Android Auto or CarPlay release.
The test requires a stationary vehicle and stable power; do not use while
driving. On errors, preserve the report. In particular failure before the
first native output may indicate QNX startup/import/loader incompatibility.

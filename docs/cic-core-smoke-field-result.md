# Physical CIC core smoke: passed (2026-12-22)

Target: BMW E61 CIC HIGH, QNX front 6.3.2, HB_SH7785 shle.
USB mount /fs/usb0. Stationary vehicle field test of standalone executable only.

## Observed results

Version 1.0 loaded the actual SDK-free DSO and passed every functional assertion, then terminated with SIGBUS at IP 0x00000001 (exit 138). Version 1.1 changed only the executable's dynamic exit import to _exit, updated its ELF string and SysV hash metadata, and used a field-compatible wrapper. Its test output was:

```
STAGE_CHECK=PASS
CIC-MMI-CORE-SMOKE-v1
LIBC_IMPORTS=PASS
DSO_LOAD=PASS
CORE_EXPORTS=PASS
WPA2_PMK=PASS
AA_BOOTSTRAP=PASS
CIC-MMI-CORE-SMOKE END PASS
NATIVE_EXIT=0
NATIVE_RESULT=PASS
WRAPPER_EXIT=0
```

Package SHA-256 (delivered 1.1 ZIP): 7b9e1d40571fafac1796e9381e4e0a345667744d6c1d2075151c6f8b948c3178.
Runner SHA-256: b7de307783c7e1c609ba9a94fda9f97aa62bd4ecc6ada5ec073b7b984c685482.
DSO SHA-256 (unchanged): 488f8d0a44d3af9576701d9d65396575dc6373023a1b3105488531c526f9d65b.

`python3 tools/reproduce_cic_core_smoke_1_1.py CIC-MMI-Core-Smoke-1.0.zip CIC-MMI-Core-Smoke-1.1.zip` reproduces all six ZIP entries byte-for-byte; ZIP timestamps may differ. The exact original input and binary are checked by SHA-256. Host mock wrapper success and failure/cleanup and SysV hash lookups passed. No fresh SH4 compilation was performed for 1.1. The source builder remains the earlier experimental build; the reproduction tool is intentionally separate.

## Field constraints

* The script must be encoded and the stick inserted after CIC startup.
* cksum was not present. cmp succeeded for both staged files.
* mkdir under /tmp returned ENOSYS; flat temporary files worked.
* The dumped libc/loader aliases were byte-identical (421888 bytes), exporting exit, _exit, _init_libc, dlopen and dlsym. No proprietary target dumps or credentials are committed here.
* _exit bypasses normal exit handlers; the precise cause of the original SIGBUS is not established, and general teardown ABI remains unverified.

## Scope and next work

Only standalone DSO loading, seven libc imports, the fixture WPA2 PMK and AA bootstrap were tested on the physical QNX unit. No real phone, wireless driver, audio, video, HMI, full AA/CarPlay or installed-system replacement was tested. Preserve the existing working wired AA installation. Next: use the collected target ABI to build and validate isolated networking/thread/USB boundaries before integrating the new protocol with the working HMI/transport.

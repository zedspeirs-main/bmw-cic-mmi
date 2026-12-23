# SDK-free CIC target capability probe

Purpose: reduce target ABI uncertainty before replacing the working AAPlugin.
The new tiny standalone executable uses only QNX libc startup and eight known
imports. It does not install a plugin, access the CAN bus, attach to USB,
change the HMI, start a network service, write to persistent storage or
generate/print entropy. It reports whether a private socketpair can exchange
one byte, whether required runtime symbols are visible, and whether the random
device nodes can be opened. An alarm bounds the diagnostic process; only run
manually on a parked vehicle or bench, not in HmiMain.

## Build and static check

```sh
sudo apt install gcc-sh4-linux-gnu binutils-sh4-linux-gnu
python3 tools/build_cic_probe.py --out /tmp/cic-probe
```

With a versioned compiler use `--cc sh4-linux-gnu-gcc-14`.
No QNX SDK, QNX headers, Linux CRT or Linux libraries are required. The
temporary link-only libc stub is a trap library, never included in the output.
The executable uses the QNX interpreter /usr/lib/ldqnx.so.2. The startup
calling convention was checked against the public AAPlugin 1.1.2 aapsplash
executable; the existing AAPlugin defines the QNX monotonic clock and dlopen
constants. Comparison with the reference is static, not hardware proof.
The new ELF uses EF_SH4 (reference aapsplash EF_SH3E), GNU_STACK, and a
BIND_NOW dynamic tag that the reference does not have. These remain loader
validation items, not patched away.

The same general standalone GNU cross-toolchain method is documented by
MMI3G-Toolkit (tested there on Audi, not on BMW):
https://github.com/dspl1236/MMI3G-Toolkit/blob/main/docs/CUSTOM_APPS.md

## On your CIC (manual, not an installer)

When a shell and file transfer are available, first copy inventory.sh and
run it with sh. Copy the actual libc.so.2 and any libsocket.so.* and
libusbdi.so.2 found on the owned device to your workstation for offline
inspection; do not modify those system libraries. Avoid unrelated data and
credentials.

On your workstation, audit the candidate against the actual library file,
not a linker stub:

```sh
python3 tools/check_cic_imports.py /tmp/cic-probe/cic-probe /path/to/cic/libc.so.2
```

Provide further copied dependencies if reported. Missing imports/libraries
block execution. This verifies symbol existence, not signatures or runtime
behavior. Once verified, copy only cic-probe and inventory.sh to a separate
temporary directory, e.g. /mnt/hbdebug/cic-probe (not /mnt/hbdebug/aap).
Run on the stationary CIC:

```sh
cd /mnt/hbdebug/cic-probe
sh inventory.sh
chmod 700 cic-probe
./cic-probe
```

Send the text from CIC-PROBE-v1 through END, or the exact error/exit status.
No USB installer or auto-executing script is generated. In particular a
positive urandom_open is only an open check, not an entropy quality claim.
A missing local socketpair or random device is a design input for the next
step, not permission to change system settings. Remove the diagnostic files
after the test if desired.

## Results on development runner

- GCC 14.2.0 and GNU binutils 2.44 compiled and linked the updated AAPlugin;
  the 1.1.2 reference gate passed with no new imports, dynamic tags or
  relocation types; target runtime is unverified.
- Probe compiled twice with identical SHA-256:
  62a9bf7d98a869fd28211b38864194a12c2651294135eba3f94f91d5d8ddb435.
- Host diagnostic completed; real SH ELF import-audit fixtures passed,
  including missing symbol/library and duplicate SONAME failure.
- Probe has not run on the CIC. Full wireless QNX provider/libcicaa are
  not linked, and the production installer is unchanged.

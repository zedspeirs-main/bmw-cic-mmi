# libcicaa replacement ABI gate

The installed wired Android Auto must remain usable while developing wireless
support. Compare any proposed full replacement with the actual installed
library before hardware testing. The 1.1.2 public release is a useful baseline,
not evidence that the owner's CIC runs an identical binary.

Extract only the library from the original release, then inspect it offline:

```sh
unzip -p AAPlugin-1.1.2-usb.zip AAP/libcicaa.so > /tmp/libcicaa-reference.so
python3 tools/check_libcicaa_abi.py --reference /tmp/libcicaa-reference.so
```

Actual reference SHA-256:
`2a9484c88a7009c3054feb489e2ab679a14a2ad39e6826cf8afa8ea8733d4972`.
There are 84 strong imports: 19 USB, 10 audio, 55 other. Ordered dependencies
are `libusbdi.so.2`, `libasound.so.2`, `libc.so.2`; 4 KiB segment alignment;
SH relocation types DIR32, GLOB_DAT, JMP_SLOT and RELATIVE.
All nine HMI-facing wired APIs are exported.

```sh
python3 tools/check_libcicaa_abi.py --reference /tmp/libcicaa-reference.so \
  --candidate /path/to/libcicaa.experimental.so --wireless
```

The wired HMI interface must be preserved, and all six wireless/automatic entry points
must exist. A changed import/dependency, dynamic tag or relocation type blocks
this strict reference gate until reviewed. ELF flag differences are reported,
not silently relabeled. Supply actual CIC provider ELF files with repeated
`--provider /path/to/library` to additionally run the existing dependency
closure/symbol audit. Even a clean result does not verify calling conventions,
OS structs, USB/audio setup, actual loading or runtime behavior.

The archived [OpenQNX source tree](https://github.com/vocho/openqnx) was examined as a possible header source. Its README notes a Momentics dependency for missing OS components. Its
public libc tree includes SH/POSIX declarations; the inspected platform header
contains an explicit QNX licensing notice. The archive did not contain
`sys/usbdi.h` or `sys/asoundlib.h`/asound headers needed by the complete native
AA transport. We have not incorporated those headers or redistributed QNX
source. No SDK-free full QNX libcicaa replacement is claimed.

The separate [portable core](sdk-free-portable-core.md) and Linux SH4 TLS
simulation can progress without those target libraries. Use the existing
[ABI probe](cic-sdk-free-probe.md) to collect actual target data before attempting
a replacement.

Field 1.1.1 baseline (the user's measured binary) differs from 1.1.2:
SHA256 11a37ce29df5e09a25a40422cb7e63c7e04583d74f0e8669183918800c7fbbaa;
its DT_NEEDED list is libusbdi.so.2 and libc.so.2, not libasound.so.2.
Use the field baseline when assessing replacements for this vehicle.

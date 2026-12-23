# Experimental QNX wireless build

The new radio entrypoint is in the existing libcicaa process. It passes
the radio projection transport to the existing aa_session() implementation
rather than launching a second AA protocol core. The legacy USB entrypoint
and the stock installer do not enable the experimental API.

## Host regression

`sh aa/tests/run_cicaa_radio_tests.sh`

This test links the actual libcicaa worker, bootstrap and projection runtime.
The GAL protocol core, USB and certificates are test doubles; this is not a
real Android Auto TLS/video/phone test. It checks sequential wired/wireless
sessions, concurrent-start refusal, descriptor close, independent injected TLS
entropy, entropy exhaustion, short input and bootstrap cancellation.

## Target build

```sh
python3 tools/build_wireless_qnx.py --plan
# On a builder with a verified QNX 6.3 SH4 compiler and target sysroot:
git submodule update --init --recursive
python3 tools/build_wireless_qnx.py --out build/wireless-qnx-lab
```

The latter requires QNX_HOST and QNX_TARGET (absolute paths) and the existing
ntosh-gcc-3.3.5 / ntosh-g++-3.3.5 tools. It calls GNU tools directly, not qcc
or the Momentics IDE. No QNX toolchain or SDK is distributed by this project.
MBEDTLS_DIR can point to the existing compatible mbed TLS source tree.

Output is deliberately separate from both stock USB installers. The build
requires real target link libraries, rejects unresolved references, checks
SH4 ELF class/endianness/machine/type, and marks output not for deployment.
The experimental `cicaa_start_wireless_provider(args, source_fd)` entrypoint
now launches the supervisor from the existing libcicaa worker. QNX uses the
documented spawn() descriptor map (no fork of the multithreaded HMI); Linux
host regression uses a test-only fork/exec implementation. The helper owns
the provider and both cooperative locks, not the HMI. A private watchdog
pipe revokes the radio if HmiMain ends or cancels; no retry is automatic.
The supervisor splits 8192 fresh bytes into separate 4096-byte WPA2 and TLS
pools. Neither incomplete seed nor an absent watchdog permits radio startup.
The source must be a trusted private non-network pipe or AF_UNIX stream,
already marked close-on-exec. No random fallback is enabled for wireless TLS.
AAPlugin optionally resolves the pending cancellation API, but Connect
continues to use the USB entrypoint by default; there is no menu activation
until a trusted source and actual provider configuration are available.

QNX 6.3.2 spawn reference:
https://betas.qnx.com/developers/docs/6.3.2/neutrino/lib_ref/s/spawn.html

The same host regression now exercises the real worker, supervisor and service
with fake USB/GAL/radio. Tests cover two sequential sessions, separate entropy
markers, incomplete second pool (no hardware startup), pending cancellation
and abrupt simulated HMI death with lock release. A non-cooperative provider
is killed/reaped by the helper, and a forced cleanup latches wireless restart
refusal in libcicaa. Target descriptor mapping,
other HMI process-spawn interactions and ownership versus legacy CarPlay
remain unverified. Only a trusted lab caller may use the experimental API.

## Remaining target gates

- Actual QNX compilation/linking and imported ABI validation (including
  clock, AF_UNIX and SIGPIPE-safe socket operations on the CIC image).
- Trusted HMI menu caller, target entropy provisioning and exclusive radio ownership; no automatic reconnect/menu wiring.
- Bench validation of radio hardware, protocol/TLS, audio/video, iDrive,
  reverse overlays, cancellation and rollback before any in-car update.

The plan command and host regression ran without a QNX SDK; the real target
build has not yet run because no verified target toolchain/sysroot was
available on the development runner. Do not copy these experimental files
over a presently working AAPlugin installation.

See [SDK-free portable SH4 core](sdk-free-portable-core.md) for the actual
portable DSO build and Linux SH4 emulation results.

## System entropy entrypoint and field ABI audit

The experimental `cicaa_start_wireless_system(args)` starts the same supervised
provider, but the supervisor opens its own trusted system random character
device. It first tries /dev/urandom; only ENOENT permits trying /dev/random,
the device documented for QNX 6.3.2. An existing untrusted or inaccessible
node is not bypassed. A placeholder private pipe retains the tested mapping
shape; its contents are never used as entropy. The existing external private
stream API remains available. No timed jitter fallback is permitted. The
read deadline, two independent 4096-byte pools, owner lock, watchdog, and
exclusive wired/radio worker are unchanged. The system path was tested on
Linux with OS random bytes and the real supervisor / fake provider and GAL;
neither random bytes nor credentials are logged. No target RNG availability
or quality claim is made. Do not start a system service from the HMI.

QNX 6.3.2 documentation:
https://qnx.com/developers/docs/6.3.2/neutrino/utilities/r/random.html

The field libc dump has only three ELF section headers, so readelf's
section-based symbol table was insufficient. The offline import tool now
parses PT_DYNAMIC, the mapped string/symbol tables and the SysV hash directly;
all addresses and hash indices are bounded. Versioned ELF or GNU-hash-only
objects fail closed for separate review. On the private CIC dump
SHA256 37cd08bc4322996713f71204eb4fa031bc55fcebf06aa45a94625700b72519f5,
the parser found 1717 exports, including pipe, poll, fcntl, clock_gettime,
and alarm, but not socketpair/getpeername (separate socket provider needed).
The updated standalone probe builds SDK-free using the field-proven _exit
startup and all eight of its strong imports resolve in the real target libc.
It tests local pipe and socketpair data roundtrips without opening a network
listener or touching flash. Built and host-tested but not run on the car.

```sh
python3 tools/build_cic_probe.py --cc sh4-linux-gnu-gcc --libc /private/libc.so.2 --out /tmp/cic-radio-probe
```

No new installable firmware is produced by these changes; the field-tested
wired alpha remains intact. QNX radio/USB ABI and secure entropy availability
remain deployment blockers.

## Independent radio service build (no CarPlay library dependency)

The experimental radio programs no longer link `libcicplay.so`. The provider
links the existing RTL8821CU driver, generic AP controller, Bluetooth, pinned
lwIP and minimal mbed TLS AES/SHA1/MD implementation directly. The pairing
utility links only USB, Bluetooth firmware loader and enrollment/store code.
The supervisor is independent of both. No HMI, DSP, AirPlay, Bonjour, FAAD2,
Opus or MFi code/library is required by these executables. Shared network
utilities still include the existing CDC NCM code for lwIP hooks; it does not
open the NCM device in the radio service.

`CP_RADIO_AP_ONLY` excludes the CarPlay-specific AP entrypoint, persistent PSK,
legacy DRBG/clock fallback and Bonjour/CarPlay control callbacks from the
standalone provider. Legacy CarPlay builds without this define are unchanged.
The generic Bluetooth service API is still used for authorized peer access.

From the development repository:
```sh
git submodule update --init aa/third_party/mbedtls cpl/third_party/lwip
python3 tools/build_radio_service.py --out /tmp/standalone-radio-host
python3 tools/verify_radio_service_host.py /tmp/standalone-radio-host
sh cpl/tests/run_ap_generic_tests.sh
TEST_CFLAGS="-DCP_RADIO_AP_ONLY" sh cpl/tests/run_ap_generic_tests.sh
sh cpl/tests/run_projection_tests.sh
```

The host build links all three executables and checks for required radio
symbols and absent legacy AP/RNG symbols. Its USB backend intentionally refuses
hardware access outside QNX. The verification checks usage rejection, short
entropy rejection BEFORE USB, and refusal of hardware access on Linux.
The separate regression uses the pinned lwIP stack and verifies 40001 and
33003 bytes of bidirectional data through TCP/local IPC and the AA transport.

The target build script now uses the same standalone source sets with the
legacy QNX toolchain, not the Linux USB fallback. It still needs the actual
QNX USB and socket headers and target libraries. This is a reduced build
dependency surface, not a fully SDK-free target port. The target linkage and
radio hardware remain unverified; no 0.2.0 installer is generated yet.

## SDK-free low-level RTL8821CU target build

The real WLAN hardware controller (`rtl8821c.c`, register tables) and
Bluetooth patchram loader (`bt_rtl_fw.c`) can now be linked as a separate
native SH4/QNX-loader-compatible experimental DSO without Momentics:

```sh
python3 tools/build_radio_sh4.py --cc sh4-linux-gnu-gcc \
  --libc /private/libc.so.2 --out /tmp/rtl-sh4
```

The build uses narrow, independently declared libc interfaces only; no
Linux system headers, Linux CRT or runtime link stubs are distributed.
FILE is opaque. It requires the actual target libc for the offline loader
audit. Result: 75168-byte `libcic_radio_hw.experimental.so`, SHA256
e759728090bb26109caf2eccc66031c9ff906f79faaadd1dc6ae688e830cd5a8.
The target libc audit passed all 12 strong imports (including nanosleep,
file reads and allocation). The ELF uses SysV hash and SH4 relocations.
The existing driver owns neither device discovery nor USB I/O itself:
it still requires the live USB transport callback table. The DSO is
not the full radio provider and is not included in an installer.

The host regression builds the same driver sources and parses the actual
bundled WLAN firmware and Bluetooth patch/config; it rejects truncated
firmware, checks TX descriptor checksum and exercises fake register
read/write callbacks, including the mandatory RTL register quirk.

```sh
cc -std=c99 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror \
  -I cpl/src/wireless -I cpl/src/bt -I cpl/src/common \
  tools/radio-sh4-abi/test_driver.c cpl/src/wireless/rtl8821c.c \
  cpl/src/wireless/rtl8821c_tables.c cpl/src/bt/bt_rtl_fw.c \
  tools/portable-core/protocol_log.c -o /tmp/cic-radio-hw-test
/tmp/cic-radio-hw-test
```

In parallel, an SDK-free passive enumeration executable uses the already
field-tested libcicaa binary as a narrowly scoped USB ABI reference.
The publicly documented QNX 6.3.2 connection API was compared to the
reference's call and callback instructions: 48-byte connection parameters
(zeroed reserved extension), 16-byte callbacks, 36-byte device instance,
USB version 0x110, client version 0x101, count 3, wildcard 0xffffffff.
The exact field baseline SHA256 is required to build this variant.
It dynamically resolves libusbdi, establishes a passive callback connection,
deduplicates interfaces, then disconnects before classifying the captured
inventory with the actual automatic transport policy. It never attaches to a
USB device, opens an endpoint or transmits a USB control request.

```sh
cc -std=c99 -Wall -Wextra -Werror -DCIC_USB_HOST_TEST \
  tools/cic-probe/usb_passive.c -o /tmp/cic-passive-test
/tmp/cic-passive-test
python3 tools/build_cic_probe.py --cc sh4-linux-gnu-gcc \
  --libc /private/libc.so.2 --baseline /private/libcicaa.so \
  --usb-passive --out /tmp/usb-passive
```

The host classification test passed. The native executable's six direct
libc imports resolve in the field dump, but the availability and behavior
of the dynamically loaded USB callback library remain untested on the CIC.
The USB struct sizes have build-time SH4 checks; disconnect callback
quiescence, timeout and ABI behavior are assumed from the existing usage
and must be validated on the real device. No actual RF operation,
provider linking or new production installation is claimed.

QNX API reference: https://www.qnx.com/developers/docs/6.3.2/ddk_en/usb/usbd_connect.html

### SDK-free USB transport DSO (experimental)

The hardware driver and actual QNX USB callback backend now link together:

```sh
python3 tools/build_radio_sh4.py --cc sh4-linux-gnu-gcc \
  --libc /private/libc.so.2 --baseline /private/libcicaa.so \
  --usb-transport --out /tmp/rtl-sh4-transport
```

The 88,456-byte `libcic_radio_transport.experimental.so` has SHA256
`c16d5d3266e2301cca495f7717a6ad500dd0e2fec216a0e2862ada47b94e9106`.
All 23 direct libc imports match the actual dump. 18 of 19 USB imports
are present in the field-proven AA binary; the remaining
`usbd_setup_interrupt` is documented in the 6.3.2 DDK, but not verified
against the installed USB library. Supply `--usb-lib /private/libusbdi.so.2`
for a complete offline loader audit. Link-only stand-ins are not included
in the output. The report explicitly distinguishes libc-only and complete
import checks from device runtime verification.

The reconstructed ABI is limited to the required functions, aligned
USB endpoint fields and connection structure; the SDK-free profile uses
default condition-variable attributes and realtime waits (as the field AA
backend did). The original binary's bulk OUT setup uses flag 2, bulk IN
uses 5 (IN + short transfers), infinite I/O timeout is 0xffffffff, status
mask 0xff000000 and completion 0x01000000. No storage-mode eject is
performed in the SDK-free profile. The adapter must already enumerate as
a supported WLAN device.

The host fake executes the same QNX USB backend and covers control
transfers, short transfer rejection, bulk OUT ZLP, oversized IN, pending
IN with changed capacity, duplicate and stale-generation events, matching
Wi-Fi and Bluetooth interfaces on one adapter, disconnect, cancellation
and mixed-device rejection. Run:

```sh
cc -std=c99 -Wall -Wextra -Werror -pthread -Icpl/src -Icpl/src/common \
  -idirafter tools/radio-sh4-abi cpl/tests/test_usb_rtl_transport.c \
  tools/portable-core/protocol_log.c -o /tmp/cic-transport-test
/tmp/cic-transport-test
```

If an asynchronous abort does not finish, the device instance remains
quarantined. The caller must stop transfer threads before closing, and must
not unload the transport DSO while callbacks may still be outstanding.
These teardown conditions need target verification and supervisor integration.
The DSO is not a full wireless Android Auto provider and must not replace
any production head-unit library. No installer is released by this step.

Public references:
- https://get.qnx.com/developers/docs/6.3.2/ddk_en/usb/usbd_attach.html
- https://get.qnx.com/developers/docs/6.3.2/ddk_en/usb/usbd_setup_bulk.html
- https://get.qnx.com/developers/docs/6.3.2/ddk_en/usb/usbd_setup_interrupt.html

## SDK-free radio engine

The next native layer combines the actual RTL8821CU USB transport, AP MLME,
WPA2 crypto, Bluetooth HCI/L2CAP/SDP/RFCOMM and pairing state machine,
peer-bound DHCP, and pinned lwIP TCP/IP sources in one SH4 DSO. It uses
a standalone lwIP initialization/checksum implementation, without the
legacy NCM driver, its hardware timing accesses, or CarPlay codecs.
The independent host/SDK provider now uses the same smaller network core.

```sh
python3 tools/build_radio_sh4.py --cc sh4-linux-gnu-gcc \
  --libc /private/libc.so.2 --baseline /private/libcicaa.so \
  --radio-engine --out /tmp/rtl-sh4-engine
python3 tools/test_sh4_div32.py
```

Actual result: `libcic_radio_engine.experimental.so`, 313136 bytes,
SHA256 `b90fe3b2dff9250503dec2dbf58109a7c9fba2ad6fb5f0945fdab01fdc336aab`.
61 C sources and one local SH4 integer division assembly helper;
80 direct imports (61 libc, all found in private field dump, 19 USB),
84 exported functions. SysV hash, SH4 relative and jump-slot relocations.
The division helper is checked through a narrowly scoped opcode interpreter
(2084 signed/unsigned vectors, register preservation); this is not QNX or
whole CPU runtime verification. The existing `__udivdi3` is resolved from
the target libc; actual calling compatibility still needs target checking.
The older/newer GCC division helper naming conflict is not solved with a fake
export or runtime linker stub.

ABI declarations are deliberately narrow and independently written.
The QNX mutex/condition initialization, once layout, thread attributes
(storage provided as oversized, explicitly aligned buffers), signal mask,
errno and time values used in this build still require live validation.
References for data layout/value review:
- https://github.com/vocho/openqnx/blob/master/trunk/lib/c/public/pthread.h
- https://github.com/vocho/openqnx/blob/master/trunk/lib/c/public/signal.h
- https://github.com/vocho/openqnx/blob/master/trunk/lib/c/public/errno.h

Host validation: independent provider, pairing executable and supervisor
linked; four startup/entropy/host USB refusal tests passed; the synthetic
Ethernet integration uses the actual new network core and verified 40001 /
33003 bytes through pinned lwIP and the independent AA IPC transport.
Generic Bluetooth and AP/peer-bound DHCP regressions passed.

Remaining: the native process launch, guarded bond-file storage, QNX
AF_UNIX socket ABI, provider IPC and actual AA backend still need target
linkage. The SDK-free engine is not an executable service or HMI plug-in.
The real USB library export audit (interrupt endpoint) and on-car execution
are not completed; no radio activation, new 0.2 installer or overwrite of the
tested 0.1.1 alpha is authorized by this build.

## SDK-free standalone radio processes

The engine is now linked into the actual provider process with its session
lifecycle, authenticated-bond store, real lwIP projection listener, control
IPC and byte bridge. The independent supervisor owns process launch,
descriptor hygiene, entropy delivery and the watchdog. A third independent
program handles local terminal numeric-comparison Bluetooth enrollment.
None includes the production CarPlay owner or replaces the HMI DSO.

```sh
python3 tools/build_radio_process_sh4.py --cc sh4-linux-gnu-gcc \
  --libc /private/libc.so.2 --baseline /private/libcicaa.so \
  --out /tmp/rtl-sh4-processes
# Optional: --socket-lib /private/libsocket.so.2 --usb-lib /private/libusbdi.so.2
```

With the known C1A field libc and AA baseline, the SDK-free build produced:

| Experimental executable | C sources | Bytes | libc imports | socket imports | USB imports |
| --- | ---: | ---: | ---: | ---: | ---: |
| cic_radio_provider.experimental | 67 | 325912 | 80 | 4 | 19 |
| cic_radio_supervisor.experimental | 1 | 12652 | 32 | 4 | 0 |
| cic_radio_pair.experimental | 8 | 30880 | 46 | 0 | 19 |

All three have native ELF32 little-endian SH4 executable headers, QNX
`/usr/lib/ldqnx.so.2` interpreter, SysV hash, 4 KiB load alignment, and
only audited relocation types (jump-slot, and provider global-data).
All direct libc imports match the real field libc. The build checks
the actual compiled implementation symbols, rather than a dummy provider.
Link-time-only trap stubs are never emitted in the output directory.
The binaries are explicitly marked experimental, not installation payloads.

SHA256 results:
- provider: `8df55451c2ed2b2321529882003acd41a4ba163e51323ea49e486e64bc756189`
- supervisor: `9283ad0126f86b9e657df0a2afa619f158cb4e14f5b7cc7215f68e2ec227383c`
- pair: `ad059a6dc5af7a0a1070159e2e2e02dfb64ec6eb016bf0cedd75093deb0e81fe`

The startup passes argc/argv/envp/auxv to the real _init_libc and restores
the argument registers for main. Its stack layout and FPSCR startup value
were compared against the field CICAALIVE.BIN entry instructions. It
uses _exit (as the successful 1.1 smoke test did); cleanup is explicit
in each program. The new startup has not itself executed on CIC.

File checks use stat64/lstat64/fstat64 and 64-bit record locks with static
layout assertions, preserving complete inode comparisons and the existing
owner/mode checks. Where unsupported by the old API, O_NOFOLLOW is not
invented, and the pre-existing owner-only trusted directory and descriptor
identity verification remain mandatory. Native OS socket declarations are
isolated from the lwIP translation unit. Old Neutrino may lack both
MSG_NOSIGNAL and SO_NOSIGPIPE. The standalone build therefore explicitly
ignores SIGPIPE within its private provider/supervisor processes, never
changes the HMI process signal disposition, and resets the supervisor's
ignored SIGPIPE before launching a child. The pairing prompt rejects
on a failure to display the comparison digits. Detailed engine logging
is still the portable profile's no-op sink; process-level errors remain.

Sources for the narrow ABI review (the independent headers are not the SDK):
- https://github.com/vocho/openqnx/blob/master/trunk/lib/c/public/sys/stat.h
- https://github.com/vocho/openqnx/blob/master/trunk/lib/c/public/fcntl.h
- https://github.com/vocho/openqnx/blob/master/trunk/lib/c/public/sys/poll.h
- https://github.com/vocho/openqnx/blob/master/trunk/lib/c/public/signal.h
- https://github.com/vocho/openqnx/blob/master/trunk/lib/c/public/sys/wait.h
- https://github.com/vocho/openqnx/blob/master/trunk/lib/c/public/confname.h
- https://github.com/vocho/openqnx/blob/master/trunk/lib/c/public/sys/target_nto.h
- https://github.com/vocho/openqnx/blob/master/trunk/lib/c/public/termios.h
- https://qnx.com/developers/docs/6.3.2/neutrino/lib_ref/u/unix_proto.html
- https://developers.qnx.com/developers/docs/6.3.2/neutrino/lib_ref/s/socketpair.html
- https://github.com/rust-lang/libc/blob/main/src/unix/nto/mod.rs
  (later QNX socket constants, not proof of the installed C1A stack).

The actual socket library is not in the existing ABI dump. While the
native UNIX address layout is documented by QNX 6.3.2, the numeric
socket constants were cross-checked against later Neutrino declarations
and are not yet verified on the CIC itself. The installed libusbdi
export for interrupt setup is also unverified. Hence all three binaries
still have `target_full_audit_passed: false`, and none has device runtime
verification. Host tests exercise independent processes, entropy
rejection, protected pairing storage, duplicate-owner rejection, watchdog
and cleanup, the legacy SIGPIPE path, real lwIP data transfer, and wired
transport selection. They do not prove radio operation on the car.

Remaining release blockers: build the real native AA worker/backend with
its HMI launcher (without global SIGPIPE changes), verify socket/USB
provider ABI, native secure entropy availability and actual supported
adapter/phone association. Keep the existing working wired alpha intact;
no 0.2 installation package is produced by this step.

## SDK-free native AA backend and persistent entropy

The actual AA GAL/session implementation, pinned mbed TLS 3.6.7 (with
the existing X.509 UTC-offset patch), wired USB path, media-audio/video
shared-memory rings, wireless bootstrap/runtime and HMI supervisor
launcher now cross-link as one native DSO. This is not a mock AA client.

```sh
python3 tools/build_aa_backend_sh4.py --cc sh4-linux-gnu-gcc \
  --libc /private/libc.so.2 --baseline /private/libcicaa.so \
  --out /tmp/aa-backend
python3 tools/build_radio_process_sh4.py --cc sh4-linux-gnu-gcc \
  --libc /private/libc.so.2 --baseline /private/libcicaa.so \
  --out /tmp/rtl-sh4-processes
python3 tools/test_sh4_aa_helpers.py
python3 tools/test_radio_seed.py
```

Actual final build results (the C1A private libc and reference from the
earlier field dump; no proprietary dump is included in Git):

| Component | Bytes | libc imports | USB imports | socket imports |
| --- | ---: | ---: | ---: | ---: |
| libcicaa.experimental.so | 237656 | 60 | 18 | 5 |
| cic_radio_provider.experimental | 325912 | 80 | 19 | 4 |
| cic_radio_supervisor.experimental | 30256 | 42 | 0 | 4 |
| cic_radio_pair.experimental | 30880 | 46 | 19 | 0 |

Backend SHA256: `f2f5222652dbc49195e7c04d3cd063b1bb9dcb46604fd390209a6fb6036610b0`.
Seed-capable supervisor SHA256:
`252ce757bfdd586d35268b740fc6f8b9da3d1f37eafc70cef290ce96be3d6742`.
Provider and pairing executable hashes are unchanged from the previous
section. All direct libc imports match the field libc. The DSO's loader
alignment, ELF flags and relocation types match the reference, with no
new dynamic tags or Linux symbol versions. The nine wired and six radio
HMI entry points are present, including actual linked aa_session,
mbedtls_ssl_handshake and radio_seed_generate implementation symbols.
The other library exports are deliberately hidden. The link-time-only
trap providers are temporary files and never emitted as runtime libraries.

The narrow ABI adds QNX mmap protection constants, the native spawn
inheritance layout with static assertions, and the condition initializer
`{0xfffffffb,0xffffffff}` confirmed from the actual wired reference
data. The USB host-controller diagnostic is omitted rather than inventing
an HCD information struct. The legacy SIGPIPE path uses a thread-local
block/check/send/drain/restore sequence, not a process-wide handler
change. UNIX peer address and socket type lengths are checked before
use. SH4 CLZ, CTZ and aligned 12-byte-copy compiler helpers passed 2168
narrow opcode tests including register preservation. This is not a whole
CPU emulator or QNX runtime test.

Public ABI references:
- https://www.qnx.org/developers/docs/6.3.2/neutrino/lib_ref/s/spawn.html
- https://myqnx.com/developers/docs/6.3.2/neutrino/lib_ref/m/mmap.html
- https://github.com/vocho/openqnx/blob/master/trunk/lib/c/public/spawn.h
- https://github.com/vocho/openqnx/blob/master/trunk/lib/c/public/sys/mman.h
- https://github.com/vocho/openqnx/blob/master/trunk/lib/c/public/sys/target_nto.h

### Secure entropy on old CIC images

The field log says that both random devices were absent. The SDK-free
backend does not emulate ClockCycles or silently substitute timing jitter.
When system random devices are absent, it and the seeded supervisor use
an existing exact 32-byte owner-only regular file at
`/mnt/hbdebug/aap/radio/entropy.bin` (the supervisor derives the sibling
path of its lock file). A missing or malformed seed fails closed.
The existing wired production alpha is not replaced.

The eventual installer must provision an independent random seed per
unit by generating it on a trusted host, e.g.:

```sh
python3 tools/provision_radio_seed.py entropy.bin
```

The host tool exclusively creates a 0600 file; it must never be embedded
in a release zip, published, reused on another unit, or restored from a
backup. Transfer only to the 0700 owned radio directory, set mode 0600
on the target, and remove temporary transfer copies. This step is **not**
performed by the current experimental build. No actual user seed was
generated.

The shared module locks the complete existing seed file, checks owner,
mode, inode, device, link count and size, derives the next secret state
using domain-separated HMAC-SHA256 and writes/fsyncs/verifies it before
returning HKDF-Expand output from the old secret. It never outputs a
pool on failed persistence. WPA2 and TLS get separately drawn pools.
This is a provisioned deterministic generator: security assumes an
unpredictable host seed, trusted local filesystem, durable fsync and no
disk rollback; it is not fresh hardware entropy and cannot recover from
seed compromise without trusted reprovisioning. CIC durability semantics
need real device validation.

Host regression: four independent HMAC/HKDF reference vectors, private
state/lock validation, fsync failure withholding, actual supervisor
system-random-missing fallback, SIGPIPE default disposition and pending
signal preservation, wired/wireless auto selection, malformed IPC and
cleanup passed. Real phone/radio, target entropy persistence and QNX
process startup remain unverified.

**Release restrictions:** SDK-free build omits the microphone/voice
io-audio path because the field libcicaa does not import libasound and
the asound ABI was not dumped. Media-audio ring code is present;
microphone and speech playback are explicitly unavailable in this
candidate. Do not silently substitute it for the working wired version.
The actual libsocket.so.2 and libusbdi.so.2 must still be audited and the
combined HMI/backend/radio validated. No 0.2.0 installation zip is
generated. The next installer must retain the previous wired version,
stage the new files, perform loader/preflight checks and support rollback.

## 0.2.1 alpha: iDrive first enrollment

The HMI now has an explicit pairing action and model for a six-digit
numeric-comparison code, including leading zeroes, Hungarian labels,
confirmation, cancellation and result. The action is unavailable unless
the new native backend is enabled and the audited HMI callback path is
available. Active AA/video/closing sessions block enrollment, and an
active pairing blocks manual and automatic connection attempts.
The old terminal enrollment remains supported.

The new HMI-side backend API spawns a dedicated pairing process with a
private inherited UNIX stream (fd 3), not a public socket. The child
sends only an eight-byte challenge frame; approval must echo the exact
six digits in a separate frame. No key or BT address is passed to the
HMI. Malformed input, EOF, mismatched code, duplicate approval and
unconfirmed exit fail closed; on closure the child checks the stream
during USB/pairing work. The UI publishes the ready marker only after
a confirmed successful child exit. No HMI process-wide SIGPIPE change.
Cancellation waits for the child to exit before allowing new AA work.
One authenticated bond is supported; replacement/removal UI is not
implemented. Interrupted publication can leave a protected bond requiring
manual recovery; never overwrite it automatically.

The fresh/upgrade package is separate from the 0.2.0 installer:
`libcicaa.pairui.so`, `cic_radio_pair_ui`, `backend21.on` coexist with
0.2.0's native files. The existing radio directory identity, seed,
authenticated bond and legacy activation marker survive upgrades and
rollback. An existing valid seed must not be re-provisioned. The loader
checks all four new APIs, native socket ABI and USB interrupt symbol
before enabling this backend. The old production wired library, DSP
and other files are unchanged.

Host tests: private child protocol with fragmented approval and leading
zeros, wrong code, unsolicited input, parent EOF; real parent process
launcher with split challenge, wrong code, duplicate start/approval,
cancellation, bad frame, premature successful exit and already-paired
refusal. Existing BT state-machine, private bond-store, AA worker and HMI
launcher tests passed. Nine actual installer filesystem simulations passed
including recovery to 0.2.0 with seed, bond and legacy markers retained.
These are not proof of actual radio hardware operation, HMI layout,
QNX socket or USB compatibility, or automatic return from vehicle overlays.
Microphone/speech remain disabled in the experimental native backend.

Build artifacts are SDK-free SH4; target libc imports audit passed.
The 0.2.1 ZIP is a guarded experimental test, not a production release.

## 0.2.1 field result and 0.2.2 compatibility HMI

Field report (2026-12-23): the exact 0.1.0 HMI baseline was recognized,
and BACKEND_DLOPEN, SOCKET_ABI, RADIO_USB_IMPORT, LOADER_RESULT and
RADIO_PROCESS_LOADER all passed on QNX 6.3.2 SHLE. This demonstrates
native loading and the local socket round trip, not actual wireless USB
traffic, phone association or GAL projection. The installation completed,
but the BMW CIC MMI menu disappeared after reboot. Cause unconfirmed:
the new XML moved model and component ordering, and the HMI binary
also changed. EFS_RO reported 98% used but staging/commit completed.

0.2.2 reuses the exact byte-for-byte field-working 0.1.0 XML and only
its original registered actions and model IDs. The existing Logging
button is temporarily repurposed for pairing until the native radio
is paired; the existing screen label shows the comparison number.
The automatic transport selection remains internal; no new HMI
component is added. Native autoconnect is held until explicit Auto
button activation (first manual connection recommended). This is
a compatibility hypothesis, not a confirmed HMI fix.

The 0.2.1 native binaries and private seed are reused without
modification. Direct repair of the failed 0.2.1 demands an exact verified
0.1.0 backup in CICMMI21/BACKUP; recovery then returns to 0.1.0, not
the broken HMI. Otherwise first use the previous rollback. A narrow
HMI_CREATE_ENTER / HMI_APP_ALLOCATED / HMI_HANDLERS_READY /
HMI_INIT_DONE / HMI_PAGE_FOCUS trace can be exported through LOGS,
even with regular logging off. Missing trace does not prove no loader
entry (the trace target may be unwritable). Eleven installer host
filesystem simulations pass, including the direct repair and refused
repair when the previous known-good backup is absent.

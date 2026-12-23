# Experimental wireless Android Auto (RTL8821CU)

Target: BMW E60/E61 CIC HIGH, C1A-compatible HmiMain, working wired AAPlugin; no external MMI. This branch is non-production. The normal AA and CarPlay build/installation paths are unchanged.

## Hardware baseline

The development adapter was observed on Linux as `0bda:c820` (device revision 2.00, USB 2.0 high speed). The USB configuration declares 500 mA, two Bluetooth interfaces and Wi-Fi interface 2. Linux loaded `rtw88_8821cu` plus `btusb`. This confirms enumeration, not RF operation on CIC. In the existing `cpl/src/cic/usb_rtl8821cu_qnx.c`, `is_rtl8821cu()` already accepts this VID/PID. No ID patch is needed. The TP-Link Archer T2UB Nano is the upstream tested reference; the generic ID alone is not a retail model identifier.

## Architecture and milestones

- Keep `aa/src/libcicaa/aa_core.c` and the wired `aa_usb_open` path intact. `aa_transport_t` is already a byte-stream abstraction. `aa_tcp.c` supplies its callbacks for an existing connected POSIX stream socket. It does not open a port, connect, pair or advertise anything. It is not in the CIC build yet.
- CarPlay has a userspace RTL8821CU driver, AP MLME/WPA2, lwIP, DHCP and a classic Bluetooth stack (`cpl/src/wireless`, `cpl/src/bt`, `cpl/src/net`). The high-level controller and Bluetooth discovery implement CarPlay-specific behavior, not Android Auto. Do not copy GPL-licensed CarPlay source into the PolyForm Noncommercial AA library. Investigate an independent GPL radio service with a documented, general-purpose process boundary; review licensing before distributing combined components. Keep original notices.
- Validate the phone-visible 5 GHz AP and DHCP first on the actual CIC using the existing CarPlay implementation. Record initialization, endpoint selection, AP association and DHCP logs. Establish a lawful test identity for CarPlay if testing projection. Never publish keys, credentials, VINs, MAC addresses or complete flash dumps.
- Next implement and verify AA-specific Bluetooth SDP/RFCOMM bootstrap, Wi-Fi credential provisioning, projection endpoint negotiation and connection establishment against a real Android phone. Use a secured AP and only paired/authorized peers. The existing iAP2/AirPlay pairing is not interchangeable with AA. Confirm the socket direction and framing before enabling `aa_session`.
- Evaluate QNX 6.3.x POSIX sockets (`poll`, nonblocking `fcntl`, `CLOCK_MONOTONIC`, per-socket/per-call SIGPIPE handling). Verify the radio-service process boundary can carry the byte stream; the existing lwIP sockets are not automatically OS file descriptors. If the required socket primitives are absent, implement an alternative without altering global HMI signal state. Do not enable a TCP listener or install this code until tested.
- Enforce exclusive radio/DSP ownership, explicit start/stop, timeout/reconnect, and BMW PDC/reverse priority. Keep USB AA the default. Test on a bench/parked vehicle and retain known-good installer and recovery.

## Host test (Linux)

From repository root:

```sh
cc -std=c99 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -pedantic -pthread \
   -Iaa/src/libcicaa aa/src/libcicaa/aa_tcp.c aa/tests/test_aa_tcp.c -o /tmp/test_aa_tcp
/tmp/test_aa_tcp
```

The local socket-pair test covers empty receive timeout, split reads, complete transmission under partial writes, bounded backpressure, EOF, no SIGPIPE on a closed peer, and rejection of datagram sockets. It is **not** a wireless AA, QNX or automotive integration test. The sender returns a fatal error on a partially sent frame that times out; callers must end that session rather than retry its bytes. The socket belongs to the caller and must be closed after use. This milestone deliberately has no firmware or installer changes.

## Legacy Bluetooth handoff proof of concept

`aa_wl_bootstrap.c` implements the legacy AA wireless RFCOMM message exchange,
independently of the radio implementation. It sends a start request naming the
AP's private IPv4 address and projection port, answers a phone's Wi-Fi info
request with WPA2 credentials, and waits for explicit successful start and
connect statuses. Its result is only evidence that the protocol messages were
accepted, not that a phone actually joined Wi-Fi or established a GAL session.

Integration contract:

- A separate BT provider must advertise the AA SDP service UUID
  `4de17a00-52cb-11e6-bdf4-0800200c9a66` and deliver an authenticated RFCOMM
  byte stream from an explicitly authorized peer.
- Start the secured AP, DHCP and projection listener before calling
  `aa_wl_begin`. The caller supplies real SSID, BSSID, WPA2 PSK and endpoint.
  Do not log or persist the credentials unnecessarily.
- Feed arbitrary stream chunks to `aa_wl_feed`, using monotonic millisecond
  timestamps. Call `aa_wl_tick` even when no data arrives. Stop the exchange
  on any error or short write; clear the context before reuse. No credentials
  are retained by the context after success/failure.
- Only a subsequently verified, authorized projection connection can be
  handed to the AA session transport. The Bluetooth handoff and TCP adapter
  are not wired into the production AAPlugin or installer.
- Modern phone compatibility is not established: newer AA version
  negotiation, keepalives and other message types are intentionally not
  implemented. An unexpected message fails closed rather than pretending
  that wireless projection succeeded.

Protocol references (independent implementation of message layout):
https://github.com/aa-proxy/aa-proxy-rs and
https://github.com/open-android-auto/open-android-auto.

Host test:

```sh
cc -std=c99 -Wall -Wextra -Werror -pedantic -Iaa/src/libcicaa \
  aa/src/libcicaa/aa_wl_bootstrap.c aa/tests/test_aa_wl_bootstrap.c \
  -o /tmp/test_aa_wl_bootstrap
/tmp/test_aa_wl_bootstrap
```

This tests exact legacy wire fixtures, fragmented and coalesced frames,
authorization/configuration, malformed data, rejected phone statuses,
timeouts and callback failures. It does not test Bluetooth, Wi-Fi, or
a real phone. The module can also be compiled to an SH4 object without
QNX SDK headers; an SH4 Linux object is not a QNX loadable binary.

## Generic Bluetooth provider primitives

The existing GPL CarPlay-side Bluetooth stack now has an **opt-in** generic
RFCOMM service API; no CarPlay caller selects it. It remains in the CarPlay
source tree and does not link to the AA library. It is not a running radio
daemon or IPC service yet.

- `bt_sdp_server_handle_service` exposes one configured custom UUID and
  RFCOMM channel, with SDP discovery, protocol descriptors and continuation.
  `bt_sdp_service_eir` constructs the matching little-endian inquiry UUID.
  The old iAP2/Device ID service API remains the default.
- `bt_rfcomm_create_responder` accepts only the configured channel and its
  responder DLCI; unexpected channel requests cannot establish a stream.
- `bt_stack_start_service` uses that service instead of CarPlay EIR/SDP.
  It accepts connections from one caller-approved, **previously bonded**
  address, requests controller authentication and encryption, and refuses
  RFCOMM before both confirmations. It rejects new pairing, other peers,
  and revokes an active stream on authentication/encryption loss. It never
  initiates iAP2 paging. The approved peer's existing key must come from a
  trusted, access-controlled state directory. Bond possession does not
  guarantee MITM-resistant initial pairing (e.g. Just Works).
- The experimental service is one-shot: once its RFCOMM stream has been
  handed out, stop the worker and Bluetooth stack before starting a new
  service. This avoids mixing reconnects with retained stream references.
  Callbacks are invoked by the stack and must not block or join its threads.
- For a future AA-specific radio process, the generic service takes UUID
  bytes `4d e1 7a 00 52 cb 11 e6 bd f4 08 00 20 0c 9a 66` in SDP order and
  an unused RFCOMM channel selected by the provider. The same channel must
  be used for SDP and the responder. The actual AA integration still needs
  an explicit pairing/approval workflow, a way to expose that authenticated
  stream to the AA bootstrap across a process boundary, a standalone
  AP/DHCP/listener (not CarPlay's Bonjour/iAP2 controller), and a lwIP
  byte-stream bridge. Do not copy GPL radio code into the AA library or
  assume an lwIP socket is a QNX POSIX descriptor.

Host tests (from repository root):

```sh
sh cpl/tests/run_bt_generic_tests.sh
TEST_CFLAGS="-fsanitize=undefined -fno-sanitize-recover=all" sh cpl/tests/run_bt_generic_tests.sh
```

Tests use synthetic SDP/RFCOMM frames and a fake HCI USB transport, including
legacy CarPlay discovery, channel mismatch, encryption/auth events, rejection
of unknown peers and new pairing, and encryption loss. They do not prove
Android interoperability, RF behavior, or QNX binary compatibility.

## AP-only radio provider mode

The existing RTL8821CU driver and SoftAP/MLME controller now have an explicit
`cp_wireless_start_ap` entry point on the GPL radio side. It starts Wi-Fi,
the existing lwIP Ethernet interface, and DHCP without starting CarPlay
Bonjour/mDNS, AirPlay control, Bluetooth, or the legacy saved-password
mechanism. The historical `cp_wireless_start` remains the CarPlay default.
No production plugin or daemon calls the new entry point yet.

Provider-side contract:

1. Acquire exclusive ownership of the composite USB dongle. Specify a firmware
   directory, ASCII SSID, private /24 prefix and a supported 20 MHz 5 GHz
   channel (36/40/44/48; default 36). The caller must enforce local radio
   regulatory requirements and hardware compatibility.
2. Supply a cryptographically secure, failure-reporting RNG. The generic AP
   makes a new 24-character WPA2 passphrase per start (120 bits when the
   supplied RNG is sound), does not persist it, and independently obtains
   GTK and per-association ANonce bytes through that callback. There is no
   timer/LCG fallback in this mode. Failure to obtain randomness or install
   GTK/PTK prevents startup or authorization. The QNX entropy provider still
   needs to be validated; the test RNG is deterministic and **not** suitable
   for deployment.
3. AP address is prefix + .1; client address is .2. DHCP advertises neither
   default gateway nor DNS; the generic Ethernet interface does not replace
   the process's lwIP default netif. DHCP responds only to the current
   WPA2-authorized Wi-Fi MAC, and lease state is reset on re-association or
   disconnection. This is not a firewall or proof that the Bluetooth and
   Wi-Fi peers are the same device. Use a separate provider process and
   unique session credentials, and explicitly verify peer/session binding.
4. `cp_wireless_ap_netif` provides the borrowed **lwIP** netif for later
   listener binding. This is not a QNX POSIX network interface or socket.
   Before disclosing the AP credentials over the approved Bluetooth stream,
   start a projection listener bound to that netif and address. The listener
   and cross-process byte-stream bridge are still missing.
5. Check `cp_wireless_ap_alive` for RX worker loss, including USB unplug.
   Stop the listener/stream workers before stopping the AP, then release USB.
   The station callbacks execute under the radio lock; enqueue notifications
   rather than calling the controller or joining workers synchronously.

Host tests:

```sh
sh cpl/tests/run_ap_generic_tests.sh
TEST_CFLAGS="-fsanitize=undefined -fno-sanitize-recover=all" sh cpl/tests/run_ap_generic_tests.sh
```

The packet tests exercise actual DHCP reply generation and AP profile
validation, including unapproved peer, relay, malformed options, lease reset,
and legacy DHCP. The lifecycle test executes the real controller/MLME with
fake radio, lwIP and crypto interfaces; it exercises successful AP-only start
without Apple services, five initialization failure paths, cleanup, USB unplug,
nonce generation failure and PTK installation failure. The fake mbedTLS
headers are only selected in that test command. Actual lwIP, RF, WPA2
cryptography, Android interoperability and QNX target build are not validated
by these tests.

## Projection TCP and local IPC bridge (host integration)

The experimental provider's new `cpl/src/radio_service/` code is intentionally
outside the CarPlay library build's source-directory glob. It does not add
OS socket imports to the production CarPlay library, and does not link radio
code into AAPlugin or libcicaa. A future stand-alone radio executable must
explicitly compile/link the new provider objects and its target IPC backend.

- `cp_projection_listener_open` verifies the borrowed lwIP interface is up,
  has a private /24 .1 address, and that the configured phone address is .2
  in that same subnet. It binds **both** the interface via lwIP
  `SO_BINDTODEVICE` and the exact IPv4 address. It uses no wildcard or
  OS network descriptor. The pinned lwIP implementation inherits this
  interface selection into accepted TCP PCBs. Nonblocking admission checks
  both peer and local endpoint plus a mandatory external authorization
  callback. A rejected connection is closed, and the first accepted
  connection consumes the listener.
- `cp_byte_bridge` forwards two independent ordered streams, with at most
  16 KiB queued in each direction and no new reads when that direction is
  backpressured. Short writes preserve their remaining bytes. The single
  worker must call nonblocking `step` periodically with monotonic time and
  an external authorization guard. It distinguishes idle, stall,
  revocation and I/O failure; all terminal outcomes discard pending bytes
  and require both endpoints to close. There is no half-close/retry
  across sessions. A live guard is necessary even after admission.
- `cp_local_byte_io_attach` only accepts a preconnected AF_UNIX stream
  from trusted IPC setup; the POSIX endpoint is never treated as an lwIP
  descriptor. It refuses configurations with no safe per-socket/per-call
  SIGPIPE suppression. The AA process uses its existing `aa_tcp_attach`
  on the other endpoint. No protocol-specific GPL code is linked into AA;
  the IPC stream is generic byte transport, not a licensing conclusion.
- Provider lifecycle still needs to orchestrate fresh AP credentials,
  approved BT pairing, bootstrap status, the live Wi-Fi association,
  listener admission and continuous revocation together. Neither the IP
  restriction nor a DHCP lease proves the Bluetooth/Wi-Fi device identity.
  Before using this on a vehicle, the provider must supply that policy,
  establish trusted local IPC (e.g. inherited socketpair), stop the worker
  on AP/BT loss, and destroy listener/connection before removing the
  borrowed netif. There is **no** production daemon or installer yet.

Host integration (Linux, pinned submodule):
```sh
git submodule update --init cpl/third_party/lwip
sh cpl/tests/run_projection_tests.sh
TEST_CFLAGS="-fsanitize=undefined -fno-sanitize-recover=all" sh cpl/tests/run_projection_tests.sh
```

The test launches two separate actual lwIP stacks at pinned revision
`77dcd25a72509eb83f72b033d219b1d40cd8eb95`, connected by synthetic Ethernet
frames via a host datagram socketpair. The AP side has no default route.
The first TCP connection from the expected address is rejected until the
policy callback allows it; a subsequent connection is accepted. A third
process, separately built using AA's real `aa_tcp_attach`, exchanges
40,001 bytes in one direction and 33,003 in the other, checking every byte.
Additional tests cover bounded backpressure, partial writes, deadline wrap,
revocation, invalid endpoint types and closed peer/SIGPIPE.

The sanitizer exposed a pre-existing host-only lwIP alignment issue:
`MEM_ALIGNMENT` is now 8 on LP64, unchanged at 4 on 32-bit/SH4. This is
not an RF, QNX, Bluetooth, WPA2, GAL/TLS or Android phone test. The pure
bridge also compiles to an SDK-free SH4 relocatable object, not a linked
QNX executable. QNX support for AF_UNIX and safe SIGPIPE handling must be
verified; unsupported targets fail closed rather than changing HMI signals.

## Experimental single-session radio orchestration

`cpl/src/radio_service/cp_radio_session.{c,h}` now composes the actual generic
AP, pinned listener, approved-bond Bluetooth stack, local IPC adapter and byte
bridge. The controller starts the AP first, binds the listener, then advertises
the generic SDP service. Radio callbacks only update synchronized state.
One worker owns all lifecycle/IO operations. It receives fresh AP credentials
exactly once after an authenticated RFCOMM notification; the provider exposes
bounded-size bootstrap read/write operations rather than handing out a raw
Bluetooth object. A trusted local controller must erase its credentials
snapshot after use and report protocol success explicitly.

The phase sequence is WAIT_BT -> BOOTSTRAP -> WAIT_TCP -> PROJECTING -> ENDED.
TCP admission requires **all** of: live AP, authenticated approved BT peer,
successful local bootstrap confirmation, approved WPA2 station MAC and expected
private TCP endpoint. In this conservative experimental policy the Wi-Fi MAC
must be independently pre-approved, not guessed from the Bluetooth address;
randomized phone MACs need a trusted enrollment mechanism. Unexpected station
authorization, approved Wi-Fi station loss, or BT closure revokes the entire
session, including after TCP admission. Some Android phones may intentionally
close RFCOMM on handoff: the policy must be validated on actual devices before
relaxing this rule. There is no auto-reconnect; every retry requires new
credentials and a new session. Admission deadline includes radio startup time
and is enforced at each worker step; the existing RFCOMM write can block on
credit/USB waits, so it is not a hard real-time deadline. Stop closes transport
and listener before BT/AP teardown, preserving the borrowed netif lifetime.

`aa/src/libcicaa/aa_wl_worker.{c,h}` independently runs the existing AA bootstrap
over a trusted generic `aa_transport_t` in the AA process. It checks a local
authorization guard and monotonic deadline around receive/send, supports
fragmented messages, and uses receive waits of at most 50 ms. The caller must
bound underlying send waits and supply a monotonic clock that advances.
Protocol success still does not imply a functioning GAL/TLS projection session.

Run the host tests (no QNX SDK):
```sh
sh cpl/tests/run_radio_session_tests.sh
TEST_CFLAGS="-fsanitize=undefined -fno-sanitize-recover=all" sh cpl/tests/run_radio_session_tests.sh
```

The provider test links the actual lifecycle, local socket adapter, AP profile
and byte bridge, but replaces radio and TCP hardware/backend objects with
controlled test doubles. It checks failure cleanup (each startup stage), early
TCP denial, confirmation order, real local socket bytes in both directions,
revocation, AP loss, cancellation and deadline wrap. The independent AA worker
test covers fragmented bootstrap, timeout wrap, revocation, short write and
transport failure. The previous actual lwIP integration is a separate test.

These objects are experimental and not added to the production installer.
The next step is a separate radio executable with trusted local control and
RFCOMM IPC, hardware discovery/ownership, fresh user-approved pairing and
Wi-Fi MAC enrollment, then target link/runtime validation and HMI integration.
No fresh pairing, actual wireless AA on a phone, or QNX binary is claimed.

## Local radio IPC and standalone service entry point

The one-shot provider now has a concrete local transport and standalone
`cic-radio-service` entry point (`cpl/src/radio_service/cp_radio_service_main.c`).
It calls the original QNX RTL8821CU backend (`cp_rtl_qnx_open/close`), not
Linux USB APIs. USB handles outlive the session and are released after
listener, Bluetooth and AP shutdown. The implementation is not linked into
libcicplay or AAPlugin and is not installed or started automatically.

The supervisor must create three **distinct, connected, private AF_UNIX
socketpairs** and pass the designated ends to the provider:

1. Control/RFCOMM relay (the other end belongs to the AA bootstrap client).
2. Raw projection stream (the other end belongs to the AA GAL transport).
3. Entropy input (trusted supervisor only; never a phone or network service).

The neutral contract in `shared/radio_ipc_wire.h` contains constants only.
Every control frame has a version, type and 16-bit big-endian length.
CONFIG is the fixed 121-byte canonical, zero-padded AP configuration; DATA
is a bounded 1..516-byte generic RFCOMM fragment. The client sends CONFIRM
only after successful phone status exchange, and waits for ACK before
entering the projection path. Provider verifies that data flowed in both
directions, confirms the session, sends ACK and closes control IPC. The
raw projection stream stays active. The provider does not parse the Android
Auto protocol, so the trusted client is still an essential authorization
boundary. There is no pathname listener or connection from an untrusted
local process; the supervisor must not leak inherited descriptors.

The provider uses fixed buffers, rejects wrong versions/types/lengths and
incomplete frames, and clears queued credentials after delivery or failure.
The standalone service stops on cancellation, IPC errors, or session
revocation and does not auto-restart. The AA-side implementation is
`aa/src/libcicaa/aa_radio_ipc.{c,h}`, separately linked with AA TCP and
bootstrap sources. It rejects invalid configuration and missing/incorrect
ACK, shares a total monotonic deadline across handshake stages, and does
not return success just because the phone reports a successful bootstrap.
The AA bootstrap parser additionally rejects trailing bytes in the same
input buffer after its terminal status message.

### Target deployment contract (not yet a target binary)

The standalone service arguments are:

```text
cic-radio-service CONTROL_FD PROJECTION_FD ENTROPY_FD BT_MAC WIFI_MAC SDP_UUID_HEX RFCOMM_CHANNEL SSID FW_DIR BOND_DIR TCP_PORT
```

This is a supervised executable interface, **not** a command to run directly
on the vehicle today. The launching process must arrange exclusive USB
ownership (the existing production CarPlay plugin is not modified), supply
an independently enrolled Bluetooth bond and Wi-Fi station MAC, and select
a legally usable AP channel. Current defaults are private 192.168.50.0/24,
channel 36, one session with a 90-second admission deadline. The generic
service UUID and channel are specified by the launcher.

The existing CIC entropy implementation documents missing /dev/urandom on
QNX 6.3.2 and a timer-jitter fallback. This experimental service deliberately
does not use that fallback. It requires exactly 4096 fresh CSPRNG bytes from
the trusted supervisor before USB acquisition; the source must be genuinely
cryptographically secure. Bytes are consumed once from a mutex-protected
pool and erased, with no reuse and failure on exhaustion. Short entropy
input is rejected before touching USB. This is a conservative temporary
provisioning contract, not proof that the CIC itself has a secure RNG.
A target supervisor and secure seed source are still needed.

For the host integration (full checkout, no QNX SDK):

```sh
sh cpl/tests/run_radio_ipc_tests.sh
TEST_CFLAGS="-fsanitize=undefined -fno-sanitize-recover=all" sh cpl/tests/run_radio_ipc_tests.sh
```

The test builds independently linked AA and provider executables, first
exercising the actual session controller/IPC/byte bridge with simulated radio
and TCP backends, then running the standalone service entry point as a third
executable with the same simulated backend. Tests cover fragmented phone
messages, exact outgoing credential fields, successful control ACK, projection
bytes, invalid protocol version and length, wrong message type, premature
confirmation, cancellation, insufficient entropy before USB, invalid
configuration, missing/incorrect ACK and receive timeout. The deterministic
entropy bytes in the test are test fixtures only. The actual pinned lwIP
cross-process projection test remains separate.

No QNX executable or physical USB/radio validation is claimed. Next: link
the target provider objects with actual QNX USB / lwIP / crypto / firmware
dependencies, verify AF_UNIX and entropy supply on the CIC, implement a
supervisor for exclusive radio ownership and reconnect, and implement
user-approved fresh Bluetooth pairing and Wi-Fi MAC enrollment. Only after
those steps can AAPlugin and installer enable wireless mode.

## Supervised radio processes and bounded reconnect

`supervisor/radio_supervisor.c` is a standalone, single-threaded supervisor
for the provider and an independent AA client process. It does not link
either protocol implementation, and is not launched from the production
HMI/plugin. It creates private control, projection, and entropy socketpairs
for each attempt, plus a silent parent watchdog pipe. It launches the two
absolute, trusted executable paths using fork/exec (no shell), keeps only
the designated descriptors in each child, and closes its copies of the
data channels. The AA client executable receives CONTROL_FD and
PROJECTION_FD as its two arguments.

The supervised provider invocation adds WATCHDOG_FD and LOCK_FILE to its
existing command line. It independently verifies the pipe read end, obtains
the provider lock before entropy/USB startup, and checks for watchdog
revocation on each cancellation/authorization check. A closed pipe,
unexpected pipe data, or pipe error revokes the radio session. The old
direct invocation remains available only for controlled development tests.

The common lock contract (`shared/radio_owner_lock.h`) is an owner-only
regular file in a trusted directory, with independent POSIX record locks:
byte 0 is held by the supervisor until both children have been reaped;
byte 1 is held by the provider through USB teardown. The file is never
unlinked while used; lock acquisition and inability to verify the file
fail closed. The supervisor checks byte 1 before launching any attempt.
The two-byte design prevents another supervised provider from obtaining
USB ownership while an orphan provider still holds its lock, even if the
old supervisor was killed. This is **cooperative**, not a kernel USB
ownership guarantee: the existing CarPlay plugin and legacy direct
invocation do not use this lock. Do not start the supervised mode while
those radio owners are active. No production CarPlay code was changed.

Each attempt consumes a new 4096-byte entropy pool from the selected
trusted source before spawning anything. The source is either the explicitly
selected system /dev/urandom character device (no fallback if missing) or
a trusted inherited pipe/socket descriptor. A short or unavailable source
terminates the supervisor without retries. The supervisor wipes the pool
after transferring it; the provider consumes and erases its own copy.
The external supervisor/source remains responsible for ensuring true CSPRNG
quality and non-reuse; the test uses deterministic fixtures only.

When either process exits the supervisor revokes the watchdog, asks the
other process to stop, and reaps both before scheduling a new attempt.
Retry count is explicitly bounded (1..10); delay is 1, 2, 4, then 8 seconds.
Configuration/exec failures, uncertain teardown, a forced kill, and
an already-held provider lock stop retries. A child not exiting after
3 seconds gets SIGKILL and is reaped; the OS may still delay reaping if a
driver is uninterruptibly blocked, so no hard real-time cleanup is claimed.
SIGTERM/SIGINT stops attempts. Successful reconnect means a **new**
connection and fresh credentials, not recovery of a former byte stream.

The development launcher contract is:

```text
cic-radio-supervisor PROVIDER_PATH AA_CLIENT_PATH LOCK_FILE ENTROPY_FD_OR_system ATTEMPTS BT_MAC WIFI_MAC SDP_UUID_HEX RFCOMM_CHANNEL SSID FW_DIR BOND_DIR TCP_PORT
```

This is not yet a vehicle installation command. The supervisor requires
trusted executable and lock directories, valid enrolled BT bond and Wi-Fi
station MAC, firmware and operational state paths, and exclusive radio
ownership. A real AA client worker and on-target build/runtime validation
are still necessary.

`aa/src/libcicaa/aa_radio_projection.{c,h}` is the AA-side adapter:
it validates the preconnected local AF_UNIX endpoints, owns both descriptors,
runs the actual bootstrap and waits for ACK, closes control IPC, and
exposes the projection connection via the existing `aa_transport_t` contract.
The local guard is checked before and after projection I/O; receive waits
are sliced into <=50 ms intervals. A send may block for its explicitly
configured timeout (up to 10 seconds). The caller must stop/recreate the
session after any negative transport result. There is no GAL/HMI worker
or launcher wiring in the production plugin yet.

### Verification

`sh cpl/tests/run_radio_ipc_tests.sh` now builds the actual supervisor,
provider entry point and independent AA test client as separate executables.
The USB/radio and TCP backends are simulated in this test. It verifies
two full sequential bootstrap/projection exchanges with distinguishable
fresh entropy blocks, duplicate supervisor rejection, a retained provider
lock, watchdog shutdown after SIGTERM and after SIGKILL of the supervisor,
short entropy rejection, and no retry after forced peer termination.
The AA adapter is exercised with actual local projection bytes and guard
revocation. The previous synthetic-Ethernet pinned lwIP test remains
independent. UBSAN runs are supported with TEST_CFLAGS as above.

The supervisor/module code compiles and executes on Linux. No QNX 6.3.2
supervisor/service binary, actual USB ownership, physical wireless phone
connection, new Bluetooth pairing, randomized MAC enrollment, or production
CarPlay/AA plugin integration is claimed. Next: a target build/link route
and a real AA worker, plus user-approved pairing/phone enrollment and
exclusive ownership integration with production radio users.

## Explicit first-phone enrollment and optional randomized Wi-Fi MAC support

A separate experimental pairing-only entry point
`cpl/src/radio_service/cp_radio_pair_main.c` uses the actual QNX RTL8821CU
USB interface contract and a single-worker HCI enrollment implementation
(`bt_pairing.c`, `bt_pairing_worker.c`, `bt_pair_store.c`, all under
`cpl/src/radio_service/`). These are outside the production CarPlay source
glob: no existing iAP2/SDP/RFCOMM behavior, firmware installer or production
plugin is changed. The pairing process acquires both cooperative lock slots
before opening USB and never starts a WLAN AP or a Bluetooth projection
service. Legacy CarPlay/other USB owners must still be disabled explicitly.

The controller is reset, discoverability disabled during setup, SSP enabled,
then a bounded 60-second pairing window opened. Only the first incoming
BR/EDR ACL candidate is considered; all subsequent candidates are denied.
The local capability is DisplayYesNo, General Bonding with MITM protection;
the remote capability must also support DisplayYesNo. No Just Works,
legacy PIN, passkey entry, OOB or existing link-key reuse is accepted in
this pairing-only mode. The local terminal must explicitly verify the
phone's matching six-digit Numeric Comparison value (20-second approval
limit). A rejection, stale/mismatched value, disconnect, controller error,
timeout, or unauthenticated key fails closed. Enrollment requires successful
SSP and authentication, encryption confirmation, and a new authenticated
P-192 or P-256 combination key (HCI key type 0x05 or 0x08). Reference:
Bluetooth Core 5.4, Vol 4 Part E, sections 7.1.29 / 7.7.23 / 7.7.42
([HCI functional specification](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-54/out/en/host-controller-interface/host-controller-interface-functional-specification.html)).
Exact event ordering and controller support still require real-device tests;
the conservative mode may reject otherwise valid phones.

The development pairing command interface is:

```text
cic-radio-pair LOCK_FILE FW_DIR BOND_DIR NAME
```

This is not yet a vehicle-install command. It requires a trusted local
terminal, not an unattended pipe; the user must compare the displayed
six digits with the intended phone before entering them. A dedicated
preexisting owner-private absolute bond directory is required. The
authenticated key is written using the existing `bt_bonds.txt` single-line
format, with 0600 permissions, a synced temporary file and atomic
no-overwrite publication. Existing files are never replaced. The current
first-enrollment implementation supports one phone per private directory;
there is no automatic deletion/repair of old bonds. Hard-link support and
crash durability of directory metadata on the CIC filesystem are unverified.

The supervisor's existing BT_MAC / WIFI_MAC parameters now accept the
explicit combination `paired auto`:

- `paired` reads the Bluetooth address from a single canonical authenticated
  bond in the protected directory. It rejects weak keys, permissive modes,
  multiple/malformed entries and non-regular/symlink files.
- `auto` is allowed only with `paired`; the session controller independently
  checks the same private authenticated bond. After authenticated Bluetooth
  handoff has exposed a unique ephemeral WPA2 PSK, it binds the first WPA2
  authenticated unicast station MAC for this session. A second distinct
  station, station loss, BT loss or AP loss terminates the whole session;
  there is no MAC replacement during the same session.
- This is proof of possession of the session PSK, NOT cryptographic proof
  that the station and Bluetooth hardware identities are the same device.
  It relies on the trusted AA client distributing the fresh PSK only over
  the approved Bluetooth link. It is an explicit opt-in, not a weakening of
  the existing pre-approved Wi-Fi MAC default. DHCP and TCP admission still
  require the session's live association and successful protocol handoff.
  The MAC is not persisted; reconnect permits a newly randomized address.

Host tests:

```sh
sh cpl/tests/run_bt_pairing_tests.sh
TEST_CFLAGS="-fsanitize=undefined -fno-sanitize-recover=all" sh cpl/tests/run_bt_pairing_tests.sh
sh cpl/tests/run_radio_session_tests.sh
sh cpl/tests/run_radio_ipc_tests.sh
```

The pairing test uses the real policy and real worker with a fake HCI USB
event/command transport, plus the real private bond store. It checks user
approval gating, wrong/expired code, second candidate rejection, refusal of
unsupported IO/key type and premature completion, authenticated key
publication and protected single-bond loading. The pairing entry point is
compiled as a host object (not linked to target USB). The supervisor test
runs the actual provider and AA test process in `paired auto` mode with
simulated hardware and denies insecure bond-file permissions; session tests
check early association, second station and station disconnect revocation.
Physical phone pairing, randomized MAC behavior, QNX/SH4 link, production
radio ownership and HMI UI integration remain to be verified/implemented.

# cpl: CarPlay for the BMW CIC

CPPlugin and libcicplay: wired and wireless Apple CarPlay on the CIC HIGH head unit (QNX 6.3.2, SH4), with its
installer and the stick's settings. It is installed by its own USB stick and leaves Android Auto (`../aa/`) alone.

## Getting the sources

```
git clone --recurse-submodules <this repo>      # or, after a plain clone: git submodule update --init --recursive
```

The build uses mbed TLS from `aa/third_party/mbedtls`, FAAD2, lwIP and Monocypher from `cpl/third_party/` (all git
submodules), the c64avc decoder from `com/c64avc/` and the RTL8821CU firmware from `com/wireless/realtek/`.

## What you need

- **QNX Momentics 6.3.0 SP3**, its SH4 GNU tools (`ntosh-gcc-3.3.5` ...): `QNX_HOST` / `QNX_TARGET` point at it.
  Only the GNU tools are run (no qcc, no licence check).
- **TI C6000 code generation tools 7.4.24** (the last release for the plain C64x): `TI_CGT` points at it.
- Python 3.9+, and Pillow for `cpl/tools/make_oem_icon.py`.
- An **MFi identity** (`certificate.p7b`, `identity.pk8`) in a directory of your own, outside the repo: `MFI_DIR`.
  Without it the stick is built without `MFI/`.

## Building the stick

From the repository's root:

```bash
python3 cpl/tools/make_oem_icon.py --out /path/to/icons      # once: the CarPlay OEM exit icons
QNX_HOST=... QNX_TARGET=... TI_CGT=... DSP_BUILD=/path/to/dsp-build \
MFI_DIR=/path/to/mfi ICONS_DIR=/path/to/icons \
    python3 cpl/tools/build.py --out /path/to/out
```

The stick is `out/usb/` (copy its contents to the root of a FAT32 stick); `out/cic_cpl-<version>.zip` is the same
without the MFi identity, `out/cic_cpl-recovery.zip` is a stick that uninstalls CarPlay, and `out/cic_cpl-fs0.zip`
is a read-only stick that dumps `/dev/fs0` (also buildable standalone with `cpl/tools/build_fs0_stick.py`). `--no-blob`
builds without the DSP decoder blobs (the TI tools are then not needed).

## Supported HmiMain builds

| HmiMain build                             | Date       | DSP image |
| ----------------------------------------- | ---------- | --------- |
| `CIC_L6_Release B1003-500-0947B` Build 51 | 2009/11/13 | 2026684   |
| `CIC_L6_1009 B1009-500-1019C` Build 91    | 2010/05/06 | 2356132   |
| `CIC_L6_1009 B1009-500-1023AJ` Build 100  | 2010/06/09 | 2356132   |
| `CIC_L6_1009 B1009-500-1023B` Build 103   | 2010/06/14 | 2362232   |
| `CIC_L6_1009 B1009-500-1023BJ` Build 106  | 2010/07/01 | 2356132   |
| `CIC_L6_1009 B1009-500-1023C` Build 107   | 2010/07/01 | 2362340   |
| `CIC_L6_1103 B1103-500-1048A` Build 43    | 2010/11/26 | 2363004   |
| `CIC_L6_1103 B1103-500-1049A` Build 44    | 2010/12/03 | 2363004   |
| `CIC_L6_1107 B1107-501-1121A` Build 11    | 2011/05/20 | 2363004   |
| `CIC_L6_1107 B1107-501-1123B` Build 14    | 2011/06/06 | 2363004   |
| `CIC_L6_1107 B1107-501-1123C` Build 15    | 2011/07/12 | 2363004   |
| `CIC_L6_1107 B1107-501-1123I` Build 23    | 2011/08/31 | 2363004   |
| `CIC_L6_1107 B1107-501-1123L` Build 32    | 2011/10/21 | 2363004   |
| `CIC_L6_1107 B1107-501-1123Q` Build 41    | 2012/01/12 | 2363004   |
| `CIC_L6_1107 B1107-501-1123S` Build 46    | 2012/04/05 | 2363004   |
| `CIC_L6_1203 B1203-490-1135A` Build 68    | 2011/08/31 | 2363004   |
| `CIC_L6_1203 B1203-490-1143A` Build 72    | 2011/10/21 | 2363004   |
| `CIC_L6_1203 B1203-490-1215A` Build 105   | 2012/04/05 | 2363004   |
| `CIC_L5_1107 B1107-501-1121A` Build 12    | 2011/05/20 | 2363004   |
| `CIC_L5_1203 B1203-490-1207A` Build 77    | 2012/02/09 | 2363004   |

If your HmiMain or DSP image is not listed:

1. Copy the contents of `cic_cpl-fs0.zip` (built by `cpl/tools/build.py` or `cpl/tools/build_fs0_stick.py`) to the root
   of a FAT32 USB stick and plug it into the running CIC. It is read-only on the CIC and writes `CICVER/fs0.img`
   (raw copy of `/dev/fs0`), then reboots once when done.
2. On a PC, extract `HmiMain` and `dvd_dm642.bin` from the dump:

   ```bash
   python3 cpl/tools/extract_fs0.py CICVER/fs0.img
   ```

3. Open an issue with `HmiMain`, `dvd_dm642.bin`, `CICVER.TXT`, and your `plugin.log`. Do not share `fs0.img` itself:
   it contains private vehicle and owner data.

## Wireless

### Shared radio with Android Auto (development)

When the Android Auto 0.2.x radio directory is installed, the updated CarPlay
worker must hold both byte-range locks in
`/mnt/hbdebug/aap/radio/owner.lock` before USB probing or media initialization.
It releases its lease after session cleanup. An active Android Auto supervisor,
provider or pairing process causes CarPlay to decline the connection rather
than take the adapter. The lock file is never removed. When the Android Auto
radio directory is absent, standalone CarPlay behavior is unchanged.

The start API acquires the lease before returning success to the HMI; a
refused request does not start the HMI session poller or its DSP preflight.
Auto-open also distinguishes an actual Apple USB device (or known wired USB
hang) from the mere presence of the shared radio dongle:

| Observed hardware | CarPlay auto-open eligibility |
| --- | --- |
| USB iPhone | USB; never fall back to wireless if the phone disappears |
| RTL8821CU alone, AA radio directory absent | Wireless as before (standalone CarPlay) |
| RTL8821CU alone, AA installed, AA auto-connect explicitly off, CarPlay bond file present | Wireless CarPlay eligible |
| RTL8821CU alone, AA installed with auto-connect on/unknown, or no prior CarPlay enrollment | No automatic CarPlay start |
| No eligible device | No automatic start |

For co-installed AA 0.2.14 and CarPlay, the existing **Android Auto auto-connect**
setting is the wireless preference: disable AA auto-connect in its menu, disconnect
any active AA session, and enable CarPlay Auto-open after first pairing an iPhone
manually. Re-enable AA auto-connect to make AA the automatic wireless preference
again. Disconnect CarPlay before switching back. CarPlay only inspects metadata
for the existing AA `autoconnect.off` marker and its own nonempty `bt_bonds.txt`;
it never reads or alters AA bonds, writes the AA setting, or exports link keys.
The enrollment hint is not proof of an iPhone being present or of a valid bond;
the normal CarPlay authentication still applies. Invalid or ambiguous file
ownership/permissions fall back to AA-first.

The selected transport is pinned through the queued HMI request and checked
again at worker startup. Manual Connect retains existing transport detection
subject to the shared lease. When the radio or another projection is busy,
a fresh automatic connection waits at five-second intervals for up to 30 seconds,
without counting busy as a failed phone session. Disconnect, disabling auto-open,
or losing the selected eligibility cancels that wait. This is intentionally
conservative: it does not identify which wireless phone is nearby, preempt an
active session, coordinate older non-cooperating builds, or arbitrate every
display/audio route. Do not install during a projection session.
Automatic wireless CarPlay now waits for the receiver's video-ready signal
before the HMI starts auxsrc, links/reboots the media DSP, or probes decoder 3.
If no video becomes ready, that HMI media takeover and its DSP-release helper
are skipped. The wireless radio and native receiver still initialize and use
the existing bonded-phone paging/connection machinery; this is not a passive
Bluetooth scan. Manual and USB connections keep immediate media preparation.
While the automatic wireless listener has not accepted an AirPlay connection,
it rechecks the AA preference once per second and stops its own listener to
release the radio lease if AA becomes preferred. A session that has already
seen a phone is not deliberately interrupted by this preference check.
This does not detect an Android phone over Bluetooth, unify the two Bluetooth
stacks, or guarantee an instantaneous handoff at the connection boundary.
Bonded-phone discovery reuses the existing Classic Bluetooth HCI and iAP2
SDP/RFCOMM implementation. Candidate selection now rotates through eligible
bonded phones, independently of the retry counter. A failed HCI page
(including command-status or local transport failure) backs off from 4 seconds
to 30 seconds; retries do not force a manually suppressed peer. An outgoing
bonded ACL that fails to establish RFCOMM within 45 seconds requests a normal
HCI disconnect and only tries another peer after controller confirmation.
An established RFCOMM session stops the scan; a late failure or extra ACL is
not allowed to replace a connected peer. Suppression remains in-memory for
the lifetime of the Bluetooth stack, not a cross-reboot phone blocklist.
This is CarPlay's bonded-peer selection, not Android Auto service discovery;
the AA stack and transport lease remain separate.

The SDP client now has a reusable service probe for caller-supplied 128-bit
UUIDs. Outgoing iAP2 discovery uses it to verify the exact iPhone service
class and its RFCOMM channel in the same service record; unrelated or stale
responses are never accepted as positive platform evidence. The probe
supports continuation tokens (up to 4 requests / 1024 attribute bytes),
rejects malformed, ambiguous or incomplete records, and retains the legacy
client API for other callers. A positive service result is capability
evidence, not authentication. Existing iAP2 and AirPlay authentication and
incoming connection behavior are unchanged. A missing iAP2 service does not
imply Android Auto; a future shared selector needs a verified AA-specific
signal from the actual AA backend. The stricter outgoing SDP query still
needs physical iPhone interoperability validation.
Target QNX validation and iPhone end-to-end testing remain required.

Host tests: `sh cpl/tests/run_cpl_radio_lease_tests.sh`,
`sh cpl/tests/run_cpl_auto_policy_tests.sh` and
`sh cpl/tests/run_bt_page_policy_tests.sh` (fake HCI), and
`sh cpl/tests/run_bt_sdp_probe_tests.sh` (service discovery).


Wireless CarPlay needs a USB Wi-Fi + Bluetooth dongle with the Realtek **RTL8821CU** chip. Tested: TP-Link Archer
T2UB Nano. Other RTL8821CU Wi-Fi + Bluetooth dongles should work but are untested. Dongles with other Realtek chips
(RTL8811CU, RTL8812BU, RTL8188 and so on) are not supported.

## Button remapping (`CPLSET/buttons.txt`)

See [`CPLSET/buttons.txt`](stick/CPLSET/buttons.txt) on the USB stick. Defaults:

- **iDrive hardkeys** (active while CarPlay is on screen and not under camera/PDC): `menu` (default `home`), `option` (`cic_home`), `media` / `cd` (`now_playing`), `radio` (`stock`), `tel` (`phone`), `nav` (`maps`).
- **Steering wheel / center stack**: `mfl_voice` / `ptt` (`siri`), `mfl_tel` (`call`), `mfl_skip` (`skip`), `panel_skip` (`skip`), `mfl_wheel` / `wheel` (F-series steering-wheel scroll wheel turned, one track a flick: `skip` or `stock`; `mfl_wheel_inverted=1` for up = next / down = previous, default `0`), `mfl_wheel_press` / `wheel_press` (its short push, on the release: `play_pause` or any single-button action). While CarPlay audio is the source, the skip keys and the scroll wheel are CarPlay's alone (the car does not react to them, and a long push of the scroll wheel does nothing); on any other source they are the car's. A scroll wheel push set to a non-media action (e.g. `select`) is CarPlay's whenever that action is, like the other steering-wheel buttons.
- **Actions**: `stock` (pass through to CIC), `home`, `back`, `select` (the knob's push), `cic_home` (leave CarPlay to CIC Main Menu), `maps`, `now_playing`, `phone`, `music`, `siri`, `play_pause`, `play`, `pause`, `next`, `prev`, `call` (answer/end active call even when hidden, else CarPlay Phone), `call_only` (answer/end calls, else stock CIC), `call_accept`, `call_end`, `mute`, and `skip` (`mfl_skip` / `panel_skip` / `mfl_wheel` only).

If `CHmiApplicationManager` cannot be resolved at runtime, `menu` and any `cic_home` binding stay stock CIC so you cannot be stranded without a CIC Main Menu button.

## Languages

The CarPlay page follows the language set on the CIC: the button labels, the settings line under them and the status
line are shown in English, German, French, Italian, Spanish, Dutch, Portuguese or Polish (any other language: English).
CPPlugin.so reads the CIC's RHMI data model `mmi.language` the same way it reads `vehicle.location`, so no HmiMain
addresses are involved and every supported build gets it; a language change shows up while the page is open. Texts go
to the CIC as UTF-16, so accents and Polish letters come out right.

The English texts are in `src/cic/cpl_messages.h`, their translations in `src/cic/cpl_i18n.h`. CPPlugin.so (NOR flash)
holds only the button labels and the settings words; every other text is translated by libcicplay.so, so a status
shown before libcicplay.so is loaded (for example "Corrupt Install") stays English. `plugin.log` is always English and
records the CIC's language number (`mmi.language=`).

## Android Auto on the same CIC

CarPlay and Android Auto (`../aa/`, installed by its own stick) can be used one after the other without a CIC reboot.
Only CarPlay does anything for this; Android Auto is used as it is. Each plugin links its own patched DSP image over
the car's `dvd_dm642.bin` (a link in RAM, `dspload on`), and both hook the same steering-wheel keys.

- **DSP image.** CarPlay's `dspload on` removes Android Auto's link before it links its own image (the DSP is then
  rebooted, as in the first session of a boot). When Android Auto is installed (`/mnt/hbdebug/aap/dvd_dm642_aa.bin`
  exists), every CarPlay session removes its own link when it ends (`dspload release`, no DSP reboot), because
  Android Auto's `dspload on` links only over the stock image. So with both installed, each CarPlay session starts
  with a DSP reboot; with CarPlay alone the link stays for the whole boot, as before.
- **Steering-wheel keys.** CarPlay hooks its keys when a session starts and gives them back when it ends; Android
  Auto hooks the skip keys and the voice key at its first Connect of a boot and keeps them. A CarPlay session that
  finds Android Auto's hook goes in front of it: what CarPlay does not take goes on to Android Auto's hook (which
  gives it to the CIC), and at the end of the session the key goes back to Android Auto's hook. For the voice key
  CarPlay needs the CIC's own handler, which it remembers in `/mnt/hbdebug/cpl/ptt_stock.bin`: CPPlugin.so reads it
  when it is loaded at boot (before Android Auto's autoconnect can hook the key) and any session that finds it free
  writes it too.
- **Video and the stop file.** CarPlay has its own ring `/cpl_live` and stop file `/dev/shmem/cpl.live.stop`; Android
  Auto's `/cicaa_live` is only looked at. CarPlay does not start its `cicaalive` or relink the DSP while Android Auto's
  `cicaalive` reads `/cicaa_live`.

Known limitations (Android Auto itself does not check for CarPlay):

- Do not start Android Auto while a CarPlay session runs (e.g. wireless CarPlay and an Android phone plugged in):
  Android Auto would find CarPlay's DSP link and the video route in use. End the CarPlay session first (Disconnect, or
  the phone gone).
- If Android Auto's first Connect of a boot falls inside a CarPlay session, Android Auto has no steering-wheel keys
  until the next CIC reboot (it tries to hook them only once).
- The voice key goes to Siri while Android Auto's hook is in the entry only if the CIC's handler is remembered
  (normally from the boot itself, see above; `plugin.log`: `voice key: HmiMain's handler remembered`). If it is not,
  the voice key starts BMW voice control during CarPlay in that boot. The skip keys do not need this.

## Troubleshooting

- **No call or Siri audio (voice connection refused):** Create an empty file named `nosvs.on` inside `CPLSET/` on the USB stick
  and reinstall.

## Licence

GPL-3.0 (`LICENSE`), except `src/dsp/` (cicaalive and dspload, AAPlugin's code with our changes: PolyForm
Noncommercial 1.0.0, `src/dsp/LICENSE.md`). The third-party components are in `../NOTICE`.

## References

- [DiPlay](https://github.com/shihabal3amri/DiPlay) (GPL-3.0): CarPlay for BYD Android head units. The AirPlay
  pairing (`src/airplay/ap_pairing.c`, `ap_crypto.c`), the timing channel (`ap_ntp.c`), the audio streams
  (`ap_audio.c`), the receiver identity (`ap_identity.c`) and the local MFi authentication (`src/mfi/mfi_local.c`)
  follow its implementation.

### Shared projection evidence (development API)

The optional native exports `cicaa_session_evidence()` and
`cicplay_session_evidence()` return a versioned unsigned 32-bit snapshot
(`shared/projection_evidence.h`): platform, selected transport and session
phase. An absent export is unknown, not evidence for the other platform.
The AA source reports matched protocol version, encrypted service discovery,
video start and accepted video messages; CarPlay reports pair-verify,
RECORD, accepted screen configuration and received main-screen frames.
The screen/video phases are milestones, not proof of currently visible
pixels. Native overlays, audio ownership and display focus are distinct.
AA's optional TLS certificate verification is not a device identity guarantee.

The shared selector returns no platform until protocol evidence exists,
and explicitly returns conflict if both backends report protocol evidence.
This selector is not a new HMI dispatcher or mutual exclusion mechanism;
the existing leases and route checks remain required. Do not start a second
backend to manufacture evidence while another owns the radio. A selected
transport during WAITING is not a connected phone. Closing/disconnected
sessions are not eligible. Older installed binaries without the optional
exports are unchanged; in particular this source change is not a rebuilt
0.2.14 AA release. Host contract test:
`sh cpl/tests/run_projection_evidence_tests.sh`.

### Cross-backend admission and compact status

Both rebuilt backends acquire the same RAM-backed named shared-memory
object with `O_CREAT|O_EXCL` before accepting a session start. This is an
atomic cooperative admission check even if the DSOs share HmiMain's PID,
where POSIX record locks cannot distinguish their threads. AA releases it
after transport/child cleanup; CarPlay releases it after backend cleanup.
A refused CarPlay start enters its existing bounded busy-retry path; AA
returns a distinct busy code. The independent radio lease and HMI
display/audio ownership checks remain necessary. The admission gate does
not reserve HMI routes after the backend ends, and does not apply to
legacy binaries or independent radio pairing utilities.

An abandoned object is deliberately never stolen after a crash or
uncertain cleanup; a full CIC reboot is the recovery. The target's
`shm_open(O_EXCL)` and `shm_unlink` semantics must be checked on QNX
6.3.2 before enabling a joint release. Both updated backends must be
installed together for the new gate to cover both platforms. This does
not implement automatic wireless platform discovery or switch preference
away from the existing configured policy.

When logging is off, the English and Hungarian HMI display a compact
session/transport status from the optional evidence export. Older
backends, other languages, enabled diagnostics, and terminal results
retain existing behavior. Host contract and concurrency test:
`sh cpl/tests/run_projection_claim_tests.sh`.

### Deferred transport changes and legacy AA protection

The automatic CarPlay watcher retains a newly eligible USB/Wi-Fi target
while the previous session or its HMI player is still closing. It does
not interrupt a running session. An arrival is consumed only when
posted, admitted to the existing bounded busy-retry path, rejected
terminally, duplicated on the active transport, or made ineligible;
the disconnect/unplug gate still suppresses the previous transport.

Both manual Connect and the actual delayed automatic HMI job now check
for a foreign live-video reader before starting the backend or
installing session hooks. This is a conservative compatibility guard
for the deployed AA 0.2.14 radio/runtime and later HMI-only updates:
absence of a live video reader is **not** proof that a legacy AA
backend has ended. Cooperative projection claims, radio leases and
ownership checks are still required. No forced session preemption or
automatic cross-platform wireless selection is added.

Host tests: `sh cpl/tests/run_cpl_auto_policy_tests.sh`.
CarPlay policy, Bluetooth, lease, claim and evidence tests plus the
32-bit HMI declaration syntax check run in the CarPlay host CI workflow.
These are not a QNX target build or in-car validation.


### Cancelled automatic admission
A refusal before CarPlay displays a picture (exact radio-busy or target-gone
result) is not a successful phone connection. Automatic non-recovery starts
now retain a bounded retry for the same eligible transport rather than
setting the unplug gate. A disappeared target clears the retry; a new
arrival is handled by the normal watcher. Thread creation no longer renews
the 30-second admission deadline. A completed session, generic phone
failure, explicit Disconnect, and manual/recovery starts retain the existing
end-of-session policy. No active AA or CP session is preempted. This is
host-tested policy and HMI syntax, not an iPhone or QNX runtime result.

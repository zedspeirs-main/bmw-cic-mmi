# BMWS CIC: matched Android Auto phone-manager profile

Source and host regression profile, not a deployable release yet. No changes
to the existing six-row 0.2.x XML or previously installed binaries.

Android Auto > Mentett telefonok (Saved phones):
- Pair phone: adds or refreshes one authenticated Bluetooth bond. Up to eight.
- The numbered phone row cycles saved phones; * denotes explicit selection.
  A cached friendly name and address suffix are shown when available; otherwise
  the full address is shown.
- Use this phone: remember a particular saved phone for subsequent connection.
- Automatic phone selection: clear explicit preference, allow any saved phone.
- Delete phones: open a separate deletion submenu.
  - Forget this phone: press twice within ten seconds, exact displayed address
    only. Switch to automatic or another phone before forgetting the selected one.
  - Forget all phones: press twice within ten seconds. Clears AA bonds and
    the preferred peer under the exclusive radio lock, including recoverable
    malformed private stores. CarPlay is not affected.
  - Back: cancel the pending confirmation and return to the saved-phone list.
- Back: return to Android Auto; select Connect after an explicit change.

Friendly names depend on available Bluetooth metadata. Logging as a
main-page option is replaced only in the new experimental profile. Pairing can
stop an existing AA session using the existing controlled teardown; all other
management operations require an idle radio and must not force release a lock.
The saved-phone store is shared with the matched AA provider, not CarPlay.
No pairing keys are exported to the HMI. A manual selection/removal suppresses
automatic connection for the remainder of that idle session until Connect.

Build the plugin with `aa/tools/build_sdk_free.py --experimental --alpha-hungarian
--auto-transport --compat-hmi --phone-manager --out NEW_DIR`.
Build the backend with `tools/build_aa_backend_sh4.py --phone-manager` plus its
existing audited field library inputs. The target files must be staged as one
matched set, not mixed with any old installer:
- new AAPlugin.so and AAPlugin.xml
- radio/libcicaa.launch32.so (both versioned phone-management symbols required)
- radio/cic_radio_provider32
- radio/cic_radio_supervisor32
- radio/cic_radio_pair_ui32 (requires --hmi and multi-phone enrollment)
- preserve radio/bonds211, owner.lock, firmware and existing ready/auto markers.

The new HMI and backend flags deliberately do not change defaults. Host tests
exercise the real store ABI, exact selection, lock exclusion, removal, empty
store, paired helper paths and XML references. SH4 HMI CI does not establish
target runtime compatibility; target-native backend/provider/helper audit,
installer transaction/rollback and in-car HMI validation remain required.
The HMI's small synchronized storage operations have not been latency-tested
on CIC. No changes to native vehicle safety displays or CarPlay connection policy.

Reset is explicit, never triggered by installation. It refuses insecure or
non-regular store paths. Known name metadata is cleaned best effort; stale name
metadata for a newly enrolled peer is discarded before enrolment. If revocation
succeeds but selector removal fails, the operation reports failure and must be
retried; it does not restore revoked bonds.

## Background USB admission
The matched experimental HMI uses the intent-aware AA backend for automatic
wired-only discovery (including when there are no saved AA bonds). It does
not configure the Bluetooth provider or require a bond to discover a wired
Android phone. With a positively identified iPhone and no Android candidate
it yields the common projection claim for the existing bounded retry interval,
rather than running the legacy wired search and preparing the DSP. A manual
Connect remains a wired AA request. Unknown USB inventory still follows the
legacy wired discovery path; this is not complete iPhone hotplug detection
during an already running wired search. The DSP is deferred until the current
AA session supplies screen-ready evidence. Both menus remain independent.

## Native interruption display-latch recovery
A parking or native-audio interruption may stop the video worker directly
from the HMI callback, between two AA poll samples. The poller now observes
a separate stop generation and invalidates the previously accepted display
request once. It may queue a new start only when existing return evidence,
the live AA session and video readiness allow it; the worker's ownership
checks still prohibit overlapping teardown. Generic player failure is not
treated as a native return. This addresses a reproducible state-machine
race, not a new decoder for HVAC/vehicle warning events. Those event paths
still require field verification.

## Matched review output against the working R4
The native SH4 workflow now builds the HMI, backend and all three radio
executables from one checkout. Its final job rejects mixed source commits,
incorrect report digests, missing programs, incorrect SH4 types and the
wrong phone-manager XML. It includes a review plan with the intended six
update targets and the exact non-secret baseline binary/manifest digests
from the R4 installer.

The resulting BMWS-AA-MATCHED-REVIEW.zip is deliberately **not an
installer**: it has no autorun, no credentials, no paired phone records,
no stock firmware and no CarPlay replacement binary. New native CarPlay
source changes require a separate native build. No existing R4 file is
modified by this workflow. The target ABI and transaction/rollback
implementation must be verified before an in-car upgrade ZIP is produced.

## R4 in-place upgrade transaction (source only)

`installer/upgrade-r4-aa.sh` implements CHECK, INSTALL and ROLLBACK for
a future private, matched AA update. It expects a BMWSUP directory with an
ID (BMWS_R4_AA32), SOURCE-COMMIT.txt, exact old R4 AA/CP manifest and
binary references, and the six new AA targets under new/. This directory
is not part of the review bundle. No credentials enter the update.
Phase one persists copies on the HDD and disables the AA manifest; after
a reboot the next invocation verifies that HmiMain has unloaded AA and
no projection process is running. Phase two stages new versioned radio
files, replaces only the AA XML and plugin, and restores the original
AA manifest last. CP is compared but not changed. The new radio files
are retained on rollback; old radio files, settings and bonds are
preserved. An interrupted or uncertain transaction fails closed, and
rollback intent persists across reboot. A stale partial staging
directory requires review rather than automatic deletion.

The script has no USB autorun or reboot wrapper and is not released for
vehicle use. Host simulation covers successful upgrade, loaded-plugin
refusal, explicit and automatic rollback, journal recovery, collision,
unknown baseline and payload refusal. QNX mount behavior, atomic rename
semantics, free space and target execution still require verification.

The linker and review assembler share the required phone-manager export
contract (including intent, admission wait and session evidence). The HMI
must not silently fall back merely because those functions were hidden.

`tools/prepare_r4_aa_upgrade.py` constructs a private staging-only BMWSUP
ZIP from the exact clean R4 ZIP and same-commit review ZIP. It selects twelve
old and six new files by explicit allowlists and compares every digest
against the baseline or review manifest. It never extracts or includes
MFi credentials, paired devices, OEM firmware or USB autorun. The resulting
input is not a release installer. The transaction now checks the actual
backing-volume free space using the R4 df parser before disabling AA.

The dual R4 reference also includes the flash and HDD CarPlay menu descriptions
and the existing CarPlay backend. The AA-only transaction compares these
byte-for-byte and refuses a mismatch without replacing them. The staging
tool and CI assert Android Auto / Apple CarPlay names. The verified R4
CarPlay XML has additional pages compared to the current source XML;
neither the smaller source XML nor a new CP binary is substituted by
this AA transaction.

## Native ELF compatibility against actual R4 binaries

The matched build now restores the launch214 `cicaa_transport_state` export
using the versioned session evidence, without asserting a successful link
for invalid, idle or closing evidence. CI compares the actual five SH4 ELF
artifacts against the symbol/loader metadata derived from the exact R4
binaries (hash-bound to the existing baseline). New loader dependencies,
relocations, dynamic tags, removed symbols and changed alignment,
interpreter or ELF metadata fail the review. New imports are listed for
provider review, not silently accepted as a runtime proof.

The dc233221 artifact was inspected against the actual R4 package:
no new library dependencies, relocations or dynamic tags. The backend
introduced fchmod, mkstemp, rename, shm_unlink, unlink relative to its R4
binary; four were already imported by the R4 radio pairing helper.
The provider also added rename. The old backend export cicaa_transport_state
was missing and is restored here. No vehicle runtime result is claimed.

## One-shot target preflight USB

`tools/build_r4_aa_preflight.py` combines the verified R4 package and actual
matched review into one private CHECK-only USB ZIP. The encoder is the existing
`aa/tools/encdec_sh.py`. The wrapper cannot request install or reboot; it
compares twelve R4 files and captures only the six named runtime providers
to ABIOUT, recording aliases and distinct copies. It writes only to the USB.
The host simulation covers success, missing providers, modified R4 and
repeat-run refusal, including byte-for-byte unchanged simulated CIC storage.
This captures the missing target ABI information before any flash update.

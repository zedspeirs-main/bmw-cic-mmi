# Separate AA and CarPlay connection managers: multi-phone enrollment
Field report on 0.2.16-alpha: enrollment of another phone after the first
connection can fail. The repository's native AA enrollment helper also
contained a ready-marker guard and the native radio service accepted only
one canonical enrolled bond. The exact deployed binaries are not rebuilt
by this source change.
 
AA's explicit pairing UI reservation is retained. The native helper no
longer rejects an existing ready marker. Successful numeric comparison
and authenticated encryption are required before adding or refreshing a
bond. In the same private directory, store up to eight distinct AA bonds
in the existing text format, latest enrollment first. Existing valid
single-bond files are accepted without a migration step. A full store
rejects a ninth distinct phone rather than silently deleting another.
Cancellation, malformed/insecure files and failed writes do not replace
existing bonds. All writers must hold the existing exclusive radio lock.
 
For the AA paired + auto radio profile, the service passes a validated
allowlist to the generic Bluetooth stack. It accepts a connection only
from an enrolled peer and locks projection to the first authenticated
and encrypted RFCOMM connection. No unknown device enrollment or
simultaneous projection is permitted. Explicit fixed-peer mode remains
unchanged. This is incoming reconnect admission, not active polling of
all previously paired Android phones. Device names, per-device deletion,
manual choice and active discovery are separate future work.
 
CarPlay retains its independent HMI/session and state directory; do not
copy AA keys into CarPlay or enable dual_auto.on in the installer.
Shared code and the physical radio/projection claim are not shared
connection databases. The experimental alternating scheduler stays
disabled. A future explicit platform-mode selector should determine
which manager may auto-start on shared hardware.
 
Ship only with matched launcher, pair helper, provider and supervisor
built for QNX SH4LE, retaining the deployed bonds211 path and settings.
Host tests are not proof of actual phone compatibility. Verify old
phone, second phone, re-pair, manual disconnect and both devices in
range on a parked vehicle before a release.

## Device management and persistent selection
The matched native pairing executable now also supports local-terminal
management actions. These are native operations, not HMI menu entries yet.
Use the same AA bond directory and owner.lock as the matched AA provider;
never use the CarPlay state directory. Every command takes both lock bytes
nonblocking. A busy radio means no change. The tool does not open USB and
does not output link keys. Commands:

- `--list LOCK_FILE BOND_DIR`: selection mode, saved count, peer addresses.
- `--select LOCK_FILE BOND_DIR ADDRESS`: persist an exact enrolled phone.
- `--auto LOCK_FILE BOND_DIR`: return to any enrolled incoming phone.
- `--forget LOCK_FILE BOND_DIR ADDRESS`: remove exactly one saved bond.
  If that phone is explicitly selected, choose automatic or another device
  first; no ambiguous partial two-file update. Deleting the final bond
  removes the bond file; the updated AA HMI sees no enrolled radio phone.

The selected address lives in an atomically published 0600
`bt_preferred.txt` file in the AA private bond directory. No selection
file means automatic incoming admission. A malformed, insecure or stale
selector blocks wireless startup; explicit automatic reset may recover
a private regular selector file without touching the bonds. A selected
address is checked against the authenticated store at configuration,
after the provider acquires its lock, and before the session opens.
Re-enrollment does not change the explicit choice. The existing fixed-peer
mode with independently configured Wi-Fi MAC remains unchanged.
The native stack still accepts one authenticated/encrypted peer only;
selection cannot switch a live projection. No active Android polling or
friendly Bluetooth device-name display is implemented here.

The CLI is for the matched future build, not the binaries in 0.2.16 or
0.3.0-alpha. Do not copy just the executable over a deployed release.

## Confirmed AA reset (2026-12-30)
The matched experimental HMI now provides individual and all-phone deletion
with separate, expiring confirmations. Its reset operates only in the AA
private bond directory. Cached friendly names are displayed when available.
The local-terminal maintenance helper additionally accepts
`--reset-all LOCK_FILE BOND_DIR CONFIRM` (literal CONFIRM, local terminal only).
Use the matched AA directory and shared radio lock, not the CarPlay directory.
It refuses insecure paths and a busy lock, and allows recovery from malformed
private bond content. Never perform this automatically during an upgrade.

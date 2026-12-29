# BMWS Retrofit CIC – interactive installer (development preview)

**Source only: not a USB release.** The field-tested AA 0.2.16 RC1 and its
existing installer are unchanged. The passive renderer has compiled as SH4 ELF via CI; real QNX 6.3.2
validation and the interactive menu SDK build remain pending. Do not copy this branch to a vehicle.

The renderer is adapted from [wdijahah/bmw-cic-mmi](https://github.com/wdijahah/bmw-cic-mmi/tree/0c9c3b160d7c8b5ddc32083ad2b8d2b08844048f/com/instmenu)
(commit `0c9c3b160d7c8b5ddc32083ad2b8d2b08844048f`). Required notices and
the PolyForm Noncommercial license are included. The original bitmap font
and attribution footer are retained. The BMWS preview uses a blue/navy
palette, Hungarian ASCII text and a numerical percent display.

- Close (default), compatibility check, Android Auto update selection.
- Only a known HmiMain fingerprint and supported REMOTE_HMI coding proceed.
- The upstream renderer temporarily takes the iDrive controller; on controller
  mode change the preview exits rather than muting again. **This access
  must be validated on the target**, including abnormal exit and restore.
- The dispatch adapter consumes the exact 0.2.16 RC1 `CICMMI216/alpha.sh`
  and performs CHECK before INSTALL. It never writes flash itself.
- Progress is based on actual stages: preflight, backup/update, read-only
  flash, completion. A failed stage displays a red error; success requires
  exit status and expected markers, not merely a timer.
- The released preview packager is CHECK-only. The interactive development
  launcher requires a separate transaction marker to expose update/rollback.
  Neither launcher automatically reboots the CIC.
- CarPlay installation, upstream uninstall, config and flash-copy actions are
  not exposed by the BMWS menu or dispatcher. No phone data reset.
- `BMWSINSTALL.TXT` and `BMWSSTAGE.TXT` on USB hold textual stage results.

## Host regression checks

From this directory:

```sh
python3 test_dispatch.py -v
cc -std=c99 test_progress.c -o /tmp/bmws-test-progress
/tmp/bmws-test-progress
sh -n dispatch.sh
sh -n launch-preview.sh
```

The Python tests simulate the payload; they do not execute the real installer.

## Target build and release gates

The C adapter requires the same target ABI as the pinned upstream menu:
QNX 6.3.2 SH4 little endian, QNX procfs/devctl headers, libgf and the CIC
layer manager; include the repository's `cpl/src/plugin` (IBA profile
headers) and define `IM_VERSION` as a quoted version string. Verify the
profile headers against upstream and verify linker imports. No Linux SH4
compiler alone is sufficient to establish target ABI correctness.

Before enabling the AA upgrade selection: validate read-only display,
iDrive ownership/restore, error paths, USB removal, and manufacturer
warning/PDC display priority on a stationary test unit. Then validate exact
RC1 payload identity, stream its real stage markers, and coordinate a single
reboot only after successful installation, read-only flash and normal HMI
restoration. Do not deploy the preview as a boot wrapper.

## Passive graphic preview and SDK-free candidate build

`splash.c` is adapted from the repository's existing AA progress renderer.
It has no procfs or iDrive writes. Unlike the interactive renderer it only
shows a stage, numeric percentage, error state and attribution. It refuses
partial/malformed progress records, verifies the layer-manager draw/show
result before publishing `DISPLAY_READY=YES`, handles SIGTERM/SIGINT and
returns to the HMI after a terminal state or timeout. This is still a full
screen layer: stationary hardware validation is required for OEM-warning
priority and restoration.

The dispatcher now observes the actual `BACKUP=PASS` and
`FLASH_READONLY=PASS` markers during the foreground installer invocation.
It does not manufacture intermediate success or mask the child's exit code.
A contradictory error marker results in failure, even with a zero exit status.

Additional host checks:
```sh
cc -std=c99 -Wall -Wextra -Werror test_progress_line.c -o /tmp/bmws-progress-line
/tmp/bmws-progress-line
cc -std=gnu99 -Wall -Wextra -Werror test_splash.c -o /tmp/bmws-test-splash
testdir=$(mktemp -d)
(cd "$testdir" && /tmp/bmws-test-splash && /tmp/bmws-test-splash show-fail && /tmp/bmws-test-splash update-fail)
rmdir "$testdir"
```
The display test uses simulated libgf/layer-manager functions and clock;
it checks successful restoration and two display failure paths, not real graphics.

On a host with GNU SH4 cross GCC/binutils (as used in the existing CIC
SDK-free core), the passive preview candidate is built with:
```sh
python3 build_splash.py --out /tmp/bmws-splash-candidate
```
The builder links temporary trap stubs, checks the QNX interpreter, ELF
format, imports, relocations and loader metadata, and outputs only the
experimental executable plus report. Run again with explicit copies of the
actual target libraries supplied via repeatable `--provider PATH` to audit
exports/dependencies. A link-only success is not a target ABI or runtime pass.
Never deploy the trap libraries (they are not included in the output).

The full menu still needs the SDK procfs/devctl headers. The existing project
QNX toolchain wrapper can now build that separately:
```sh
python3 build_interactive_qnx.py --out /tmp/bmws-menu-candidate
```
Neither build path generates an installation stick. No automatic reboot or
flash writes are enabled in the developer preview.

## Read-only USB preview orchestration

`launch-passive.sh` connects the renderer to the exact RC1 preflight.
It stages the renderer into flat `/tmp` using cmp verification and waits
for DISPLAY_READY before CHECK. Only CHECK is reachable from the read-only
USB package; it never runs INSTALL or requests a CIC restart. The renderer publishes a separate
receipt only after returning the screen to the HMI and successfully
unregistering/disconnecting. A successful preflight is not a successful
preview until the receipt confirms SUCCESS. Error and incomplete display
states are distinct; an uncertain restore retains the session guard rather
than killing an unknown process or silently starting a new session.

`package_preview.py` prepares a future stationary-test USB archive from
the hash-pinned 0.2.16 RC1 ZIP, the SH4 candidate and **actual CIC provider
libraries**. It repeats the offline provider audit, verifies the candidate
hash/report, and constructs a CHECK-only alpha script from the existing
preflight, omitting every flash transaction routine. It encodes the USB
wrapper with the project's existing encdec_sh tool. The original RC1 USB
wrapper and write-capable alpha script are not copied. The archive has a
separate read-only identifier and can run only once until its USB test log
is removed. Nothing is installed or rebooted.

Example (paths illustrative; requires actual providers and their dependency
closure):
```sh
python3 package_preview.py --rc1 /path/to/BMWS-CIC-AA-0.2.16-RC1.zip \
  --candidate /path/to/sh4-candidate \
  --provider /path/to/libc.so.2 --provider /path/to/libgf.so.1 \
  --provider /path/to/libproject_qnxapp_collect_srvlayermanager_client.so \
  --out /tmp/BMWS-CIC-READONLY-PREVIEW.zip
```

Additional host regression checks:
```sh
python3 test_launch_passive.py -v
python3 test_package_preview.py -v
sh -n launch-passive.sh
sh -n preview-wrapper.sh
# test_splash also accepts draw-fail and restore-fail
```

No preview ZIP is provided by the normal CI build; target library evidence
and real QNX graphics validation remain required.

## Transaction integration (developer source, not a released USB stick)

The RC1 is specifically an HMI-only 0.2.15/0.2.16 update; it is not a
fresh installation from stock. The dispatcher now supports updating and
normal rollback via the original RC1 payload (no duplicated flash logic).
A developer-only transaction launcher accepts an explicit action and a
separate package marker. No released packager creates that marker and the
read-only package vetoes either write action. Before invoking either write
operation the dispatcher checks compatibility and a live renderer readiness
receipt. This normal rollback is not a stale-stage rescue path.

During the foreground transaction the graphics process may exit or fail;
the transaction is not terminated on display loss. Successful transactions
must include the actual backup, operation-specific result, flash-read-only
and restart-ready markers (or a verified no-change result). The launcher
records the transaction outcome independently of the display result.
`REBOOT_ELIGIBLE=YES` is recorded only when the transaction changed the
payload and display restoration and terminal success have been confirmed.
No reboot command is executed here. The normal CI build remains a preview.

The passive renderer now attaches only vfb[0], the displayable's own color
back buffer; vfb[1] and vfb[2] are alpha/UID, not additional color buffers.
This follows the upstream interactive menu's documented correction. The
surface info ABI offsets are checked at SH4 compile time. The graphics
mock includes misleading alpha/UID values, alternating back buffers and
failure to attach the second buffer. Neither host mocks nor ELF checks
prove the target display API or OEM-warning priority.

## iDrive selection handoff (development only)

The interactive executable now only selects an action. CHECK-only mode has
Close and Compatibility Check. The developer transaction mode also offers
AA update and rollback to 0.2.15, each with a separate confirmation screen
whose default is Cancel. The menu discards old queued knob events when
changing pages. It plans controller ownership before writing, records the
original gates in the temporary journal, and stops on a mode or display
failure rather than taking ownership again.

The launcher requires a successful native exit, `MENU_RESTORED=YES`, a
valid action, and a missing controller journal. Only then does it remove
its guard and invoke the separate passive renderer. Both launchers use
mutually exclusive session guards; unknown restoration preserves the
guard and no subsequent action is started. No reboot is requested.
The ordinary read-only USB packager still contains no interactive
executable and does not invoke this development launcher.

Host checks (the QNX declarations in host-syntax are deliberately dummy
types, prohibited on target, and are **never** linked; this is a C syntax
check, not QNX ABI verification):

```sh
cc -std=c99 test_menu_selection.c -o /tmp/bmws-menu-selection
/tmp/bmws-menu-selection
python3 test_menu_handoff.py -v
cc -std=gnu99 -fsyntax-only -Werror=implicit-function-declaration \
  -Werror=incompatible-pointer-types -DIM_VERSION='"0.1-preview"' \
  -Ihost-syntax -I../../cpl/src/plugin instmenu.c
```

The native iDrive executable still requires the QNX SDK build and target
ownership/graphics validation before exposing write actions on a vehicle.

### SDK-free full-menu link candidate (read-only probe)

`python3 installer/bmws-menu/build_splash.py --menu --out out/bmws-menu-candidate`
builds the full native menu and a separate, deliberately restricted entry point.
The output is **not a USB installer**. The only reachable command is
`abi-probe`, which reads its own /proc address space and enumerates /proc
directory entries; it never opens HmiMain, modifies CIC files, shows graphics
or hands off a selection. All other commands return 2. A successful probe is
not permission to enable the interactive entry point.

The minimal ABI description is independently expressed from the public OpenQNX
layout and command encoding: [procfs](https://github.com/vocho/openqnx/blob/master/trunk/services/system/public/sys/procfs.h)
, [devctl](https://github.com/vocho/openqnx/blob/master/trunk/lib/c/public/devctl.h),
[dirent](https://github.com/vocho/openqnx/blob/master/trunk/lib/c/public/dirent.h),
[mman](https://github.com/vocho/openqnx/blob/master/trunk/lib/c/public/sys/mman.h).
The 48-byte map record, 16-byte debug command and 20-byte directory name offset
are candidate values, not verified SH7785 runtime facts.
The SDK-free variant also omits priority escalation until its ABI is verified.
No SDK headers or target libraries are distributed. The ELF import audit
only validates names; it does not demonstrate that the target exports them.

### Field ABI probe stick

CI now builds `BMWS-CIC-MENU-ABI-PROBE.zip` from the exact full-menu link
candidate and its matching report. Unpack onto an empty FAT32 drive, insert
into the glovebox USB port with the CIC powered on and the vehicle stopped,
wait at least 30 seconds, then retrieve CICBOOT.TXT and BMWSABI.TXT. It does
not install anything, reboot, access HmiMain or claim display ownership.
The launcher stages the executable in flat /tmp, bounds execution time,
preserves existing session guards, and reports a pass only when the process
returns zero and all five explicit probe markers are present. LD_BIND_NOW
is requested, but support on the target is unverified. The native logger
writes directly to the file descriptor, since the SDK-free CRT uses _exit.

Expected markers: DIRENT=PASS, MAPDEBUG=PASS, MAPINFO_MARKER=PASS,
PROCFS_SELF_PROBE=PASS, MENU_DISABLED_UNVERIFIED_ABI, NATIVE_EXIT=0,
PROBE_RESULT=PASS, PROBE_EXIT=0 and WRAPPER_EXIT=0. A pass validates only
the exercised self-procfs operations, not HMI writes, graphics, or actual
target library export closure. No production installer is changed.

#### R2 field feedback: empty CICBOOT.TXT

The first USB test returned an empty CICBOOT.TXT. R2 uses the already
field-tested RC1 mount-discovery, echo, one-shot MMIMODE and immediate
sync pattern instead of assuming printf and a fixed USB path. Child
stdout/stderr is captured in CICBOOT.TXT as well as native diagnostics
in BMWSABI.TXT. The binary is unchanged when repackaging the successful
R1 build; this is a shell startup fix, not evidence that the ABI works.

# BMWS Retrofit CIC – interactive installer (development preview)

**Source only: not a USB release.** The field-tested AA 0.2.16 RC1 and its
existing installer are unchanged. The renderer is not yet compiled or
validated on QNX 6.3.2 SH4. Do not copy this branch to a vehicle.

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
- The preview launcher only permits CHECK: AA install selection produces
  an explicit validation-stage error. It cannot automatically install or reboot.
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

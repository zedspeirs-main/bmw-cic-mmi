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

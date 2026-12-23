# BMW CIC MMI — independent development fork

**Development / alpha — not a stable release.** This fork extends the original native Android Auto and Apple CarPlay plugins for BMW CIC HIGH (QNX 6.3.2 / SH4), without an external MMI box. The focus is BMW E60/E61 LCI CIC HIGH C1A; compatibility with other HmiMain builds must be checked individually.

## What we are developing

| Feature | Development status |
| --- | --- |
| Wired Android Auto | Existing upstream implementation; working baseline, not a guarantee for every CIC |
| Wireless Android Auto | Experimental RTL8821CU radio backend, Bluetooth pairing, Wi-Fi and transport selection |
| Automatic connection | Experimental start/reconnect and wired/wireless handoff |
| Auto-resume | Experimental return after factory HMI interruptions (PDC, reverse, calls, etc.); target validation pending |
| Hungarian UI | Optional native plugin localization; not a BMW firmware language pack |
| Apple CarPlay | Upstream plugin plus experimental localization/shared-radio work |
| USB installer | Versioned alpha installers, diagnostics and rollback paths; hardware testing required |
| SDK-free tooling | Host tests, SH4 build/ABI checks and diagnostic tools; not a replacement for target testing |

The latest source on this branch includes the `installer/alpha27/` generation (0.2.7-alpha). Later separately distributed test packages are not necessarily represented by this Git commit. Neither a source checkout nor a successful host test implies a safe flashable package. Do not install an experimental build without its matching instructions, a verified recovery path, stationary vehicle and stable power.

## Development workflow

- `develop`: integration branch for current development, including experimental changes.
- `main`: reserved for verified stable changes; currently the inherited upstream baseline, not an independent stable release.
- `feature/*`: original feature branches, retained with their history.
- `backup/2026-12-23/*`: immutable-by-convention pre-integration snapshots; do not use for development.

Use pull requests into `develop`; promote to `main` only after review, host/ABI checks and CIC hardware validation. No force pushes or deletion of historical branches.

```bash
git clone --branch develop --recurse-submodules https://github.com/zedspeirs-main/bmw-cic-mmi.git
cd bmw-cic-mmi
```

## Development documentation

- [Wireless Android Auto](docs/wireless-aa.md)
- [Automatic connection](docs/automatic-connection.md)
- [Auto-resume](aa/tools/AUTO-RESUME.md)
- [Hungarian localization](docs/HUNGARIAN.md)
- [Upgrade and recovery](docs/UPGRADE.md)
- [SDK-free build](aa/tools/SDK-FREE.md)
- [Upstream integration review (2026-12-23)](docs/upstream-review-2026-12-23.md)

## Credits and licensing

Independent fork maintained by [zedspeirs-main](https://github.com/zedspeirs-main), based on [wdijahah/bmw-cic-mmi](https://github.com/wdijahah/bmw-cic-mmi). Android Auto originates from [josemalm32/bmw-cic-androidauto](https://github.com/josemalm32/bmw-cic-androidauto). Thanks to the original authors and all contributors; the existing Git history, notices and component licences are retained.

This is a mixed-licence project, not a single GPL-licensed repository. See [NOTICE](NOTICE), [AAPlugin licence](aa/LICENSE.md), [CarPlay GPLv3 licence](cpl/LICENSE), [c64avc licence](com/c64avc/LICENSE) and [Realtek firmware licence](com/wireless/realtek/LICENCE.rtlwifi-firmware.txt). AAPlugin and its covered derivatives are subject to PolyForm Noncommercial 1.0.0; do not assume commercial redistribution is permitted. Third-party terms still apply. BMW, Android Auto and Apple CarPlay are trademarks of their respective owners; this project is unofficial.

---

## Original project documentation

### bmw-cic-mmi: Android Auto and CarPlay for the BMW CIC head unit

Two plugins for the BMW CIC HIGH head unit, each installed by its own USB stick, and the libraries they share.
Each plugin's README says how to build it.

| Path                                  | What                                                    |
| ------------------------------------- | ------------------------------------------------------- |
| [`aa/`](aa/README.md)                 | AAPlugin: Android Auto                                  |
| [`cpl/`](cpl/README.md)               | CPPlugin: Apple CarPlay                                 |
| [`com/c64avc/`](com/c64avc/README.md) | H.264 High-profile decoder blob for the CIC's DM642 DSP |
| `com/wireless/realtek/`               | Realtek's RTL8821CU Wi-Fi and Bluetooth firmware        |

Clone with `--recurse-submodules` (or run `git submodule update --init --recursive` after a plain clone).

## Required CIC coding

Code the CIC (`CIC` / `HU_CIC`, e.g. with NCS Expert on E-series or E-Sys / BimmerCode on F-series):

| Parameter    | Value   | Why                                                                                                  |
| ------------ | ------- | ---------------------------------------------------------------------------------------------------- |
| `REMOTE_HMI` | `aktiv` | Required for HmiMain to load plugins (without it, installed plugins do not appear in Multimedia).    |
| `SVS`        | `aktiv` | Required for voice/call audio and microphone. [Troubleshoot CarPlay](cpl/README.md#troubleshooting). |

Leave `MIC_OVER_MOST` set to match your car's microphone wiring (`aktiv` if the microphone connects through Combox/TCU/ULF over MOST, `nicht_aktiv` if wired directly to the CIC).

Licences are per directory: `aa/LICENSE.md`, `cpl/LICENSE`, `com/c64avc/LICENSE`,
`com/wireless/realtek/LICENCE.rtlwifi-firmware.txt`; `NOTICE` lists the third-party components.

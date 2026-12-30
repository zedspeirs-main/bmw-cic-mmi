# BMWS CIC — independent development fork

**Development / alpha — not a stable release.** This fork extends the original native Android Auto and Apple CarPlay plugins for BMW CIC HIGH (QNX 6.3.2 / SH4), without an external MMI box. The focus is BMW E60/E61 LCI CIC HIGH C1A; compatibility with other HmiMain builds must be checked individually.

## Product and verification status

BMWS CIC is the product name for the BMWS Retrofit project. Android Auto and
Apple CarPlay are separate native CIC multimedia entries, not one renamed
Android Auto plugin. The existing Bluetooth/Wi-Fi identifiers and on-device
paths are deliberately unchanged to preserve installed bonds and rollback.
The repository URL remains unchanged. The exact menu labels are
**Android Auto** and **Apple CarPlay** (including the CarPlay main and
projection page titles). The R4 installer already uses these labels.

| Capability | Verified status |
| --- | --- |
| USB Android Auto | Vehicle-tested baseline |
| Wireless Android Auto with the external Realtek radio | Vehicle-tested, including pairing another phone |
| Automatic AA connection / restart | Experimental; consistent cold-start behavior not yet demonstrated |
| PDC and reverse screen return | Vehicle-tested successfully; HVAC return previously failed, 0.2.17 fix awaits vehicle confirmation |
| Hungarian AA menu | Vehicle-tested |
| Separate Apple CarPlay menu | Both entries confirmed visible on the clean R4 vehicle installation |
| Wired / wireless Apple CarPlay | Upstream protocol source, experimental fork integration and passing host checks; no vehicle-validated BMWS CIC package |
| Automatic platform selection | Passive USB handoff source and tests; wireless co-install uses opt-in preference, not automatic platform recognition |
| Factory CIC / COMBOX audio | AA source-selection policy exists; actual COMBOX A2DP and HFP behavior not verified in the target car |
| Factory BMW Bluetooth replacing USB Bluetooth | Not implemented or verified; the external radio is still used for wireless projection bootstrap |
| Unified USB installer | Clean dual R4 personal test installer: both entries visible, wireless AA verified in vehicle; no general-purpose stable release |

The earlier separately distributed 0.2.17-alpha was an AA HMI-only update over
0.2.16 with the older 0.2.14 radio and runtime. It does not install CPPlugin
or change the menu XML. Both experimental SH4 HMI and CarPlay host regression
workflows passed for commit ceae35e30bd0373ddeef4ccc4a09aea202736a3d.
These checks do not establish native QNX CarPlay loading, complete runtime
builds, or in-car functionality. Do not treat source-only work as an
installable or supported feature. The later R4 personal test package is the
known working dual-menu baseline (wireless AA confirmed; CarPlay projection
not field-confirmed). The matched experimental AA SH4 review pipeline passed
on dc233221; the in-place transaction remains host-tested only. The R4
CarPlay runtime and its full menu description are preserved instead of
substituting the smaller current source XML.

Distribution under BMWS Retrofit must respect the retained component
licences, including the AA component's PolyForm Noncommercial terms; the
product name does not change those terms.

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


# Upstream review — 2026-12-23

Baseline: `9b30279cc6f3ad5b15570e1f88c3a750a18dc057` (fork main).
Development source: `739b4da516f82ad4fed6c150b92c7e269be46f19` (feature/wireless, 41 commits ahead).
Upstream: [wdijahah/bmw-cic-mmi](https://github.com/wdijahah/bmw-cic-mmi), head `0c9c3b160d7c8b5ddc32083ad2b8d2b08844048f`.

The seven upstream commits are reviewed by commit messages and aggregate file comparison, not by runtime validation. None is merged.

| Commit | Scope | Recommended handling |
| --- | --- | --- |
| `8fbff78` | CarPlay DSP clock media resampling | Evaluate separately; check audio latency and discontinuities |
| `7d229f6` | 2026.12.16 release: USB recovery, DSP/audio, startup, wireless tuning, new install menu, metadata and buttons | High-impact integration; port selectively after reviewing radio ownership, installer recovery, HMI and DSP changes |
| `b2821cb` | FAQ and issue guidance | Low-risk documentation; adapt to this fork's alpha status |
| `3a036a2` | CarPlay audio after rapid sleep/wake | Review separately; test wake and native audio routing |
| `21aefa1` | Steering wheel short/long press call handling | Reverted upstream; do not cherry-pick alone |
| `5d8d97e` | Revert of call handling | Keep paired with previous change if integrating history |
| `0c9c3b1` | Issue-report forms, supported builds and log privacy guidance | Adapt forms for this fork; avoid exposing pairing data and private logs |

Aggregate comparison shows 158 changed upstream paths and 14 exact path overlaps with the existing feature/wireless changes. A shared path is a potential conflict, not proof of a Git merge conflict:

- `cpl/src/bt/bt_stack.c`
- `cpl/src/bt/bt_stack.h`
- `cpl/src/cic/cpl_i18n.h`
- `cpl/src/cic/cpl_paths.h`
- `cpl/src/cic/usb_rtl8821cu_qnx.c`
- `cpl/src/net/cp_dhcpd.c`
- `cpl/src/net/cp_net.c`
- `cpl/src/net/cp_net_eth.c`
- `cpl/src/net/cp_net_eth.h`
- `cpl/src/plugin/CPPlugin.cpp`
- `cpl/src/wireless/ap_mlme.c`
- `cpl/src/wireless/ap_mlme.h`
- `cpl/src/wireless/cp_wireless.c`
- `cpl/src/wireless/cp_wireless.h`

## Integration gate

Create a dedicated upstream integration branch from develop; inspect per-commit diffs and trial merge without touching main. Reconcile RTL8821CU, Bluetooth, DHCP and shared radio ownership; preserve the fork's Hungarian UI, AA auto-resume, rollback and compatibility checks. Review the upstream install menu and updated NOTICE/component licences before distributing any resulting build. Run host tests and build/ABI gates, then validate pairing, reconnect, PDC/reverse, call overlays, sleep/wake, audio and rollback on stationary CIC HIGH C1A. No release promotion until the hardware results are documented.

[Upstream comparison](https://github.com/zedspeirs-main/bmw-cic-mmi/compare/9b30279cc6f3ad5b15570e1f88c3a750a18dc057...wdijahah:main)

# BMWS Retrofit CIC – R4 field baseline and dual-auto follow-up

## Vehicle-confirmed on 2026-12-30
User reported that the R4 clean install succeeded on the CIC HIGH C1A,
both Android Auto and CarPlay appear as independent menu entries, and
Android Auto connects over Wi-Fi. No CarPlay end-to-end session, wired AA,
overlay return, or dual automatic arbitration was confirmed for R4.

Baseline source/package revision: 2fea5296b0725805d67e52f2bb54ac0ede3a8737.
The credential-free R4 package SHA-256:
5e54c42ecf539a7a97fb26c101e2f41f496930c63bf180ab76efe4a37ded16f9.

| R4 binary | SHA-256 |
| --- | --- |
| AAPlugin.so | 5d4ba8dae74d34b307ebc93f36f59b6e88db24e01b02ae98c45bbaac21ead002 |
| CPPlugin.so | d61d211e67254e9f5bd4232f722983a7a4cb9a3cf0f27a72275f7bf0a99a5c56 |
| libcicaa.so | 11a37ce29df5e09a25a40422cb7e63c7e04583d74f0e8669183918800c7fbbaa |
| libcicaa.launch214.so | b04d1da139b3360c74f6a9f8669c1440be390f7f5b4f6a912a9244e5e094f8a3 |
| libcicplay.so | c434e8012da4b20ba2e9e799b7e2e5b23a9ce631c81a316dad79090a52847955 |

Keep the field package and clean installer unchanged. Do not copy any
personal package or identity files into Git. R4 uses older runtime DSOs;
the tested menu coexistence does not establish cooperative projection or
radio ownership. Do not enable matched dual-auto on these binaries.

## Matched-backend branch: bounded wireless handoff
- AA wired iPhone yield stays 10 seconds. An AA-issued CP wireless window
  now remains available for up to 35 seconds rather than the previous 10.
  If CP closes the marker during normal cleanup, AA can try admission
  immediately; it still has to acquire the exclusive projection claim.
- CP has 25 seconds of idle discovery after startup. A tentative RFCOMM
  or Wi-Fi STA event grants up to 90 seconds from the first event for
  negotiation, without indefinite renewal by repeated link callbacks.
  Once AirPlay arrives, this bound no longer revokes the session.
- Changing the preferred platform gates late peer callbacks before
  stopping a now-unclaimed listener. Manual Connect and established
  sessions do not use the bounded idle-window expiry.
- These constants are experimental scheduling policy, not hardware
  timings. AA's existing 120-second bootstrap timeout is unchanged:
  its current IPC contract lacks a reliable peer-progress snapshot for
  shortening only the idle portion. Avoid prematurely aborting AA.
- The opt-in requirements remain in place. A matched full runtime build
  and CIC hardware tests are required before enabling this in an installer.

Local host regressions: shared claim (100 simultaneous starts plus cross-
process ownership), shared probe window (wrap, lost window, late callbacks,
bounded tentative peer, established-session protection), AA connection
policy, CP auto transport policy, CP wireless preference. No target binary
was compiled or installed for this follow-up.

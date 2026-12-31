# Restore tested 0.2.14 radio contract and autoconnect

The source on the development branch had fallen behind the 0.2.14-alpha
installer proved in the vehicle. The installer and the shipped NEXT/AAPlugin.so
were inspected, not modified. The new profile preserves these exact paths:

- enable: radio/backend21.on
- paired: radio/ready211.on
- launch: radio/libcicaa.launch214.so
- supervisor/provider: radio/cic_radio_supervisor212, cic_radio_provider212
- bond directory: radio/bonds211
- paired auto preference: radio/autoconnect.off (absence = enabled)
- compatibility opt-in: radio/hmi22.auto (unpaired only)

The pairing helper inside launch214 is cic_radio_pair_ui213. Existing bonds
are not erased, copied from an older store, or migrated by HMI. Pairing is
available on the original six-button menu even with an existing bond. The
backend alone manages successful bond replacement. Do not mix the profile
with earlier launch27/provider27 binaries. Missing components on a provisioned
wireless installation fail closed instead of silently selecting a legacy
backend, unless USB-only was explicitly selected.

First automatic HMI job can be queued 2 s after initialization, as in the
0.2.14 release rather than the old branch's 10 s. Accepted requests are spaced
by 2 s; unavailable/rejected executor checks are spaced by at least 250 ms.
The HMI rechecks preference, pairing, active session, previous display
ownership and explicit Disconnect before starting. The explicit automatic-off
marker remains authoritative for new auto sessions; a pending transport
handoff may complete an already requested session. The wired legacy profile
retains opt-in. Video demand is evaluated every 200 ms, independent of the
one-second UI status update and the existing native player teardown checks.

The shipped backend does not export cicaa_session_evidence. It exports
cicaa_transport_state, and the shipped HMI status_show has an indexed branch
table for states 1..5. Its string targets verify 1=Connecting USB, 2=Connecting
wireless, 3=Connected USB, 4=Connected wireless, 5=Selecting connection. The
compatibility adapter displays these values only for launch214. Unknown
values fall back to the original status. When a future backend exports session
evidence, that takes precedence. Connected transport is not proof of
video or sound. Normal wireless bootstrap failures are shortened on-screen;
the diagnostics.on marker retains detailed status. Log file settings remain
independent.

Verification: 128 preference/admission combinations, scheduler rejection and
clock wrap, release paths and status mapping; previous native overlay and
audio interruption tests; 32-bit C++98 syntax checks of both legacy and
experimental compatibility builds with local path stubs. The actual radio
binaries are not rebuilt or changed here. No QNX cross-build or vehicle test
has been performed; later packaging must retain the tested launch214 radio
set and six-button XML. Heating/warnings still need native HMI event evidence.

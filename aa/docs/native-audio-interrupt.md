# Native CIC audio interruption guard

Android Auto keeps its transport alive during a native display interruption.
The HMI side now also observes the CIC interruption routing table (IRT) using
the same symbol/ELF resolver as the CarPlay HMI implementation. It verifies
the connection table vptr and property validity, extracts bounded IRT IDs from
the runtime firmware, and compares them with the current live connection IDs.
No telephone-specific connection ID is assumed. The mute ID and AA's own
requested speech connection are excluded. This is read-only detection;
unsupported firmware/symbol layouts retain the existing focus/PDC handling.

A confirmed foreign interruption suppresses AA microphone capture and its
speech-route requests. When releasing speech, AA must not request C4 over a
foreign interruption. An already visible screen may remain visible if the
interrupt is audio-only. Initial or returning display requests wait for the
interrupt to clear. A positive native focus/visibility return received while
audio is blocked is remembered; a new focus loss, native takeover, or explicit
disconnect invalidates it. The guard requires 500 ms of confirmed absence;
an invalid/unknown sample cannot clear an active guard. No timeout alone
reopens a previously interrupted screen. Existing verified PDC return logic
continues to operate.

Limitations: IRT membership is not proof of an actual phone call or a display
overlay. An OEM use of the same speech connection ID while AA requests it is
not distinguishable by this table alone. Firmware lacking IRT symbols cannot
use this observer. No change to OEM/Combox pairing, audio source selection,
or the factory call system is made. Actual E60/E61 C1A tests are still needed
for native calls, heated-seat popups and warning overlays, including whether
CIC supplies positive focus/visibility events after closing each one.

Host verification:
- `aa/tests/run_audio_interrupt_resume_tests.sh`: bounds, exclusion, unknown
  samples, debounce, wrap, focus/visibility, PDC overlap and disconnect.
- `aa/tests/run_native_overlay_resume_tests.sh`: existing PDC policy.
- 32-bit GNU C++98 syntax validation of AAPlugin.cpp with path stubs.
  Not a QNX SH4 build or installer validation.

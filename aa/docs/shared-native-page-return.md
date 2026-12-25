# Native page return: AA and CarPlay

The existing CarPlay HmiMain camera-guard table supplies the read-only app
manager addresses for the five firmware profiles already supported by AA
(E60 LCI, E9x, E9x C16A, F10 and F30). AA checks its existing firmware
fingerprints, the exported app-manager vtable and the actual instance vptr
before reading the active app word. No additional HmiMain build is enabled.

Known parking applications 11--13 still take priority. After a confirmed
parking takeover, an independently busy layer26 counter delays the return
until the native layer has cleared. AA does not use this counter while its
own layer is held, because that would confuse its own video with the native
screen. Unknown/invalid readings cannot confirm a native return. The
existing same-application plus debounce rule still applies; no arbitrary
application IDs are classified as telephone, heating or check-control.

The common projection-page evidence header defines valid bool events and
genuine TerminalUI button presses. The CarPlay HMI now treats focus and
visibility as separate explicit events rather than treating an unknown
focus callback as a toggle. A positive event during asynchronous teardown
can restore display intent; a hidden page blocks focus/key-based return.
Explicit Disconnect clears intent, and late page or camera events cannot
bring back the disconnected session. RGB/menu reassertion waits for
current display intent. The camera guard does not reopen on an unknown
application reading.

CarPlay's poll-thread request latch now advances only for accepted HMI
commands. Start/hide/show requests rejected by a pending stop remain
retryable. A hidden route which closes during a requested return can be
started afresh, but confirmed foreground failures are not retried blindly.
The HMI show serial acknowledges an accepted show or an already-visible
no-op, not actual physical video delivery. Existing CarPlay background
audio ownership and radio transport logic remain in place.

Verification: host tests for explicit/malformed events, repeated focus,
hidden-to-visible, fast return, rejected jobs, pending stop, Disconnect,
recovery from closed hidden route and native layer still busy after the
parking app switches away. AA existing auto-connect and audio interruption
tests pass. Both HMI translation units pass 32-bit GNU C++98 syntax checks
with existing local headers; not a QNX target build. Seat heating, Check
Control and OEM phone call behavior still require actual HMI events from
the vehicle. No timer should force projection over a warning.

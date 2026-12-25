# Android Auto native-overlay resume (development)

The existing AA focus/visibility callbacks remain in place. The
B1107-501-1121A E60 LCI profile additionally observes the current native
application using the sibling CarPlay camera guard's application-manager
address, vtable identity and parking IDs 11–13. The existing firmware
profile signatures must match; a mismatched runtime vtable is unknown.
No CAN messages are sent, no application IDs are guessed for calls,
climate, heated seats or Check Control, and no new firmware hooks are
written. Those overlays still rely on the existing positive TerminalUI
focus/visibility events.

While the verified parking view is active, AA suspends display demand,
restores only its previously hidden menu alpha if ownership can be
checked, and does not issue a replacement layer list. The existing
ownership-checked native teardown is used; transport stays connected.
The observer continues on the HMI executor after the display closes.
A forced return requires the original application to be observed for at
least 500 ms after leaving the parking view. Unknown readings restart
the confirmation interval. A different application, stale projection
intent, or Disconnect does not trigger a forced return. An initial
Connect that was waiting for parking to finish can still proceed once
the native view is gone. If the preceding native close timed out,
one normal ownership-checked close retry is allowed on a confirmed
return, not a forced video-route takeover.

Run the host policy test:

    sh aa/tests/run_native_overlay_resume_tests.sh

The observer is specific to the verified E60 profile in source; the
target's actual HmiMain identity and runtime behavior still require
validation on a stationary vehicle. Other profiles retain their
existing event-only behavior. PDC visibility, native route release,
audio restoration and first session reconnect have not been verified
on QNX by this change. A route that cannot be released safely may
require a CIC restart rather than an automatic resume. The source is
not a rebuild of the deployed AA 0.2.14 binary.


## Field report: 0.2.16 (E61 CIC HIGH)
Wireless pairing/connection, manual PDC and reverse-to-AA return
were confirmed in the vehicle. HVAC temperature adjustment does
not return the picture. Seat heating, ventilation and full-screen
Check Control were not tested.

The next policy revision accepts an explicit TerminalUI visibility=1
after an armed focus interruption even if no earlier visibility=0
arrived. Previously this sequence discarded valid return evidence.
Parking, native audio ownership, Disconnect and unknown events retain
their guards. Normal duplicate visible notifications cannot start a
second display. This is a fix for a demonstrable callback ordering
defect, not evidence that HVAC emits this sequence on the target.
No automatic timeout or guessed HVAC/Check Control app ID is added.

# Matched native wireless discovery (experimental)
 
The AA and CarPlay native session workers share the existing exclusive
projection claim. An AA background wireless bootstrap timeout, followed by
complete transport cleanup, may publish a RAM-only discovery window while
holding that claim. AA defers its own automatic admission for the existing
10-second other-platform hold. CarPlay can acquire the exclusive claim during
that gap; it has a 25-second idle window after wireless initialization.
An RFCOMM peer, authorized WLAN station or actual phone session prevents idle
expiry. No live projection is preempted. A late RFCOMM stream is rejected after
expiry. The holder removes the scheduling marker before releasing the claim.
Manual AA can compete for admission but cannot steal an existing claim.
Explicit CarPlay wireless disconnect suppresses subsequent automatic wireless
starts until explicit Connect or re-enabling auto-start.
 
The window is a scheduling hint, not phone OS detection. The existing AA
bootstrap timeout (120 seconds) is unchanged, so this is not a fast startup
solution yet. Inconsistent or missing configuration retains normal AA-first
policy. The opt-in capability marker `dual_auto.on` must only be provisioned by
a future installer after validating both matched native implementations,
existing AA radio readiness, and trusted local settings; **0.3.0-alpha does not
enable this feature**. Existing standalone and explicitly preferred CarPlay
modes are retained.
 
Host unit tests exercise the shared scheduling rules, exclusive claims and
configuration validation. Native QNX SH4LE cross-build and hardware validation
are required before release: Android alone, iPhone alone, both phones,
manual disconnect/reconnect, no phone, late phone arrival, adapter removal,
wired priority, and recovery after restart. Verify single radio ownership and
uninterrupted active projection. This change does not implement MFi identity,
COMBOX Bluetooth routing, or new Apple authentication.

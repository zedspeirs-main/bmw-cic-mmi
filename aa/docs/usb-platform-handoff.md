# Experimental passive USB platform admission

The AA and CarPlay USB inventory use the same known iPhone identifiers
(05ac:12a8 and 05ac:12ac); AA retains its existing AOA and candidate
classification. USB identifiers are hints, not authenticated platform identity.

Only a background AA request in Auto mode with the new optional backend API
can defer to the CarPlay watcher. A known iPhone with no Android candidate
defers initial admission; during pending radio bootstrap two qualifying
observations at least 500 ms apart can cancel that bootstrap. Cleanup must
complete before the shared projection claim is released. AA background
admission waits ten seconds before retrying. This is a bounded opportunity for
the existing CarPlay watcher, not a command to launch CarPlay.

Manual new connections, explicitly selected transport modes and existing AA
sessions do not yield because an iPhone is detected. If both phone categories
are present or the inventory is unknown, the existing AA policy is retained.
Legacy backend exports continue to work. A background probe with the matched
new API defers HMI media preparation until AA session evidence and video
configuration are available.

Limitations: a new phone inserted during legacy USB discovery is not handled
by this handoff. No wireless platform discovery or automatic wireless
CarPlay admission is implemented here. The optional AA API requires a
matching rebuilt native backend, HMI and cooperative CarPlay backend; the
existing deployed alpha is not replaced by this change. Host regression and
SH4 HMI link-only checks cannot validate runtime behavior on QNX. Test with
both phones, explicit disconnect, restarts, audio and native overlay return
before producing a field installer.

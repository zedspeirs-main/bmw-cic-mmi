# BMWS long-session performance – experimental
Target: CIC HIGH C1A (QNX 6.3.2 SH4). Keep the vehicle-tested clean dual R4
package unchanged until matched SH4 ABI review and target verification.

* RHMI GPS is a latest-value mailbox, not an iDrive event backlog. Only the
  newest valid fix is delivered. A local age over 2.5 seconds or reversed
  monotonic clock discards it. Local age calculations remain 64-bit.
* Existing gps.txt=off behavior is retained. The wire timestamp remains
  32-bit with the same clock basis, now using capture time; do not assume
  the receiver's rollover handling is fixed. Missing speed/bearing and
  the fixed accuracy are separate protocol research topics.
* Video status notification is deduplicated by actual 60-frame progress,
  not every message at an unchanged divisible frame count.
* With existing logging enabled, BMWS PERF appears at most once per 10s
  while projection is running. It reports interval frames, maximum
  session-loop gap (ms), cumulative GPS replacement/expiry/invalid counters.
  These are not CPU percentages, radio retransmissions or audio underruns.
  No coordinates in the new GPS logs. The age threshold is provisional.
* Tests cover latest-value replacement, stale/time reversal, coordinate
  bounds, local rollover and status deduplication.

Upstream references: josemalm32/bmw-cic-androidauto issues 65, 194, 226;
1.1.3 and 1.1.4-rc2 releases. Their DSP and SH4 crypto improvements need
separate matched port review; not claimed here. Never copy a foreign plugin
on top of the currently working dual-menu install.

Thermal: CIC HIGH internal blower, not CCC. No validated CPU temperature
or fan-control interface on this firmware has been identified. Do not write
hardware registers, alter CPU clocks, or bypass stock MOST protections.
QNX pidin times/ttimes can provide cumulative CPU time on the target.
Frame rate, loop gap and CPU load are not temperature substitutes.
A thermal policy needs validated sensor units, limits and failure handling;
until then no automatic thermal throttling or fan override.

Host regression only, no vehicle test or release claim.

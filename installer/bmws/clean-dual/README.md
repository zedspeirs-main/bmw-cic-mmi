# BMWS Retrofit CIC -- Clean Dual R4 test candidate
R3/R4 resolve Android Auto and CarPlay identity pairs independently, rather than
requiring both from a single FULL REMOVE archive. USB pairs take precedence:
AAHU.CRT + AAHU.KEY at USB root; MFI/certificate.p7b + MFI/identity.pk8.
Otherwise search completed FULL REMOVE R1 archives in reverse numeric order
per platform (or the explicit BACKUP.TXT index). An incomplete USB pair fails
closed. If both pairs are supplied, no prior installation is needed.
Existing flash registrations still require FULL REMOVE and a clean reboot;
HDD residual directories are privately archived only after successful preflight.
The public package generator never includes credentials. Private device
credentials must not be published in Git or a shared release.

Tests use synthetic credential fixtures, and mock QNX/DSP execution. Actual
vehicle verification is still pending. AA 0.2.16 RC1 binary and CP SH4 candidate
are unchanged from R2. C1A DSP 2363004 only. Auto-connect remains manual.

R4 uses QNX df -k PATH (with legacy df PATH and full-list fallback),
accepts the backing filesystem name and logs both the queried path and actual
mount/device. Full listings require the deepest matching ancestor. Rejects
unknown capacity, flash/USB backing, and free space below the existing limits.
34 mock tests cover direct and aliased mounts, parent mounts, older df syntax,
missing/malformed rows and actual low space. No payload binary changes.

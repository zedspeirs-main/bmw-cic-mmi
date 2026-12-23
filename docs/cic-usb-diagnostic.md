# CIC USB diagnostic (stage 1, inventory only)

No FTP/SSH/Telnet is required for this stage. Reuse the existing AA USB
`copie_scr.sh` trigger and encoding; no AAP payload or certificate is needed.
The original reference 1.1.2 encoded installer was successfully decoded
with the same encoder (first line `#!/bin/ksh`).

```sh
python3 tools/build_cic_usb_diagnostic.py --out /tmp/CIC-MMI-Diagnostic-1.0.zip
python3 -m unittest discover -s tools -p test_cic_usb_diagnostic.py
```

Unpack to the root of a separate FAT32 stick, then use the same insertion /
manual restart procedure that worked for the installed wired AA. The upstream
README and script comment disagree about the exact USB insertion timing;
try with CIC fully started first, then a manual CIC restart with the stick
inserted if there is no report. Do not mix it with an AA installer stick.

The encoded script writes only to `/fs/usb0/CICDIAG/`, not to CIC persistent
storage, never remounts or reboots the CIC, and launches no new target binary.
It lists metadata, copies only a strict allowlist of known library files and
installed AA binaries, checks each copy with POSIX cksum and records its
original path. It does not collect keys, certificates, logs or unrelated
personal files. Copies are private diagnostic inputs; do not commit them to
GitHub. A separate lock and completion marker prevent repeated execution.
A missing file is reported; a failed/oversized copy causes a partial report
and no completion marker. The returned folder is valuable even if partial.

Host regression: four tests passed on the actual decoded script using
isolated fixture source and USB roots: success/private allowlist, completion
guard, invalid marker, partial-copy failure/retry, and oversized file refusal
(the first test covers two behaviors). ZIP integrity and encoder round-trip
also passed. No physical CIC has run it.

Return the entire `CICDIAG` folder zipped privately. Inspect the returned
libc provider and dependency closure with `tools/check_cic_imports.py` before
creating stage 2, which will run the separate SH4 diagnostic executable only
after review. Stage 1 is intentionally shell-only; no claim of target ABI
validation or deployable full software.

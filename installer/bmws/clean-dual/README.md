# BMWS Retrofit CIC -- Clean Dual R1 test candidate
Build from exact AA RC1 ZIP, exact CP R4 runtime ZIP (no credentials),
and successful run 52619966513 artifact 18187655035. All three SHA-256 values
are pinned in package.py. The new CP shim is statically checked, NOT validated
on CIC; this is a vehicle test candidate, not a release.

```sh
python3 package.py /path/to/RC1.zip /path/to/R4.zip /path/to/cp-native-sh4.zip candidate.zip
BMWS_CLEAN_TEST_ZIP="$PWD/candidate.zip" python3 -m unittest -v test_install
```

The installer requires a clean HMI, stock C1A DSP, adequate free space, and a
completed FULL REMOVE R1 archive containing the user's own AA/CP identity
files on the same CIC. No credentials are embedded or exported. It chooses the
newest complete archive (BACKUP.TXT=AUTO); an explicitly chosen archive index
can be used instead after preparing the USB. A new random seed must be prepared
on the host for each installation. PREPARE verifies the original extracted
payload before writing the 32-byte seed. All phone state is intentionally fresh.
AA uses the unmodified RC1 binary; only the two display labels in its XML change
to Android Auto. CP uses its own new flash descriptor with connector 137.

Both applications start in manual mode. Do not start simultaneous projection
sessions; exclusive runtime ownership across these two versions is not yet
verified. No OEM flash files or factory DSP image are replaced. Both patched
DSP images are made locally on HDD, as in the original upstream installers.
Flash plugin manifests are published last and rollback archives new HDD data
on ordinary errors; this is not power-loss atomic. A power interruption during
flash changes may require the existing FULL REMOVE tool and a clean reboot.
The hook consumes INSTALL once and requests one reboot only on success.

The host regression suite mocks QNX commands and DSP executables. It proves
script control flow and rollback, not hardware behavior, actual DSP execution,
credential validity, or dual menu visibility. The actual generated USB package
is not a replacement for the verified RC1 release.

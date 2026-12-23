# BMW CIC MMI 0.1.0-alpha (HMI-only field candidate)

This is the first actual custom HMI candidate, not a full native replacement.
The installed reference 1.1.1 libcicaa, cicaalive and dspload were matched
byte-for-byte against the public 1.1.1 archive using the owner's private ABI
dump. The original flash AAPlugin.so and XML/manifest have not been compared
on the vehicle yet: the USB preflight does this before any write. The target
CIC must also have no alternative HMI XML installation. Do not mix packages.

The candidate reuses the known working wired transport, audio/video/DSP and
certificate. New HMI code forces Hungarian for this build; the optional wide
text API is looked up dynamically, with the older Latin-1 fallback. The XML
menu title is BMW CIC MMI. Resume is based on actual focus/visibility events,
not a timer that could reopen video over the reverse camera. No Wi-Fi
driver, wireless AA, CarPlay or protocol replacement is present.

Build (Linux host with GNU SH4 cross compiler):
```sh
unzip -p AAPlugin-1.1.1-usb.zip AAP/AAPlugin.so > /tmp/AAPlugin-reference111.so
python3 aa/tools/build_sdk_free.py --experimental --alpha-hungarian \
  --cxx sh4-linux-gnu-g++-14 --reference /tmp/AAPlugin-reference111.so \
  --out /tmp/alpha-hmi
python3 installer/alpha/build_alpha.py --baseline AAPlugin-1.1.1-usb.zip \
  --candidate /tmp/alpha-hmi/AAPlugin.experimental.so \
  --out BMW-CIC-MMI-0.1.0-alpha.zip
python3 installer/alpha/test_alpha.py
```

Actual compiler: Debian GCC SH4 14.2.0, binutils 2.44. The final candidate
SHA-256 is d97831b20e01de594770f5129d90c18c0dab1e3dd29b12a12e0bb6a47ea92228.
No new static imports/tags/relocation types relative to 1.1.1; all 25 C
imports are present in the actual target libc. ELF flags differ (SH3 vs
SH4); C++ runtime/HmiMain ABI and native vehicle events remain unverified.
The package includes the original upstream noncommercial license and
notices, no certificates/keys or private target dumps.

The package defaults to CHECK (read-only). INSTALL requires explicit
selection, working independent recovery, stationary vehicle and stable
power. The installer uses a fixed whitelist, checks exact installed
baseline, copies the previous HMI to USB and validates, stages both
new files before rename, checks copy/rename results, attempts rollback on
commit failure, remounts read-only and never automatically reboots. A
ROLLBACK request with valid USB backups restores baseline. Abrupt power
loss or a non-bootable HMI may require independent recovery; USB rollback
is not guaranteed if the script trigger cannot run.

Host mocked installer tests cover CHECK, install/rollback, mismatch,
alternate HMI refusal, partial commit failure, and interrupted missing
file recovery. All are filesystem simulations, not vehicle validation.

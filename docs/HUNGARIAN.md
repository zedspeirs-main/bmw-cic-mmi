# Hungarian plugin UI (experimental)

The Android Auto UI has 82 Hungarian translation entries and a localized
stage prefix. CarPlay has 91 status translations and 13 menu/settings words.
All previous language columns and known CIC language numbers are unchanged.

The actual Hungarian `mmi.language` value on CIC HIGH C1A is not confirmed.
Rather than assigning a guessed firmware number, both plugins support a
read-only, opt-in marker file. The menu language can be Hungarian even when
the factory CIC is set to German or English.

After a compatible complete build has been installed, create the empty marker
files at these locations on the CIC:

- Android Auto: `/mnt/hbdebug/aap/language.hu`
- CarPlay: `/mnt/hbdebug/cpl/language.hu`

Reopen the respective menu or reconnect. Removing the marker restores the
normal CIC language selection. The plugins do not write these markers
themselves, and the USB installers do not yet manage them. Existing
installations without these changes will not recognize the markers.

The translation uses the existing UTF-8/UTF-16 UI code. When the Android Auto
wide-string API is missing, its Latin-1 fallback transliterates Hungarian
double-acute letters (ő/ű). CarPlay retains English if the wide-string API is
missing. The CarPlay shim passes a private negative override value to the
newly built matching HDD library; it is **not** a real BMW language ID. Both
CarPlay components must be updated together. Pre-library failure/status
messages in the NOR shim may still be English, as with other languages.

Phone-rendered Android Auto and CarPlay screens still follow the phone's
language; this change localizes the native CIC plugin menus and their own
status text. It does not modify BMW's factory language packs.

## Host tests

```sh
g++ -std=c++98 -Wall -Wextra -pedantic tests/test_hungarian.cpp -o /tmp/test-hungarian
/tmp/test-hungarian
```

The test checks all translation columns, all CarPlay word separators and
format placeholders, old language mapping, forced Hungarian, missing wide
API fallback and restoration of the system language. AAPlugin cross-build
and public 1.1.2 static ABI comparison passed; CPPlugin.cpp compiled to a
32-bit little-endian SH4 object. The CarPlay runtime library has not been
built, linked or validated on CIC. NOR capacity, glyphs (especially ő/ű),
menu label clipping and raw C1A language updates need stationary device tests.

This is not a deployable release. Use the existing SDK-free and auto-resume
drafts as its base and validate the actual hardware, recovery and ABI first.

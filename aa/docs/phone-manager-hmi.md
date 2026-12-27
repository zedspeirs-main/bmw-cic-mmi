# BMWS CIC: matched Android Auto phone-manager profile

Source and host regression profile, not a deployable release yet. No changes
to the existing six-row 0.2.x XML or previously installed binaries.

Android Auto > Mentett telefonok (Saved phones):
- Pair phone: adds or refreshes one authenticated Bluetooth bond. Up to eight.
- The numbered address row cycles saved phones; * denotes explicit selection.
- Use this phone: remember a particular saved phone for subsequent connection.
- Automatic phone selection: clear explicit preference, allow any saved phone.
- Forget this phone: press twice within ten seconds, exact displayed address
  only. Switch to automatic or another phone before forgetting the selected one.
- Back: return to Android Auto; select Connect after an explicit change.

Current labels use Bluetooth addresses, not friendly names. Logging as a
main-page option is replaced only in the new experimental profile. Pairing can
stop an existing AA session using the existing controlled teardown; all other
management operations require an idle radio and must not force release a lock.
The saved-phone store is shared with the matched AA provider, not CarPlay.
No pairing keys are exported to the HMI. A manual selection/removal suppresses
automatic connection for the remainder of that idle session until Connect.

Build the plugin with `aa/tools/build_sdk_free.py --experimental --alpha-hungarian
--auto-transport --compat-hmi --phone-manager --out NEW_DIR`.
Build the backend with `tools/build_aa_backend_sh4.py --phone-manager` plus its
existing audited field library inputs. The target files must be staged as one
matched set, not mixed with any old installer:
- new AAPlugin.so and AAPlugin.xml
- radio/libcicaa.launch31.so (both versioned phone-management symbols required)
- radio/cic_radio_provider31
- radio/cic_radio_supervisor31
- radio/cic_radio_pair_ui31 (requires --hmi and multi-phone enrollment)
- preserve radio/bonds211, owner.lock, firmware and existing ready/auto markers.

The new HMI and backend flags deliberately do not change defaults. Host tests
exercise the real store ABI, exact selection, lock exclusion, removal, empty
store, paired helper paths and XML references. SH4 HMI CI does not establish
target runtime compatibility; target-native backend/provider/helper audit,
installer transaction/rollback and in-car HMI validation remain required.
The HMI's small synchronized storage operations have not been latency-tested
on CIC. No changes to native vehicle safety displays or CarPlay connection policy.

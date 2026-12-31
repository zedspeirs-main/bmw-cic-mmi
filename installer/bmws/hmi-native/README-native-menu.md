# BMWS Retrofit CIC: dual HMI menu investigation (2026-12-29)

**Experimental source only. No target binary and no installer.**

Field evidence from the E61 running QNX 6.3.2 SHLE, AA 0.2.16 and CP 2026.12.19-pr2:

- Both AAPlugin.so and CPPlugin.so are mapped in the same HmiMain process. AA reached HMI_INIT_DONE; CP reported deferred menu load. Neither proves both entries are visible.
- Both descriptors declare Multimedia. The action/model/state/event IDs are different (property 26 is a schema property). AA connector 124 collides with factory A4AApp; the vehicle-tested AA baseline was 0. CP connector is 137. Revert the R2 connector experiment before a candidate test; do not modify A4AApp.
- CP uses an HDD descriptor and intercepts native start/activate, whereas the known-good AA descriptor is on flash. Upstream pr2 explicitly delays real start until activation, or retries later. Native lifecycle is a distinct, testable hypothesis; root cause is not established.
- CFW.so and runtime.so were also mapped. Their involvement is unknown; do not remove or edit them without separate evidence and authorization. The probe did not retrieve HmiMain or slog; framework libraries alone cannot show the live registered menu collection.

The candidate generator accepts only exact upstream source blobs from tag 2026.12.19-pr2. It routes the native lifecycle calls in their normal order, removes the worker retry, and points CP DescFile at a flash-resident descriptor. It preserves CP connector 137 and the exact upstream XML. Native return values are recorded but are not proof of visibility. This is a staged source change, not a change to the installed AA or CP binaries. The upstream per-instance vtable wrapper is still used for observability.

## Host checks

Use a pristine upstream checkout at tag 2026.12.19-pr2:

```
python native_menu_candidate.py /path/to/pr2 /tmp/bmws-native-candidate
BMWS_PR2_SOURCE=/path/to/pr2 python -m unittest -v test_native_menu_candidate.py
```

The host harness checks real start/activate calls and failure propagation, source identity, manifest path, and absence of the late worker call. It does NOT run the full CP plugin or BMW HMI.

## Release gate (not yet passed)

- Build exact pr2 SHLE shim with target ABI; independently check imports and exports. Keep paired pr2 runtime and all phone state unchanged.
- Test HMI startup using matching firmware. Flash descriptor copy and manifest/shim update must be transactional with rollback. Revert AA ID to vehicle-proven 0; never modify the factory A4AApp or CFW.
- Preserve the installed AA 0.2.16 backend, DSP images, credentials, and bonds. Both projection auto-open paths are paused during the install and remain manual for the coexistence test.
- Verify visually that both menus appear after cold boot; test manual wired and wireless sessions separately, PDC priority and restore, then alternate sessions without reboot. Only after these checks is a dual release eligible.
- The existing AA-only recovery is the fallback; it must not be presented as a dual release.

Reference: upstream CPPlugin.cpp and CPPlugin.manifest at tag 2026.12.19-pr2; upstream coexistence notes in cpl/README.md. No vehicle firmware, keys or binary dumps are included here.

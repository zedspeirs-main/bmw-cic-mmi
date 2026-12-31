# Clean-install Android Auto payload (RC1)

The vehicle-verified 0.2.16 RC1 archive is an incremental updater and requires a previous install, so it cannot be used directly after BMWS FULL REMOVE. This folder contains a host-only payload staging utility. It checks the ZIP SHA-256 and each selected file against the RC1 archive manifest, preserving the original plugin, descriptor, runtime, radio executables and licenses without repackaging old installer logic.

```sh
python3 stage_rc1.py /path/to/BMWS-CIC-AA-0.2.16-RC1.zip fresh-aa-staging
BMWS_RC1_ZIP=/path/to/BMWS-CIC-AA-0.2.16-RC1.zip python3 -m unittest -v
```

The stage intentionally contains no hook script, credentials, DSP image, saved phones, old entropy, pair-ready marker or auto-enable settings. The legacy `pair21.sh` helper points to older executable/bond names; it is not used in 0.2.16 HMI pairing. The exact RC1 descriptor is retained to avoid introducing another untested menu change. Final installer work remains: target DSP patch, private on-CIC credential import, fresh entropy, transactional flash staging, combined HMI and radio ownership checks. **Do not copy this staging directory to a CIC or treat it as a release.**

# CIC source and Android Auto audio

The existing `aaaudio.on` setting selects the media route at the next AA
protocol session, not on every HMI page opening. This keeps compatibility with
the working 0.2.14 radio and its original marker file.

- **Hang: gyári CIC** retains the selected BMW audio source after AA video
  initialization. With a Combox configured for A2DP, BMW Bluetooth Audio can
  be selected by the driver. On a car without A2DP, this is not a Bluetooth
  media implementation. The factory HFP connection remains separate.
- **Hang: Android Auto** keeps the C4 projection audio route, regardless of
  whether the protocol uses USB or wireless.
- A successful change ends the current AA session if active; the usual
  autoconnect policy applies. A failed marker write does not deliberately
  disconnect the phone. The active C4 policy is not changed mid-session.
- Manual Connect while an observed native audio interruption is active
  records display demand without overriding the interruption. The stable
  clear interval allows the pending display request to proceed.

No new MOST routing, Combox coding or Bluetooth profiles are introduced.
The inherited native video start sequence temporarily requests C4 even in
CIC-source mode; removing that request requires hardware verification.
Neither the checked interruption table nor the chosen setting proves that
a Bluetooth call or A2DP stream actually owns the audio path.

## Cross-build gate

The experimental GitHub Actions workflow compiles the HMI using the existing
SDK-free script and runs the host tests. It deliberately publishes only the
experimental HMI and ABI report as a short-lived workflow artifact, not a
release or USB installation package. It does not rebuild the 0.2.14 wireless
backend. A successful build is not target-loader or vehicle validation.

For a local equivalent run on Debian with the cross compiler installed:

```sh
python3 aa/tools/build_sdk_free.py --experimental --alpha-hungarian --auto-transport --compat-hmi
```

Compare the resulting ELF to the field-tested HMI using `--reference` before
considering any target deployment. The installer and matching backend must
also be validated; no unchanged older binary should be advertised as new.

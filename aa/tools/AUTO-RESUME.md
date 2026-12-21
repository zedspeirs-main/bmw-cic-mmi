# Android Auto display resume (experimental)

The AA session remains running when the TerminalUI is interrupted. The display
route is released using the existing native teardown and reopened only when
the still-connected phone wants projection and the page is returned to AA.
No new firmware addresses or vehicle-bus signals are introduced.

The existing code assumed that any focus event while video was showing meant
loss, and any event while hidden meant gain. This also discarded some restart
requests: the poll thread set its request latch even if the native worker
rejected a start while closing.

This change uses the Map events already documented by the sibling CarPlay
implementation (CPPlugin.cpp and cpl_hmi.cpp): focus event 1, bool parameter 4;
visibility event 11, bool parameter 23. Visibility can cover transitions
where HmiMain does not send focus. Unknown notifications are logged and
ignored; a real key on TerminalUI can resume only if the page is not known
hidden. Repeated notifications do not toggle demand. Explicit Disconnect
cancels the resume state. When stopped for an interruption, the background
stop must not reopen the AA menu if focus returned during teardown. The
existing geometry/menu reassertion is suspended while AA is not desired or
is stopping. A rejected start is retried by the poller instead of being
permanently marked requested. Explicit Connect can retry a failed start once
the old worker has stopped.

## Host regression and SDK-free build

```sh
g++ -std=c++98 -Wall -Wextra -pedantic aa/tools/test_aa_resume.cpp -o /tmp/test-aa-resume
/tmp/test-aa-resume
python3 -m unittest discover -s aa/tools -p test_sdk_free.py
python3 aa/tools/build_sdk_free.py --experimental --reference /tmp/AAPlugin-reference.so
```

Seven C++98 scenarios test duplicate/unknown focus events, visibility without
focus, hidden-page protection, explicit disconnect and key fallback, rapid
leave/return with a rejected start, rejected stop/no projection, and manual
retry. The SH4 static reference gate also passes with the public 1.1.2 plugin.
Neither test executes the CIC native UI or verifies real vehicle events.

## Stationary device validation (not yet run)

Use a known recovery path, the exact firmware/working plugin, and enable AA
logging. Check the original behavior first and preserve the original files.
After a compatible test binary exists, validate these with the car stationary:

- Native PDC/reverse camera appears immediately and stays visible for the
  whole interruption; AA returns without a button only after the AA page is
  shown again. Test both a short and long interruption.
- Climate overlay and incoming/ended calls: native controls always have
  priority, AA resumes only after actual focus/visibility return.
- MENU stays in the factory UI until explicitly returning to AA.
- Manual Disconnect and phone projection exit never automatically bring back
  AA during the same session.
- Rapid return while video is closing does not lose the start request or
  start duplicate video workers.
- Record focus/visibility events and display ON/OFF in plugin.log.

These HMI notifications are based on the sibling CarPlay source, not a capture
from the owner's CIC HIGH C1A. Some firmware or overlays may not emit usable
events; in that case this version deliberately avoids a blind timed reopen.
The existing experimental SDK-free loader/ABI limitations still apply.
No USB installer or device-ready binary is generated.

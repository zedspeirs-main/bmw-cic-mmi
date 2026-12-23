# 0.1.1-alpha HMI update

0.1.0-alpha field feedback (E61 CIC HIGH C1A): Hungarian menu, wired AA,
audio and apps work. Both intermittent automatic screen switching and
reverse-to-forward return can be recovered using Connect, without USB replug.
No verified reverse-release signal yet. Do not force AA above PDC on a timer.

0.1.1 increments the resume retry generation on positively observed AA
return events, and retries up to three total native display attempts if the
previous start was queued but never confirmed, with a fully quiescent worker.
No retry after confirmed display, no backend changes. LOGS mode exports
filtered HMI events from the opt-in plugin log. Field validation pending.

Previous known binary SHA256 d97831b20e01de594770f5129d90c18c0dab1e3dd29b12a12e0bb6a47ea92228.
New candidate SHA256 cafdbd59038a11856269c7c0cf30dbfa48ff5a7c192b11afc92c6876a31193e2.
Update installer uses a separate backup folder for rollback to 0.1.0.

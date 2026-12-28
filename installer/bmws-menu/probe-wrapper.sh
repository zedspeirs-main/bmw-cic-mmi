#!/bin/ksh
# BMWS Retrofit CIC: one-shot read-only ABI probe. No HMI, install or reboot.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
LD_LIBRARY_PATH=/usr/lib:/lib:/lib/dll:/proc/boot
export LD_LIBRARY_PATH
USB=/fs/usb0
PAY="$USB/BMWSPROBE"
[ -f "$PAY/PROBE.ID" ] && [ ! -L "$PAY/PROBE.ID" ] || exit 2
read mode < "$PAY/PROBE.ID"
[ "$mode" = BMWS_MENU_ABI_PROBE_V1 ] || exit 2
# Fresh stick only. Do not start a second session.
[ ! -e "$USB/BMWSABI.TXT" ] && [ ! -L "$USB/BMWSABI.TXT" ] || exit 2
printf 'RUNNING=ABI_PROBE\n' > "$USB/CICBOOT.TXT" || exit 2
/bin/ksh "$PAY/run-probe.sh" "$USB" /tmp
rc=$?
printf 'WRAPPER_EXIT=%s\n' "$rc" >> "$USB/CICBOOT.TXT"
sync
exit "$rc"

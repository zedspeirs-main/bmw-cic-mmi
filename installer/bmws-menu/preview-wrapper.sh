#!/bin/ksh
# BMWS Retrofit CIC: read-only developer check, never flashes/reboots.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
LD_LIBRARY_PATH=/usr/lib:/lib:/lib/dll:/proc/boot
export LD_LIBRARY_PATH
USB=/fs/usb0
PAY="$USB/BMWSMENU"
[ -f "$PAY/launch-passive.sh" ] && [ -f "$PAY/READONLY.ID" ] || exit 2
read mode < "$PAY/READONLY.ID"
[ "$mode" = BMWS_READONLY_PREVIEW ] || exit 2
# Do not run twice on a reinsert: a fresh copy is required. This only writes USB.
[ ! -e "$USB/BMWSUI.TXT" ] || exit 2
echo 'RUNNING=PREVIEW_CHECK' > "$USB/CICBOOT.TXT" || exit 2
/bin/ksh "$PAY/launch-passive.sh" "$USB" /tmp /bin/ksh
rc=$?
printf 'WRAPPER_EXIT=%s\n' "$rc" >> "$USB/CICBOOT.TXT"
sync
exit "$rc"

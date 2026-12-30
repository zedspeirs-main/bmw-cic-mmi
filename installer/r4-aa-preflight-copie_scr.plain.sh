#!/bin/ksh
# Never invokes INSTALL or ROLLBACK and never requests reboot.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
for D in "${0%/*}" . /fs/usb0 /fs/usb1 /fs/usb2 /mnt/usb0 /mnt/usb1 /fs/umass0 /fs/umass1 /mnt/umass0 /mnt/umass1; do
    [ -f "$D/BMWSUP/ID" ] && [ -f "$D/MMIMODE.TXT" ] || continue
    read ID < "$D/BMWSUP/ID"; [ "$ID" = BMWS_R4_AA32 ] || continue
    read MODE < "$D/MMIMODE.TXT"; [ "$MODE" = CHECK ] || continue
    LOG="$D/CICBOOT.TXT"
    echo RUNNING=R4_AA32_PREFLIGHT > "$LOG" || exit 1
    echo FAILED > "$D/MMIMODE.TXT" && sync || exit 1
    uname -a >> "$LOG" 2>&1
    echo "USB_MOUNT=$D" >> "$LOG"
    /bin/ksh "$D/BMWSUP/preflight.sh" "$D" >> "$LOG" 2>&1
    RC=$?
    echo "WRAPPER_EXIT=$RC" >> "$LOG"
    [ "$RC" = 0 ] && echo CHECKED > "$D/MMIMODE.TXT"
    sync
    exit "$RC"
done
exit 0

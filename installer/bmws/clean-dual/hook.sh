#!/bin/ksh
for D in "${0%/*}" . /fs/usb0 /fs/usb1 /fs/usb2 /mnt/usb0 /mnt/usb1 /fs/umass0 /fs/umass1 /mnt/umass0 /mnt/umass1; do
    [ -f "$D/BMWSCLEAN/ID" ] && [ -f "$D/MMIMODE.TXT" ] || continue
    read ID < "$D/BMWSCLEAN/ID"; [ "$ID" = BMWS_CLEAN_R1 ] || continue
    read MODE < "$D/MMIMODE.TXT"
    case "$MODE" in CHECK|INSTALL) ;; *) continue;; esac
    LOG="$D/CICBOOT.TXT"
    echo "RUNNING=$MODE" > "$LOG" || exit 1
    echo FAILED > "$D/MMIMODE.TXT" && sync || exit 1
    uname -a >> "$LOG" 2>&1
    echo "USB_MOUNT=$D" >> "$LOG"
    /bin/ksh "$D/BMWSCLEAN/install.sh" "$MODE" "$D" >> "$LOG" 2>&1
    RC=$?
    echo "WRAPPER_EXIT=$RC" >> "$LOG" && sync || exit 1
    [ "$RC" = 0 ] || exit "$RC"
    if [ "$MODE" = CHECK ]; then echo CHECKED > "$D/MMIMODE.TXT" && sync; exit 0; fi
    grep '^INSTALL_RESULT=PASS$' "$LOG" >/dev/null 2>&1 || exit 1
    echo DONE > "$D/MMIMODE.TXT" && sync || exit 1
    rm -f "$D/BMWSCLEAN/ENTROPY.BIN"
    echo AUTO_REBOOT=REQUESTED >> "$LOG" && sync
    /mnt/hbdebug/aap/dspload sysreboot >> "$LOG" 2>&1 || echo MANUAL_REBOOT_REQUIRED >> "$LOG"
    sync; exit 0
done
exit 0

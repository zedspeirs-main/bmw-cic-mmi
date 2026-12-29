#!/bin/ksh
# Consume the initial command once. CLEANUP persists until post-reboot success.
for D in "${0%/*}" . /fs/usb0 /fs/usb1 /fs/usb2 /mnt/usb0 /mnt/usb1 /fs/umass0 /fs/umass1 /mnt/umass0 /mnt/umass1
do
    [ -f "$D/BMWSREMOVE/ID" ] && [ -f "$D/MMIMODE.TXT" ] || continue
    read ID < "$D/BMWSREMOVE/ID"
    [ "$ID" = BMWS_REMOVE_R1 ] || continue
    read MODE < "$D/MMIMODE.TXT"
    case "$MODE" in REMOVE|CLEANUP) ;; *) continue;; esac
    LOG="$D/CICBOOT.TXT"
    if [ "$MODE" = REMOVE ]; then
        echo RUNNING=REMOVE > "$LOG" || exit 1
        echo FAILED > "$D/MMIMODE.TXT" && sync || exit 1
    else
        echo RUNNING=CLEANUP >> "$LOG" || exit 1
    fi
    uname -a >> "$LOG" 2>&1
    echo "USB_MOUNT=$D" >> "$LOG"
    /bin/ksh "$D/BMWSREMOVE/remove.sh" "$MODE" "$D" >> "$LOG" 2>&1
    RC=$?
    echo "WRAPPER_EXIT=$RC" >> "$LOG" && sync || exit 1
    [ "$RC" = 0 ] || exit "$RC"
    if [ "$MODE" = CLEANUP ]; then
        grep '^REMOVE_RESULT=PASS$' "$LOG" >/dev/null 2>&1 || exit 1
        echo DONE > "$D/MMIMODE.TXT" && sync || exit 1
        exit 0
    fi
    grep '^REMOVE_PHASE1=PASS$' "$LOG" >/dev/null 2>&1 || exit 1
    echo CLEANUP > "$D/MMIMODE.TXT" && sync || exit 1
    # The helper is an exact copy of the previously used AA 0.2.16 dspload.
    # No DSP patch command; only sysreboot. RAM link overrides disappear on reboot.
    V=/tmp/bmws-remove-reboot.$$
    if [ -e "$V" ] || [ -L "$V" ]; then echo REBOOT_HELPER_CONFLICT >> "$LOG"; exit 1; fi
    if cp "$D/BMWSREMOVE/dspload" "$V" && cmp "$D/BMWSREMOVE/dspload" "$V" >/dev/null 2>&1 && chmod 700 "$V"; then
        echo AUTO_REBOOT=REQUESTED >> "$LOG" && sync
        "$V" sysreboot >> "$LOG" 2>&1
        RC=$?
        rm -f "$V"
        [ "$RC" = 0 ] || echo MANUAL_REBOOT_REQUIRED >> "$LOG"
    else
        rm -f "$V"
        echo MANUAL_REBOOT_REQUIRED >> "$LOG"
    fi
    sync
    exit 0
done
exit 0

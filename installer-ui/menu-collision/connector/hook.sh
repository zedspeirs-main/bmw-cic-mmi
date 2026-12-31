#!/bin/ksh
# Field-proven RC1 root hook pattern: consume mode and persist before child.
for D in "${0%/*}" . /fs/usb0 /fs/usb1 /fs/usb2 /mnt/usb0 /mnt/usb1 /fs/umass0 /fs/umass1 /mnt/umass0 /mnt/umass1
do
    [ -f "$D/MENUFIX/ID" ] && [ -f "$D/MMIMODE.TXT" ] || continue
    read ID < "$D/MENUFIX/ID"
    [ "$ID" = BMWS-CIC-MENU-CONNECTOR-R2 ] || continue
    read MODE < "$D/MMIMODE.TXT"
    case "$MODE" in INSTALL|ROLLBACK) ;; *) continue;; esac
    echo "RUNNING=$MODE" > "$D/CICBOOT.TXT" || exit 1
    echo DONE > "$D/MMIMODE.TXT" && sync || exit 1
    uname -a >> "$D/CICBOOT.TXT" 2>&1
    echo "USB_MOUNT=$D" >> "$D/CICBOOT.TXT"
    /bin/ksh "$D/MENUFIX/install.sh" "$MODE" "$D" >> "$D/CICBOOT.TXT" 2>&1
    RC=$?
    echo "WRAPPER_EXIT=$RC" >> "$D/CICBOOT.TXT" && sync || exit 1
    if [ "$RC" = 0 ] && grep '^REBOOT_READY=YES$' "$D/CICBOOT.TXT" >/dev/null 2>&1; then
        echo AUTO_REBOOT=REQUESTED >> "$D/CICBOOT.TXT" && sync || exit 1
        /mnt/hbdebug/aap/dspload sysreboot >> "$D/CICBOOT.TXT" 2>&1
    fi
    exit "$RC"
done
exit 1

#!/bin/ksh
for D in "${0%/*}" . /fs/usb0 /fs/usb1 /fs/usb2 /mnt/usb0 /mnt/usb1 /fs/umass0 /fs/umass1 /mnt/umass0 /mnt/umass1
do
    [ -f "$D/MMIMODE.TXT" ] || continue
    [ -f "$D/CICMMI20/ALPHA.ID" ] || continue
    read ID < "$D/CICMMI20/ALPHA.ID"
    [ "$ID" = "CICMMI-0.2.0-ALPHA" ] || continue
    read MODE < "$D/MMIMODE.TXT"
    case "$MODE" in CHECK|INSTALL|ROLLBACK|LOGS|NATIVE|LEGACY) ;; *) continue;; esac
    echo "RUNNING=$MODE" > "$D/CICBOOT.TXT" || exit 1
    echo "DONE" > "$D/MMIMODE.TXT" || exit 1
    sync
    uname -a >> "$D/CICBOOT.TXT" 2>&1
    /bin/ksh "$D/CICMMI20/alpha.sh" "$MODE" "$D" >> "$D/CICBOOT.TXT" 2>&1
    RC=$?
    echo "WRAPPER_EXIT=$RC" >> "$D/CICBOOT.TXT"
    sync
    exit "$RC"
done
exit 1

#!/bin/ksh
for D in "${0%/*}" . /fs/usb0 /fs/usb1 /fs/usb2 /mnt/usb0 /mnt/usb1 /fs/umass0 /fs/umass1 /mnt/umass0 /mnt/umass1
do
    [ -f "$D/HMIAUDIT/ID" ] && [ -f "$D/MMIMODE.TXT" ] || continue
    read ID < "$D/HMIAUDIT/ID"
    [ "$ID" = BMWS-CIC-HMI-REGISTRATION-AUDIT ] || continue
    read MODE < "$D/MMIMODE.TXT"
    [ "$MODE" = CHECK ] || continue
    echo RUNNING=HMI_AUDIT > "$D/CICBOOT.TXT" || exit 1
    echo DONE > "$D/MMIMODE.TXT" && sync || exit 1
    /bin/ksh "$D/HMIAUDIT/audit.sh" "$D" >> "$D/CICBOOT.TXT" 2>&1
    RC=$?
    echo "WRAPPER_EXIT=$RC" >> "$D/CICBOOT.TXT" && sync
    exit "$RC"
done
exit 1

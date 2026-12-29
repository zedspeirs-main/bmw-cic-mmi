#!/bin/ksh
# BMWS Retrofit CIC: read-only probe, using the field-proven RC1 hook pattern.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
LD_LIBRARY_PATH=/usr/lib:/lib:/lib/dll:/proc/boot
export LD_LIBRARY_PATH
for D in "${0%/*}" . /fs/usb0 /fs/usb1 /fs/usb2 /mnt/usb0 /mnt/usb1 /fs/umass0 /fs/umass1 /mnt/umass0 /mnt/umass1
do
    [ -f "$D/MMIMODE.TXT" ] || continue
    [ -f "$D/BMWSPROBE/PROBE.ID" ] || continue
    read ID < "$D/BMWSPROBE/PROBE.ID"
    [ "$ID" = BMWS_MENU_ABI_PROBE_V2 ] || continue
    read MODE < "$D/MMIMODE.TXT"
    [ "$MODE" = PROBE ] || continue
    # echo and sync are already verified on the user's actual CIC.
    # Record the launch before entering any experimental wrapper.
    echo "RUNNING=ABI_PROBE_R2" > "$D/CICBOOT.TXT" || exit 1
    echo "DONE" > "$D/MMIMODE.TXT" || exit 1
    sync || exit 1
    echo "USB_MOUNT=$D" >> "$D/CICBOOT.TXT"
    uname -a >> "$D/CICBOOT.TXT" 2>&1
    echo "PROBE_WRAPPER_START" >> "$D/CICBOOT.TXT"
    sync || exit 1
    /bin/ksh "$D/BMWSPROBE/run-probe.sh" "$D" /tmp >> "$D/CICBOOT.TXT" 2>&1
    RC=$?
    echo "WRAPPER_EXIT=$RC" >> "$D/CICBOOT.TXT" || exit 1
    sync || exit 1
    exit "$RC"
done
exit 1

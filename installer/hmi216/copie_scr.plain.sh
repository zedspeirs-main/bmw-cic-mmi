#!/bin/ksh
for D in "${0%/*}" . /fs/usb0 /fs/usb1 /fs/usb2 /mnt/usb0 /mnt/usb1 /fs/umass0 /fs/umass1 /mnt/umass0 /mnt/umass1
do
    [ -f "$D/MMIMODE.TXT" ] || continue
    [ -f "$D/CICMMI216/ALPHA.ID" ] || continue
    read ID < "$D/CICMMI216/ALPHA.ID"
    [ "$ID" = "CICMMI-0.2.16-ALPHA" ] || continue
    read MODE < "$D/MMIMODE.TXT"
    case "$MODE" in CHECK|INSTALL|ROLLBACK) ;; *) continue;; esac
    echo "RUNNING=$MODE" > "$D/CICBOOT.TXT" || exit 1
    echo "DONE" > "$D/MMIMODE.TXT" || exit 1
    sync || exit 1
    uname -a >> "$D/CICBOOT.TXT" 2>&1
    /bin/ksh "$D/CICMMI216/alpha.sh" "$MODE" "$D" >> "$D/CICBOOT.TXT" 2>&1
    RC=$?
    echo "WRAPPER_EXIT=$RC" >> "$D/CICBOOT.TXT" || exit 1
    sync || exit 1
    if [ "$RC" = 0 ]; then
        case "$MODE" in INSTALL|ROLLBACK)
            # No reboot for an already-installed binary. The existing
            # QNX wrapper uses the verified dspload helper on actual updates.
            if grep '^NO_CHANGE=YES$' "$D/CICBOOT.TXT" >/dev/null 2>&1; then
                exit 0
            fi
            # alpha has verified the runtime helper and remounted flash RO.
            # DONE was persisted before installation: reboot cannot repeat it.
            echo "AUTO_REBOOT=REQUESTED" >> "$D/CICBOOT.TXT" || exit 1
            sync || exit 1
            /mnt/hbdebug/aap/dspload sysreboot >> "$D/CICBOOT.TXT" 2>&1
            REBOOT_RC=$?
            echo "REBOOT_HELPER_RETURN=$REBOOT_RC" >> "$D/CICBOOT.TXT"
            sync
            exit "$REBOOT_RC";;
        esac
    fi
    exit "$RC"
done
exit 1

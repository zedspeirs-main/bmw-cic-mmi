#!/bin/ksh
# Developer preview only. Never performs a flash write, even on an AA choice.
# Not a copie_scr.sh replacement. Invoke only after target renderer validation.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
USB=/fs/usb0
MENU=/tmp/bmws_instmenu
CHOICE=/tmp/bmws_inst_choice
PROGRESS=/tmp/bmws_inst_progress
STATE=/tmp/bmws_inst.state
# Do not clear any existing recovery journal or kill an unknown process.
for f in "$MENU" "$CHOICE" "$PROGRESS" "$STATE"; do
    [ ! -e "$f" ] && [ ! -L "$f" ] || exit 2
done
[ -f "$USB/BMWSMENU/instmenu" ] && [ -f "$USB/BMWSMENU/dispatch.sh" ] || exit 2
cp "$USB/BMWSMENU/instmenu" "$MENU" && cmp "$USB/BMWSMENU/instmenu" "$MENU" && chmod 700 "$MENU" || exit 2
printf '0 Inditas\n' > "$PROGRESS" || exit 2
"$MENU" aa has-aa &
PID=$!
cleanup() {
    # Give the native program time to release the controller, never force-kill.
    if kill -0 "$PID" 2>/dev/null; then
        kill -TERM "$PID" 2>/dev/null
        wait "$PID"
    fi
    "$MENU" restore || return 1
    [ ! -e "$STATE" ] || return 1
    rm -f "$CHOICE" "$PROGRESS" "$MENU"
}
trap 'cleanup' EXIT
trap 'exit 1' HUP INT TERM
i=0
while [ "$i" -lt 135 ]; do
    kill -0 "$PID" 2>/dev/null || exit 1
    if [ -s "$CHOICE" ]; then
        read choice < "$CHOICE"
        case "$choice" in
            cancel) break ;;
            check) /bin/ksh "$USB/BMWSMENU/dispatch.sh" check "$USB" "$PROGRESS" /bin/ksh; break ;;
            aa) printf 'ERR Telepites a preview-ban tiltva\n' > "$PROGRESS"; break ;;
            none*) exit 1 ;;
            *) exit 1 ;;
        esac
    fi
    sleep 1
    i=$((i + 1))
done
wait "$PID"

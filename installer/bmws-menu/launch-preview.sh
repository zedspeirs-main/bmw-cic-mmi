#!/bin/ksh
# Developer selection + passive-renderer handoff. No released USB wrapper
# invokes this path. Only an explicit developer transaction marker enables
# write selections; the read-only stick always offers CHECK and Close.
# Optional host-test arguments: USB, flat TMP, shell.
case "$#" in
    0)
        PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
        export PATH
        USB=/fs/usb0; TMP=/tmp; SHELL_EXE=/bin/ksh ;;
    3) USB=$1; TMP=$2; SHELL_EXE=$3 ;;
    *) exit 2 ;;
esac
PAY="$USB/BMWSMENU"
MENU="$TMP/bmws_instmenu"
CHOICE="$TMP/bmws_inst_choice"
STATE="$TMP/bmws_inst.state"
RECEIPT="$TMP/bmws_menu_receipt"
LOCK="$TMP/bmws_menu.lock"
P_LOCK="$TMP/bmws_splash.lock"
LOG="$USB/BMWSMENUUI.TXT"
MODE=select-check
if [ -e "$PAY/READONLY.ID" ] || [ -L "$PAY/READONLY.ID" ]; then
    [ -f "$PAY/READONLY.ID" ] && [ ! -L "$PAY/READONLY.ID" ] &&
        [ "$(cat "$PAY/READONLY.ID")" = BMWS_READONLY_PREVIEW ] || exit 2
elif [ -f "$PAY/TRANSACTION.ID" ] && [ ! -L "$PAY/TRANSACTION.ID" ] &&
    [ "$(cat "$PAY/TRANSACTION.ID")" = BMWS_RC1_TRANSACTION_DEV ]; then
    MODE=select-write
else
    exit 2
fi
[ -d "$USB" ] && [ -d "$TMP" ] &&
    [ -s "$PAY/bmws-instmenu.experimental" ] && [ -f "$PAY/launch-passive.sh" ] || exit 2
for f in "$MENU" "$CHOICE" "$STATE" "$RECEIPT" "$LOCK"; do
    [ ! -e "$f" ] && [ ! -L "$f" ] || exit 2
done
( set -C; printf '%s\n' "$$" > "$LOCK" ) 2>/dev/null || exit 2
# Both launchers lock first, then inspect the other's lock/state. Concurrent
# startup cannot acquire both displayables: at worst both back out.
for f in "$P_LOCK" "$TMP/bmws_splash" "$TMP/bmws_inst_progress" "$TMP/bmws_splash_ready" "$TMP/bmws_splash_receipt"; do
    if [ -e "$f" ] || [ -L "$f" ]; then rm -f "$LOCK"; exit 2; fi
done
printf 'RUNNING=MENU\nMODE=%s\n' "$MODE" > "$LOG" || { rm -f "$LOCK"; exit 2; }
PID=; STARTED=0; RELEASED=0
log() { printf '%s\n' "$*" >> "$LOG"; }
receipt_ok() {
    [ -f "$RECEIPT" ] && [ ! -L "$RECEIPT" ] &&
        [ "$(cat "$RECEIPT")" = MENU_RESTORED=YES ] &&
        [ ! -e "$STATE" ] && [ ! -L "$STATE" ]
}
wait_menu() {
    j=0
    while kill -0 "$PID" 2>/dev/null && [ "$j" -lt "$1" ]; do
        sleep 1
        j=$((j+1))
    done
    if kill -0 "$PID" 2>/dev/null; then return 124; fi
    wait "$PID"
    wrc=$?
    PID=
    return "$wrc"
}
release_menu() {
    [ "$RELEASED" = 0 ] || return 0
    if [ "$STARTED" = 0 ] || { [ -z "$PID" ] && receipt_ok; }; then
        rm -f "$MENU" "$CHOICE" "$RECEIPT" "$LOCK" || return 1
        RELEASED=1
        return 0
    fi
    return 1
}
finish() {
    rc=$?
    trap - EXIT
    trap '' HUP INT TERM
    if [ -n "$PID" ]; then
        kill -TERM "$PID" 2>/dev/null
        wait_menu 8 >/dev/null 2>&1
    fi
    if ! release_menu; then
        log 'MENU_RESTORE_UNCONFIRMED=YES'
        log 'MENU_GUARD_RETAINED=YES'
        rc=1
    fi
    log "MENU_EXIT=$rc"
    sync
    exit "$rc"
}
trap finish EXIT
trap 'exit 1' HUP INT TERM
cp "$PAY/bmws-instmenu.experimental" "$MENU" &&
    cmp "$PAY/bmws-instmenu.experimental" "$MENU" >/dev/null 2>&1 &&
    chmod 700 "$MENU" || { log 'ERROR=MENU_STAGE'; exit 1; }
"$MENU" "$MODE" &
PID=$!; STARTED=1
wait_menu 260
MRC=$?
log "NATIVE_MENU_EXIT=$MRC"
[ "$MRC" = 0 ] && receipt_ok || { log 'ERROR=MENU_HANDOFF'; exit 1; }
[ -f "$CHOICE" ] && [ ! -L "$CHOICE" ] || { log 'ERROR=MENU_CHOICE'; exit 1; }
choice=$(cat "$CHOICE")
case "$choice" in
    cancel|check) ;;
    aa|rollback) [ "$MODE" = select-write ] || { log 'ERROR=WRITE_CHOICE_VETOED'; exit 1; } ;;
    *) log 'ERROR=MENU_CHOICE'; exit 1 ;;
esac
# A native exit + receipt + no journal is required even for CHECK.
log 'MENU_RESTORED=YES'
log "CHOICE=$choice"
release_menu || { log 'ERROR=MENU_CLEANUP'; exit 1; }
[ "$choice" != cancel ] || exit 0
# No menu lock or controller journal remains when passive rendering starts.
"$SHELL_EXE" "$PAY/launch-passive.sh" "$USB" "$TMP" "$SHELL_EXE" "$choice"
rc=$?
log "PASSIVE_EXIT=$rc"
exit "$rc"

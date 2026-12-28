#!/bin/sh
# Developer-only read-only preview. No install or reboot action exists here.
# Arguments for host regression tests: USB root, flat temporary path, shell.
[ "$#" = 3 ] || exit 2
USB=$1
TMP=$2
SHELL_EXE=$3
PAY="$USB/BMWSMENU"
NATIVE="$TMP/bmws_splash"
PROGRESS="$TMP/bmws_inst_progress"
READY="$TMP/bmws_splash_ready"
RECEIPT="$TMP/bmws_splash_receipt"
LOCK="$TMP/bmws_splash.lock"
LOG="$USB/BMWSUI.TXT"
[ -d "$USB" ] && [ -d "$TMP" ] &&
    [ -s "$PAY/bmws-splash.experimental" ] && [ -f "$PAY/dispatch.sh" ] || exit 2
# Do not delete a previous session, including remnants of a failed restore.
for f in "$NATIVE" "$PROGRESS" "$READY" "$RECEIPT" "$LOCK"; do
    [ ! -e "$f" ] && [ ! -L "$f" ] || exit 2
done
# Atomic ownership on the target's flat /tmp; no mkdir, mktemp or pkill.
( set -C; printf '%s\n' "$$" > "$LOCK" ) 2>/dev/null || exit 2
printf 'RUNNING=PREVIEW_CHECK\n' > "$LOG" || { rm -f "$LOCK"; exit 2; }
PID=
RESTORED=0
STARTED=0
log() { printf '%s\n' "$*" >> "$LOG"; }
receipt() { grep -x "$1" "$RECEIPT" >/dev/null 2>&1; }
emit() { printf '%s\n' "$*" > "$PROGRESS"; }
# Never remove our guard if graphics ownership is uncertain. No SIGKILL.
wait_renderer() {
    j=0
    while kill -0 "$PID" 2>/dev/null && [ "$j" -lt "$1" ]; do
        sleep 1
        j=$((j+1))
    done
    if kill -0 "$PID" 2>/dev/null; then return 124; fi
    wait "$PID"
    rc=$?
    PID=
    return "$rc"
}
finish() {
    rc=$?
    trap - EXIT
    trap '' HUP INT TERM
    if [ -n "$PID" ]; then
        kill -TERM "$PID" 2>/dev/null
        wait_renderer 8 >/dev/null 2>&1
    fi
    if [ "$STARTED" = 0 ] || { [ -z "$PID" ] && receipt 'DISPLAY_RESTORED=YES'; }; then
        RESTORED=1
        rm -f "$NATIVE" "$PROGRESS" "$READY" "$RECEIPT" "$LOCK" || rc=1
    else
        log 'DISPLAY_RESTORE_UNCONFIRMED=YES'
        log 'SESSION_GUARD_RETAINED=YES'
        rc=1
    fi
    log "DISPLAY_CLEANUP_CONFIRMED=$RESTORED"
    log "PREVIEW_EXIT=$rc"
    sync
    exit "$rc"
}
trap finish EXIT
trap 'exit 1' HUP INT TERM
cp "$PAY/bmws-splash.experimental" "$NATIVE" &&
    cmp "$PAY/bmws-splash.experimental" "$NATIVE" >/dev/null 2>&1 &&
    chmod 700 "$NATIVE" || { log 'ERROR=RENDERER_STAGE'; exit 1; }
emit '0 Kijelzo inditasa' || exit 1
"$NATIVE" &
PID=$!
STARTED=1
i=0
while [ "$i" -lt 12 ]; do
    kill -0 "$PID" 2>/dev/null || { log 'ERROR=RENDERER_EXIT'; exit 1; }
    if [ -f "$READY" ] && grep -x 'DISPLAY_READY=YES' "$READY" >/dev/null 2>&1; then break; fi
    sleep 1
    i=$((i+1))
done
[ "$i" -lt 12 ] || { log 'ERROR=DISPLAY_READY_TIMEOUT'; exit 1; }
log 'DISPLAY_READY=YES'
# Only CHECK can be invoked. A failure is left for the renderer to display.
"$SHELL_EXE" "$PAY/dispatch.sh" check "$USB" "$PROGRESS" "$SHELL_EXE"
CHECK_RC=$?
log "CHECK_EXIT=$CHECK_RC"
wait_renderer 18
DISPLAY_RC=$?
log "DISPLAY_EXIT=$DISPLAY_RC"
[ "$DISPLAY_RC" = 0 ] && receipt 'DISPLAY_RESTORED=YES' ||
    { log 'ERROR=DISPLAY_NOT_RESTORED'; exit 1; }
if [ "$CHECK_RC" != 0 ]; then
    receipt 'DISPLAY_TERMINAL=ERROR' && log 'ERROR_DISPLAYED=YES'
    log 'PREVIEW_RESULT=FAIL'
    exit 1
fi
receipt 'DISPLAY_TERMINAL=SUCCESS' || { log 'ERROR=TERMINAL_NOT_CONFIRMED'; exit 1; }
log 'PREVIEW_RESULT=PASS'
exit 0

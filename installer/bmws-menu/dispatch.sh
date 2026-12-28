#!/bin/sh
# Stage adapter for the exact RC1 0.2.16 payload. No automatic reboot here.
# Usage: dispatch.sh {check|aa|rollback|cancel} USB PROGRESS SHELL [DISPLAY_READY_FILE RENDERER_PID]
[ "$#" = 4 ] || [ "$#" = 6 ] || exit 2
action=$1
usb=$2
progress=$3
shell=$4
ready=${5:-}
renderer=${6:-}
payload="$usb/CICMMI216/alpha.sh"
log="$usb/BMWSINSTALL.TXT"
phase="$usb/BMWSSTAGE.TXT"
emit() { printf '%s\n' "$*" > "$progress"; }
fail() { emit "ERR $1"; printf 'UI_RESULT=FAIL:%s\n' "$1" >> "$log"; exit 1; }
marker() { grep -x "$1" "$phase" >/dev/null 2>&1; }
# Observe the stage log, never the installer process itself. The foreground
# invocation retains the real exit status (no shell pipeline/pipefail needed).
observe_install() {
    last=50
    while :; do
        next=50
        marker 'BACKUP=PASS' && next=65
        marker 'FLASH_READONLY=PASS' && next=88
        if [ "$next" -gt "$last" ]; then
            case "$next" in
                65) emit '65 Biztonsagi mentes elkeszult' ;;
                88) emit '88 Flash visszazarva' ;;
            esac
            last=$next
        fi
        sleep 1
    done
}
stage() {
    : > "$phase" || return 1
    watcher=
    if [ "$1" = INSTALL ] || [ "$1" = ROLLBACK ]; then
        observe_install &
        watcher=$!
    fi
    "$shell" "$payload" "$1" "$usb" > "$phase" 2>&1
    result=$?
    if [ -n "$watcher" ]; then
        kill "$watcher" 2>/dev/null
        wait "$watcher" 2>/dev/null
    fi
    cat "$phase" >> "$log" || return 1
    [ "$result" = 0 ] && marker 'ALPHA_EXIT=0' &&
        ! grep '^ERROR=' "$phase" >/dev/null 2>&1 &&
        ! marker 'FLASH_READONLY=FAIL' &&
        ! marker 'EMERGENCY_ROLLBACK=FAIL'
}
case "$action" in
    cancel) exit 0 ;;
    check|aa|rollback) ;;
    *) emit 'ERR Ismeretlen muvelet'; exit 2 ;;
esac
[ -d "$usb" ] && [ -f "$payload" ] && [ ! -L "$payload" ] || { emit 'ERR Hianyzo telepito'; exit 1; }
printf 'BMWS Retrofit CIC - %s\n' "$action" > "$log" || { emit 'ERR Naplo nem irhato'; exit 1; }
emit '10 Rendszer ellenorzese' || exit 1
stage CHECK && marker 'PREFLIGHT=PASS' || fail 'Ellenorzes sikertelen'
emit '35 Kompatibilitas rendben' || exit 1
if [ "$action" = check ]; then
    printf 'UI_RESULT=CHECK_PASS\n' >> "$log" || fail 'Naplo nem irhato'
    emit '100 Ellenorzes sikeres'
    exit $?
fi
# A write operation is never launched unless the renderer confirmed readiness
# after CHECK. The read-only USB wrapper has no route to this branch.
case "$renderer" in ''|0|*[!0-9]*) fail 'Kijelzo nem elerheto' ;; esac
kill -0 "$renderer" 2>/dev/null &&
    [ -n "$ready" ] && [ -f "$ready" ] && [ ! -L "$ready" ] &&
    grep -x 'DISPLAY_READY=YES' "$ready" >/dev/null 2>&1 ||
    fail 'Kijelzo nem elerheto'
case "$action" in
    aa) mode=INSTALL; label='Mentes es frissites'; done_result=INSTALLED ;;
    rollback) mode=ROLLBACK; label='Mentes es visszaallitas'; done_result=ROLLED_BACK ;;
esac
emit "50 $label" || exit 1
# Foreground transaction remains independent of the renderer's lifetime.
# Never abort the child just because progress can no longer be displayed.
stage "$mode" && marker "${mode}_RESULT=PASS" &&
    marker 'BACKUP=PASS' || fail 'Muvelet sikertelen'
if marker 'NO_CHANGE=YES'; then
    # In a no-op transaction the original payload never opens the flash.
    ! marker 'CIC_RESTART_READY' || fail 'Ellentmondo allapot'
    printf 'UI_RESULT=NO_CHANGE\nRESTART_REQUIRED=NO\n' >> "$log" || fail 'Naplo nem irhato'
    if [ "$mode" = INSTALL ]; then emit '100 Mar telepitve'; else emit '100 Mar visszaallitva'; fi
    exit $?
fi
marker 'FLASH_READONLY=PASS' && marker 'CIC_RESTART_READY' || fail 'Flash vagy ujrainditas hiba'
# Write the transaction receipt before drawing the terminal frame. A failed
# display write must not erase the fact that the payload committed.
printf 'UI_RESULT=%s\nRESTART_REQUIRED=YES\n' "$done_result" >> "$log" || fail 'Naplo nem irhato'
emit '100 Kesz - CIC ujrainditas szukseges'

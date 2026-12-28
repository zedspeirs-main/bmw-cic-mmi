#!/bin/sh
# Stage adapter for the exact RC1 0.2.16 payload. No automatic reboot here.
# Usage: dispatch.sh {check|aa|cancel} USB PROGRESS SHELL
[ "$#" = 4 ] || exit 2
action=$1
usb=$2
progress=$3
shell=$4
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
    if [ "$1" = INSTALL ]; then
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
    check|aa) ;;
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
# Until validated on the target, the launcher must not pass aa automatically.
emit '50 Mentes es frissites' || exit 1
stage INSTALL && marker 'INSTALL_RESULT=PASS' || fail 'Frissites sikertelen'
if marker 'NO_CHANGE=YES'; then
    printf 'UI_RESULT=NO_CHANGE\n' >> "$log" || fail 'Naplo nem irhato'
    emit '100 Mar telepitve'
    exit $?
fi
marker 'FLASH_READONLY=PASS' && marker 'CIC_RESTART_READY' || fail 'Flash vagy ujrainditas hiba'
emit '90 Flash visszazarva' || exit 1
printf 'UI_RESULT=INSTALLED\nRESTART_REQUIRED=YES\n' >> "$log" || fail 'Naplo nem irhato'
emit '100 Kesz - CIC ujrainditas szukseges'

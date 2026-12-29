#!/bin/ksh
# Only a self-probe is executed. All writes are to its private temporary
# executable/guard and an output log on the USB. No display ownership.
[ "$#" = 2 ] || exit 2
USB=$1
TMP=$2
PAY="$USB/BMWSPROBE"
LOG="$USB/BMWSABI.TXT"
SRC="$PAY/bmws-instmenu.experimental"
NATIVE="$TMP/bmws_abi_probe"
LOCK="$TMP/bmws_abi_probe.lock"
PID=
OWN=0
rc=1
[ -d "$USB" ] && [ -d "$TMP" ] || { echo "ERROR=USB_OR_TMP"; exit 2; }
[ ! -e "$LOG" ] && [ ! -L "$LOG" ] || { echo "ERROR=OLD_LOG"; exit 2; }
( set -C; echo "RUNNING=ABI_PROBE_R2" > "$LOG" ) || { echo "ERROR=LOG_CREATE"; exit 2; }
sync || exit 2
log() { echo "$*"; echo "$*" >> "$LOG"; }
finish() {
    rc=$?
    trap - EXIT
    trap '' HUP INT TERM
    if [ -n "$PID" ]; then
        kill -TERM "$PID" 2>/dev/null
        i=0
        while kill -0 "$PID" 2>/dev/null && [ "$i" -lt 3 ]; do
            sleep 1
            i=$((i+1))
        done
        if kill -0 "$PID" 2>/dev/null; then
            log 'PROBE_TIMEOUT_GUARD_RETAINED=YES'
            OWN=0
        else
            wait "$PID" 2>/dev/null
        fi
        rc=1
    fi
    if [ "$OWN" = 1 ]; then
        rm -f "$NATIVE" "$LOCK" || rc=1
    fi
    log "PROBE_EXIT=$rc"
    sync
    exit "$rc"
}
trap finish EXIT
trap 'exit 1' HUP INT TERM
uname -a >> "$LOG" 2>&1
[ -f "$SRC" ] && [ ! -L "$SRC" ] && [ -s "$SRC" ] || { log 'ERROR=PAYLOAD'; exit 2; }
# No mkdir: this QNX /tmp has flat namespace. Never remove an old guard.
[ ! -e "$NATIVE" ] && [ ! -L "$NATIVE" ] && [ ! -e "$LOCK" ] && [ ! -L "$LOCK" ] ||
    { log 'ERROR=PROBE_BUSY'; exit 2; }
( set -C; echo "$$" > "$LOCK" ) || { log 'ERROR=PROBE_BUSY'; exit 2; }
OWN=1
# A previous session must never be overwritten, even if the lock changed.
[ ! -e "$NATIVE" ] && [ ! -L "$NATIVE" ] || { OWN=0; log 'ERROR=PROBE_BUSY'; exit 2; }
cp "$SRC" "$NATIVE" && cmp "$SRC" "$NATIVE" >/dev/null 2>&1 &&
    chmod 700 "$NATIVE" || { log 'ERROR=STAGE'; exit 2; }
log 'STAGE_CHECK=PASS'
# Diagnostic paths only. No library files are exported.
for lib in libc.so.2 libgf.so.1 libproject_qnxapp_collect_srvlayermanager_client.so; do
    for d in /usr/lib /lib /lib/dll /proc/boot; do
        [ ! -e "$d/$lib" ] || log "PROVIDER=$d/$lib"
    done
done
# Probe reads only its own /proc address space. The native menu stays disabled.
# Ask the loader to bind eagerly if supported by this QNX build.
LD_BIND_NOW=1
export LD_BIND_NOW
log 'NATIVE_START'
sync
"$NATIVE" abi-probe >> "$LOG" 2>&1 &
PID=$!
i=0
while kill -0 "$PID" 2>/dev/null && [ "$i" -lt 15 ]; do
    sleep 1
    i=$((i+1))
done
if kill -0 "$PID" 2>/dev/null; then log 'ERROR=NATIVE_TIMEOUT'; exit 124; fi
wait "$PID"
nrc=$?
PID=
log "NATIVE_EXIT=$nrc"
[ "$nrc" = 0 ] || { log 'PROBE_RESULT=FAIL'; exit 1; }
for line in DIRENT=PASS MAPDEBUG=PASS MAPINFO_MARKER=PASS PROCFS_SELF_PROBE=PASS MENU_DISABLED_UNVERIFIED_ABI; do
    grep "^$line\$" "$LOG" >/dev/null 2>&1 || { log "ERROR=MISSING_$line"; exit 1; }
done
log 'PROBE_RESULT=PASS'
exit 0

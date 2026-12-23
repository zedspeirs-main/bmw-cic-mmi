#!/bin/ksh
# Isolated experimental CIC native core smoke. No HMI, DSP, USB attach or flash.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
umask 077
USB=/fs/usb0
BASE="$USB/CICSMOKE"
[ -f "$BASE/START.TXT" ] && [ "$(cat "$BASE/START.TXT")" = "CIC-MMI-CORE-SMOKE-v1" ] || exit 0
[ ! -f "$BASE/DONE.TXT" ] || exit 0
mkdir "$BASE/RUN.LCK" || exit 1
TMP="/tmp/cicmmi-smoke.$$"
created=0
cleanup() {
    if [ "$created" -eq 1 ]; then
        rm -f "$TMP/cic-core-smoke" "$TMP/libcic_protocol.experimental.so"
        rmdir "$TMP" 2>/dev/null
    fi
    rmdir "$BASE/RUN.LCK" 2>/dev/null
}
trap cleanup 0
trap 'exit 1' 1 2 15
LOG="$BASE/REPORT.TXT"
echo 'CIC-MMI-USB-SMOKE START' > "$LOG" || exit 2
exec >> "$LOG" 2>&1
uname -a
checksum() (
    set -- $(cksum "$1")
    [ "$#" -ge 2 ] || exit 1
    echo "$1 $2"
)
verify() {
    actual=$(checksum "$1") || return 1
    [ "$actual" = "$2" ]
}
RESULT=NOT_RUN
if verify "$BASE/cic-core-smoke" "@RUNNER_CKSUM@" &&
   verify "$BASE/libcic_protocol.experimental.so" "@DSO_CKSUM@"; then
    echo 'USB_PAYLOAD_CHECK=PASS'
    if mkdir "$TMP"; then
        created=1
        if cp "$BASE/cic-core-smoke" "$TMP/cic-core-smoke" &&
           cp "$BASE/libcic_protocol.experimental.so" "$TMP/libcic_protocol.experimental.so" &&
           verify "$TMP/cic-core-smoke" "@RUNNER_CKSUM@" &&
           verify "$TMP/libcic_protocol.experimental.so" "@DSO_CKSUM@" &&
           chmod 700 "$TMP/cic-core-smoke"; then
            echo 'STAGE_CHECK=PASS'
            # Explicitly run only our standalone process, from the isolated temp dir.
            (cd "$TMP" && ./cic-core-smoke)
            RC=$?
            echo "NATIVE_EXIT=$RC"
            if [ "$RC" -eq 0 ]; then RESULT=PASS; else RESULT=FAIL; fi
        else echo 'STAGE_CHECK=FAIL'; fi
    else echo 'TEMP_DIR=FAIL'; fi
else echo 'USB_PAYLOAD_CHECK=FAIL'; fi
echo "NATIVE_RESULT=$RESULT"
# Always collect real provider files for offline ABI review even if loader fails.
if [ -f "$USB/CICDIAG/inventory.sh" ]; then
    /bin/ksh "$USB/CICDIAG/inventory.sh"
    echo "INVENTORY_EXIT=$?"
fi
echo 'CIC-MMI-USB-SMOKE END'
echo "$RESULT" > "$BASE/DONE.TXT"
sync
exit 0

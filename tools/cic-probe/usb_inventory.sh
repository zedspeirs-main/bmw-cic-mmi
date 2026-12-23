#!/bin/ksh
# CIC-MMI diagnostic stage 1: read existing files, write only to removable USB.
# No target executable, mount, flashing, install, reboot or network service.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
umask 077
USB=/fs/usb0
SYSROOT=
BASE="$USB/CICDIAG"
[ -d "$BASE" ] && [ -f "$BASE/START.TXT" ] || exit 0
[ "$(cat "$BASE/START.TXT")" = "CIC-MMI-DIAG-1" ] || exit 0
[ ! -f "$BASE/DONE.TXT" ] || exit 0
mkdir "$BASE/RUN.LCK" || exit 1
trap 'rmdir "$BASE/RUN.LCK" 2>/dev/null' 0
trap 'exit 1' 1 2 15
i=1
while [ "$i" -le 99 ]; do
    OUT="$BASE/RESULT-$i"
    if mkdir "$OUT" 2>/dev/null; then break; fi
    i=$((i+1))
done
[ "$i" -le 99 ] || exit 2
LOG="$OUT/REPORT.TXT"
mkdir "$OUT/FILES" || exit 3
echo 'CIC-MMI-DIAG-1 START' > "$LOG" || exit 3
exec >> "$LOG" 2>&1
date 2>/dev/null
echo '=== CIC OS ==='
uname -a
echo '=== ENTROPY NODES (metadata only) ==='
ls -l "$SYSROOT/dev/random" "$SYSROOT/dev/urandom" 2>/dev/null
echo '=== EXACT FILE INVENTORY ==='
failed=0
copied=0
total=0
checksum() (
    set -- $(cksum "$1")
    [ "$#" -ge 2 ] || exit 1
    case "$1:$2" in *[!0-9:]*|:*) exit 1;; esac
    echo "$1 $2"
)
collect() {
    rel="$1"; label="$2"
    src="$SYSROOT$rel"
    if [ ! -f "$src" ]; then echo "MISSING $rel"; return; fi
    ls -l "$src"
    before=$(checksum "$src") || { echo "CHECKSUM_FAILED $rel"; failed=1; return; }
    set -- $before
    bytes="$2"
    # Bound private output even if a named file unexpectedly becomes huge.
    if [ "$bytes" -gt 33554432 ] || [ "$((total+bytes))" -gt 100663296 ]; then
        echo "SIZE_LIMIT $rel $bytes"; failed=1; return
    fi
    dest="$OUT/FILES/$label"
    if cp "$src" "$dest.part"; then
        after=$(checksum "$dest.part") || after=ERROR
        current=$(checksum "$src") || current=ERROR
        if [ "$before" = "$after" ] && [ "$before" = "$current" ]; then
            if mv "$dest.part" "$dest"; then
                echo "COPIED $before $rel FILES/$label"
                copied=$((copied+1)); total=$((total+bytes)); return
            fi
        fi
    fi
    rm -f "$dest.part"
    echo "COPY_FAILED $rel"; failed=1
}
# Strict allowlist; never copy certificates, keys, navigation data or logs.
for pair in boot:/proc/boot lib:/lib usr-lib:/usr/lib lib-dll:/lib/dll; do
    prefix="${pair%%:*}"; dir="${pair#*:}"
    for name in libc.so.2 ldqnx.so.2 libsocket.so libsocket.so.2 libsocket.so.3 libusbdi.so.2 libasound.so.2; do
        collect "$dir/$name" "$prefix-$name"
    done
done
collect /mnt/hbdebug/aap/libcicaa.so aap-libcicaa.so
collect /mnt/hbdebug/aap/AAPlugin.so aap-AAPlugin.so
collect /mnt/EFS_RO/Hmi/data/ro/Plugins/AAP/AAPlugin.so flash-AAPlugin.so
echo "COPIED_COUNT=$copied"
echo "COPIED_BYTES=$total"
echo "PROBE_EXECUTED=NO"
if [ "$failed" -ne 0 ]; then
    echo 'CIC-MMI-DIAG-1 PARTIAL'
    sync
    exit 4
fi
echo 'CIC-MMI-DIAG-1 END'
echo "${OUT##*/}" > "$BASE/DONE.TXT" || exit 5
sync
exit 0

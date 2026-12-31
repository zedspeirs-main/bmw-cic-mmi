#!/bin/ksh
# Read-only on head unit. All output is restricted to the prepared USB directory.
# No raw disk, EEPROM, VIN, pairing, credentials, process address-space or key dumps.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
USB="$1"
OUT="$USB/HMIOUT"
REG=/usr/Hmi/data/ro/Plugins
FLASH=/mnt/EFS_RO/Hmi/data/ro/Plugins
AA=/mnt/hbdebug/aap
CP=/mnt/hbdebug/cpl
[ -d "$OUT" ] && [ -f "$OUT/READY.TXT" ] && [ ! -L "$OUT" ] || exit 2
echo AUDIT_BEGIN
echo "USB_MOUNT=$USB"
uname -a
FAIL=0
# A fixed allowlist, never traverse arbitrary on-device files.
save() {
    SRC="$1"; DEST="$OUT/$2"
    if [ ! -f "$SRC" ]; then echo "MISSING=$SRC"; FAIL=$((FAIL+1)); return; fi
    if [ -L "$DEST" ]; then echo "UNSAFE_DEST=$2"; FAIL=$((FAIL+1)); return; fi
    if cp "$SRC" "$DEST" && sync && cmp "$SRC" "$DEST" >/dev/null 2>&1; then
        echo "COPIED=$2"
        ls -l "$DEST"
    else
        rm -f "$DEST"
        echo "COPY_FAILED=$2"
        FAIL=$((FAIL+1))
    fi
}
bounded() {
    "$@" &
    JOB=$!
    N=0
    while kill -0 "$JOB" 2>/dev/null && [ "$N" -lt 8 ]; do
        sleep 1
        N=$((N+1))
    done
    if kill -0 "$JOB" 2>/dev/null; then
        kill "$JOB" 2>/dev/null
        echo COMMAND_TIMEOUT
        return 1
    fi
    wait "$JOB"
}
slog_menu() {
    sloginfo 2>/dev/null |
        grep -i -e 'AAPlugin' -e 'CPPlugin' -e 'ManagedPluginApp'                 -e 'CLocalCommAdapter' -e 'CLocalPluginAppConnector'                 -e 'pluginAppConnector' -e 'DescFile' -e 'activateApp'                 -e 'registerApp' -e 'duplicate plugin' -e 'plugin registration'                 -e 'plugin app' -e 'RHMI.*error' -e 'RHMI.*fail'
}
echo REGISTRY_CHECK
ls -ld "$REG" "$FLASH" "$REG/AAP" "$REG/CPL"
ls -l "$REG"
for NAME in AAP/AAPlugin.manifest AAP/AAPlugin.xml AAP/AAPlugin.so CPL/CPPlugin.manifest CPL/CPPlugin.so; do
    if cmp "$REG/$NAME" "$FLASH/$NAME" >/dev/null 2>&1; then
        echo "LIVE_PATH_MATCH=$NAME"
    else
        echo "LIVE_PATH_MISMATCH=$NAME"
    fi
done
save "$REG/AAP/AAPlugin.manifest" AAPlugin.manifest
save "$REG/AAP/AAPlugin.xml" AAPlugin.xml
save "$REG/CPL/CPPlugin.manifest" CPPlugin.manifest
save "$CP/CPPlugin.xml" CPPlugin.xml
save "$REG/A4AApp/A4AApp.manifest" A4AApp.manifest
echo AA_BOOT_CHECKPOINTS_BEGIN
if [ -f "$AA/radio/hmi22.boot" ]; then
    ls -l "$AA/radio/hmi22.boot"
    grep -e '^HMI_' "$AA/radio/hmi22.boot" 2>/dev/null || :
fi
echo AA_BOOT_CHECKPOINTS_END
echo CP_MENU_CHECKPOINTS_BEGIN
if [ -f "$CP/logs/plugin.log" ]; then
    grep -e 'cpl.menu.' -e 'voice key: HmiMain' "$CP/logs/plugin.log" 2>/dev/null || :
fi
echo CP_MENU_CHECKPOINTS_END
echo AA_FILTERED_LOG_BEGIN
for L in "$AA/logs/plugin.log" "$AA/plugin.log"; do
    [ -f "$L" ] || continue
    grep -i -e 'HMI:' -e 'HMI_INIT' -e 'register' -e 'activateApp' -e 'DescFile' -e 'plugin start' "$L" 2>/dev/null || :
done
echo AA_FILTERED_LOG_END
echo PIDIN_HMI_BEGIN
bounded pidin -p HmiMain mem > "$OUT/HMIMAP.TXT" 2>&1
echo "PIDIN_EXIT=$?"
grep -e 'HmiMain' -e 'AAPlugin' -e 'CPPlugin' -e 'libAppFramework' -e 'libCoreFramework' "$OUT/HMIMAP.TXT" || :
echo PIDIN_HMI_END
echo SLOG_CAPTURE_BEGIN
# The filtered output only is saved; no complete system log on the stick.
bounded slog_menu > "$OUT/HMISLOG.TXT" 2>&1
echo "SLOG_EXIT=$?"
echo SLOG_CAPTURE_END
# Static executable and linker libraries only; no VIN-bearing fs0 image or runtime memory.
save /usr/Hmi/bin/HmiMain HmiMain
save /lib/dll/libAppFramework.A.so libAppFramework.A.so
save /lib/dll/libCoreFramework.A.so libCoreFramework.A.so
echo "COPY_FAILURES=$FAIL"
echo CIC_STORAGE_UNCHANGED=YES
echo REBOOT=NO
sync
echo AUDIT_COMPLETE=YES
exit 0

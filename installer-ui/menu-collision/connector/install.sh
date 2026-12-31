#!/bin/ksh
# Targeted manifest repair; known 0.2.16 + R4 CP only. No native binary changes.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
umask 077
MODE="$1"
REF="$2/MENUFIX"
FLASH=/mnt/EFS_RO
AAP="$FLASH/Hmi/data/ro/Plugins/AAP"
CPL="$FLASH/Hmi/data/ro/Plugins/CPL"
AAH=/mnt/hbdebug/aap
CPH=/mnt/hbdebug/cpl
MAN="$AAP/AAPlugin.manifest"
STAGE="$AAP/.AAPlugin.manifest.bmws-r2"
BACK="$AAH/AAPlugin.manifest.bmws-r2.original"
RW=0
DIRTY=0
OK=0
die() { echo "ERROR=$1"; exit 1; }
regular() { [ -f "$1" ] && [ ! -L "$1" ]; }
same() { regular "$1" && regular "$2" && cmp "$1" "$2" >/dev/null 2>&1; }
absent() { [ ! -e "$1" ] && [ ! -L "$1" ]; }
flash_rw() {
    mount -uw "$FLASH" || mount -u -w /dev/fs0p3 "$FLASH" || return 1
    RW=1
}
flash_ro() {
    sync
    mount -ur "$FLASH" || mount -u -r /dev/fs0p3 "$FLASH" || return 1
    RW=0
    sync
}
write_manifest() {
    if ! absent "$STAGE"; then
        same "$STAGE" "$REF/AA-0.manifest" || same "$STAGE" "$REF/AA-124.manifest" || return 1
        rm -f "$STAGE" || return 1
    fi
    cp "$1" "$STAGE" && chmod 555 "$STAGE" &&
       same "$STAGE" "$1" && sync &&
       mv -f "$STAGE" "$MAN" && same "$MAN" "$1" && sync
}
finish() {
    RC="$1"
    trap - EXIT
    trap '' HUP INT TERM
    if [ "$DIRTY" = 1 ] && [ "$OK" != 1 ]; then
        if [ "$RW" = 0 ]; then flash_rw || RC=3; fi
        if [ "$RW" = 1 ] && write_manifest "$REF/AA-$CURRENT.manifest"; then
            echo EMERGENCY_ROLLBACK=PASS
        else
            echo EMERGENCY_ROLLBACK=FAIL
            RC=3
        fi
    fi
    if [ "$RW" = 1 ]; then
        if flash_ro; then echo FLASH_READONLY=PASS
        else echo FLASH_READONLY=FAIL; RC=3; fi
    fi
    sync
    if [ "$OK" = 1 ] && [ "$RC" = 0 ]; then
        echo INSTALL_RESULT=PASS
        echo REBOOT_READY=YES
    fi
    echo "INSTALLER_EXIT=$RC"
    exit "$RC"
}
case "$MODE" in INSTALL|ROLLBACK) ;; *) die MODE;; esac
for D in "$AAP" "$CPL" "$AAH" "$CPH"; do
    [ -d "$D" ] && [ ! -L "$D" ] || die PATH
done
same "$AAP/AAPlugin.so" "$REF/AA-216.so" || die AA_BASELINE_NOT_216
same "$AAP/AAPlugin.xml" "$REF/AA-NEW.xml" || die AA_XML
same "$CPL/CPPlugin.so" "$REF/CPPlugin.so" || die CP_BINARY
same "$CPL/CPPlugin.manifest" "$REF/CPPlugin.manifest" || die CP_MANIFEST
same "$CPH/CPPlugin.xml" "$REF/CP-OLD.xml" || same "$CPH/CPPlugin.xml" "$REF/CP-NEW.xml" || die CP_XML
same "$CPH/bmws.owner" "$REF/OWNER" || die CP_OWNER
regular "$CPH/autostart.off" || die CP_AUTOSTART_ON
regular "$AAH/radio/autoconnect.off" || die AA_AUTOCONNECT_ON
absent "$AAH/autoconnect.on" || die AA_AUTOCONNECT_ON
if same "$MAN" "$REF/AA-0.manifest"; then CURRENT=0
elif same "$MAN" "$REF/AA-124.manifest"; then CURRENT=124
else die AA_MANIFEST_UNKNOWN
fi
echo "AA_CONNECTOR_BEFORE=$CURRENT"
echo CP_CONNECTOR=137
if ! absent "$BACK"; then same "$BACK" "$REF/AA-0.manifest" || die BACKUP_CONFLICT; fi
if ! absent "$STAGE"; then
    same "$STAGE" "$REF/AA-0.manifest" || same "$STAGE" "$REF/AA-124.manifest" || die STAGE_UNKNOWN
fi
if [ "$MODE" = INSTALL ]; then TARGET=124; else TARGET=0; fi
# Do not change any original BMW plugin. Report possible existing factory 124.
for F in "$FLASH"/Hmi/data/ro/Plugins/*/*.manifest; do
    [ "$F" = "$MAN" ] && continue
    regular "$F" || continue
    if grep '<id>[ ]*124[ ]*</id>' "$F" >/dev/null 2>&1; then
        echo "OTHER_MANIFEST_ID124=$F"
    fi
done
echo CP_MENU_LOG_BEGIN
if regular "$CPH/logs/plugin.log"; then
    grep -e 'cpl.menu.' -e 'voice key: HmiMain' "$CPH/logs/plugin.log" 2>/dev/null || :
fi
echo CP_MENU_LOG_END
if [ "$CURRENT" = "$TARGET" ] && absent "$STAGE"; then
    echo AA_CONNECTOR_ALREADY_SET=YES
    echo INSTALL_RESULT=PASS
    exit 0
fi
N=0; IDLE=0
while [ "$N" -lt 30 ]; do
    PROCS=$(pidin arg 2>/dev/null) || die PROCESS_QUERY_FAILED
    case "$PROCS" in *procnto*) ;; *) die PROCESS_QUERY_INCOMPLETE;; esac
    case "$PROCS" in *cic_radio_provider*|*cic_radio_supervisor*|*cic_radio_pair*|*cicaalive*) IDLE=0;; *) IDLE=$((IDLE+1));; esac
    [ "$IDLE" -ge 3 ] && break
    N=$((N+1)); sleep 1 || die WAIT_FAILED
done
[ "$IDLE" -ge 3 ] || die PROJECTION_BUSY
echo PROJECTION_IDLE=PASS
if absent "$BACK"; then
    (set -C; cat "$REF/AA-0.manifest" > "$BACK") || die BACKUP_WRITE
    chmod 600 "$BACK" || die BACKUP_MODE
    sync
fi
same "$BACK" "$REF/AA-0.manifest" || die BACKUP_VERIFY
echo BACKUP=PASS
trap 'finish $?' EXIT
trap 'exit 1' HUP INT TERM
flash_rw || die FLASH_RW
DIRTY=1
write_manifest "$REF/AA-$TARGET.manifest" || die MANIFEST_UPDATE
flash_ro || die FLASH_RO
echo FLASH_READONLY=PASS
same "$MAN" "$REF/AA-$TARGET.manifest" || die MANIFEST_VERIFY
same "$AAP/AAPlugin.so" "$REF/AA-216.so" || die AA_BINARY_VERIFY
same "$CPL/CPPlugin.so" "$REF/CPPlugin.so" || die CP_BINARY_VERIFY
echo "AA_CONNECTOR_AFTER=$TARGET"
echo AA_BINARY_UNCHANGED=YES
echo CP_BINARY_UNCHANGED=YES
echo CP_MENU_UNCHANGED=YES
OK=1
exit 0

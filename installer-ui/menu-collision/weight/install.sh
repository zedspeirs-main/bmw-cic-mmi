#!/bin/ksh
# Menu ordering experiment only; no flash, runtime or bonding changes.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
MODE="$1"
REF="$2/MENUFIX"
AAP=/mnt/EFS_RO/Hmi/data/ro/Plugins/AAP
CPL=/mnt/EFS_RO/Hmi/data/ro/Plugins/CPL
AAH=/mnt/hbdebug/aap
CPH=/mnt/hbdebug/cpl
XML="$CPH/CPPlugin.xml"
BACKUP="$CPH/CPPlugin.xml.bmws-menu-original"
STAGE="$CPH/.CPPlugin.xml.bmws-menu-stage"
die() { echo "ERROR=$1"; exit 1; }
regular() { [ -f "$1" ] && [ ! -L "$1" ]; }
same() { regular "$1" && regular "$2" && cmp "$1" "$2" >/dev/null 2>&1; }
absent() { [ ! -e "$1" ] && [ ! -L "$1" ]; }
case "$MODE" in INSTALL|ROLLBACK) ;; *) die MODE;; esac
for D in "$AAP" "$CPL" "$AAH" "$CPH"; do
    [ -d "$D" ] && [ ! -L "$D" ] || die PATH
done
same "$AAP/AAPlugin.so" "$REF/AA-216.so" || die AA_BASELINE_NOT_216
same "$AAP/AAPlugin.manifest" "$REF/AA.manifest" || die AA_MANIFEST
same "$AAP/AAPlugin.xml" "$REF/AA-NEW.xml" || die AA_XML
same "$CPL/CPPlugin.so" "$REF/CPPlugin.so" || die CP_BINARY
same "$CPL/CPPlugin.manifest" "$REF/CPPlugin.manifest" || die CP_MANIFEST
same "$CPH/bmws.owner" "$REF/OWNER" || die CP_OWNER
regular "$CPH/autostart.off" || die CP_AUTOSTART_ON
regular "$AAH/radio/autoconnect.off" || die AA_AUTOCONNECT_ON
absent "$AAH/autoconnect.on" || die AA_AUTOCONNECT_ON
if same "$XML" "$REF/CP-OLD.xml"; then CURRENT=OLD
elif same "$XML" "$REF/CP-NEW.xml"; then CURRENT=NEW
else die CP_XML_UNKNOWN
fi
echo "CURRENT_XML=$CURRENT"
if ! absent "$BACKUP"; then same "$BACKUP" "$REF/CP-OLD.xml" || die BACKUP_CONFLICT; fi
absent "$STAGE" || die STAGE_EXISTS
if [ "$MODE" = INSTALL ]; then TARGET=NEW; else TARGET=OLD; fi
# Collect only bounded, relevant boot logging (no credentials or bond files).
echo CP_BOOT_LOG_BEGIN
if regular "$CPH/logs/plugin.log"; then
    grep -i -e 'create' -e 'profile' -e 'handler remembered' -e 'corrupt install' -e 'auto-open' "$CPH/logs/plugin.log" 2>/dev/null || :
fi
echo CP_BOOT_LOG_END
if [ "$CURRENT" = "$TARGET" ]; then echo MENU_XML_ALREADY_SET=YES; echo INSTALL_RESULT=PASS; exit 0; fi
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
if [ "$MODE" = INSTALL ] && absent "$BACKUP"; then
    (set -C; cat "$XML" > "$BACKUP") || die BACKUP_WRITE
    chmod 600 "$BACKUP" || die BACKUP_MODE
    same "$BACKUP" "$REF/CP-OLD.xml" || die BACKUP_VERIFY
    sync
fi
same "$BACKUP" "$REF/CP-OLD.xml" || die BACKUP_REQUIRED
trap 'rm -f "$STAGE"' 0
trap 'exit 1' 1 2 15
(set -C; cat "$REF/CP-$TARGET.xml" > "$STAGE") || die STAGE_WRITE
chmod 644 "$STAGE" || die STAGE_MODE
same "$STAGE" "$REF/CP-$TARGET.xml" || die STAGE_VERIFY
sync
mv -f "$STAGE" "$XML" || die XML_RENAME
same "$XML" "$REF/CP-$TARGET.xml" || die XML_VERIFY
sync
echo "CP_MENU_XML=$TARGET"
echo AA_BINARY_UNCHANGED=YES
echo CP_BINARY_UNCHANGED=YES
echo FLASH_NOT_TOUCHED=YES
echo INSTALL_RESULT=PASS
echo REBOOT_READY=YES
exit 0

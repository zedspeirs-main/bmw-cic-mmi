#!/bin/ksh
# HMI-only 0.2.15 -> 0.2.16 update. No radio writes, no seed or pair changes.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
MODE="$1"
USB="$2"
PKG="$USB/CICMMI216"
FLASH=/mnt/EFS_RO
TARGET="$FLASH/Hmi/data/ro/Plugins/AAP"
HDD=/mnt/hbdebug/aap
RADIO="$HDD/radio"
LIVE="$TARGET/AAPlugin.so"
STAGE="$TARGET/.AAPlugin.so.cicmmi216.new"
OLD="$PKG/BASE215/AAPlugin.so"
NEW="$PKG/NEXT/AAPlugin.so"
BACK="$PKG/BACKUP/AAPlugin.so"
RW=0
STAGING=0
COMMITTING=0
SUCCESS=0
CURRENT=""
PREVIOUS=""
say() { echo "$*"; }
die() { say "ERROR=$*"; exit 1; }
regular() { [ -f "$1" ] && [ ! -L "$1" ]; }
same() { regular "$1" && regular "$2" && cmp "$1" "$2" >/dev/null 2>&1; }
flash_rw() {
    mount -uw "$FLASH" || mount -u -w /dev/fs0p3 "$FLASH" || return 1
    RW=1
}
flash_ro() {
    [ "$RW" = 1 ] || return 0
    sync
    mount -ur "$FLASH" || mount -u -r /dev/fs0p3 "$FLASH" || return 1
    RW=0
    sync
}
stage_file() {
    # The previous staged file is chmod 555; remove our own stage before
    # emergency restaging rather than depending on root overwrite semantics.
    if [ "$STAGING" = 1 ]; then rm -f "$STAGE" || return 1; fi
    STAGING=1
    cp "$1" "$STAGE" && same "$1" "$STAGE" && chmod 555 "$STAGE" && sync
}
commit_file() {
    mv -f "$STAGE" "$LIVE" && same "$1" "$LIVE" && sync
}
finish() {
    RC="$1"
    trap - EXIT
    trap '' HUP INT TERM
    if [ "$COMMITTING" = 1 ] && [ "$SUCCESS" != 1 ]; then
        if [ -n "$PREVIOUS" ] && stage_file "$PREVIOUS" && commit_file "$PREVIOUS"; then
            say "EMERGENCY_ROLLBACK=PASS"
        else
            say "EMERGENCY_ROLLBACK=FAIL"
            RC=2
        fi
    fi
    if [ "$STAGING" = 1 ]; then rm -f "$STAGE" || RC=3; fi
    if ! flash_ro; then say "FLASH_READONLY=FAIL"; RC=4; fi
    sync
    say "ALPHA_EXIT=$RC"
    exit "$RC"
}
trap 'finish $?' EXIT
trap 'exit 1' HUP INT TERM

case "$MODE" in CHECK|INSTALL|ROLLBACK) ;; *) die "INVALID_MODE";; esac
[ -d "$PKG" ] && [ ! -L "$PKG" ] && [ -d "$TARGET" ] && [ ! -L "$TARGET" ] || die "MISSING_PATH"
for ALT in /mnt/hbuser/*/ro/Plugins/AAP/AAPlugin.xml; do
    [ ! -f "$ALT" ] || die "ALTERNATE_HMI_PRESENT"
done
regular "$OLD" && regular "$NEW" && [ -s "$OLD" ] && [ -s "$NEW" ] || die "MISSING_PAYLOAD"
cmp "$OLD" "$NEW" >/dev/null 2>&1 && die "IDENTICAL_PAYLOADS"
same "$TARGET/AAPlugin.xml" "$PKG/BASE215/AAPlugin.xml" || die "XML_MISMATCH"
same "$TARGET/AAPlugin.manifest" "$PKG/BASE215/AAPlugin.manifest" || die "MANIFEST_MISMATCH"
for F in libcicaa.so cicaalive dspload; do
    same "$HDD/$F" "$PKG/RUNTIME/$F" || die "BASELINE_RUNTIME_MISMATCH:$F"
done
[ -s "$HDD/dvd_dm642_aa.bin" ] || die "DSP_IMAGE_MISSING"
if [ -e "$RADIO/backend21.on" ] || [ -L "$RADIO/backend21.on" ]; then
    regular "$RADIO/backend21.on" || die "RADIO_MARKER_INVALID"
    read ENABLED < "$RADIO/backend21.on"
    [ "$ENABLED" = ENABLED ] || die "RADIO_MARKER_INVALID"
    for F in ALPHA.ID libcicaa.launch214.so cic_radio_provider212 cic_radio_supervisor212 cic_radio_pair_ui213 pair21.sh firmware/rtl8821c_config.bin firmware/rtl8821c_fw.bin firmware/rtw8821c_fw.bin; do
        same "$RADIO/$F" "$PKG/RADIO/$F" || die "RADIO_MISMATCH:$F"
    done
    say "RADIO214=UNCHANGED"
else
    say "RADIO214=DISABLED_UNCHANGED"
fi
if same "$LIVE" "$OLD"; then CURRENT=215; PREVIOUS="$OLD"
elif same "$LIVE" "$NEW"; then CURRENT=216; PREVIOUS="$NEW"
else die "UNKNOWN_HMI_USE_215_RECOVERY"; fi
say "INSTALLED=$CURRENT"
if [ -e "$STAGE" ] || [ -L "$STAGE" ]; then
    [ "$MODE" = ROLLBACK ] && regular "$STAGE" || die "STALE_STAGE_USE_ROLLBACK"
fi
[ -d "$PKG/BACKUP" ] && [ ! -L "$PKG/BACKUP" ] || die "BACKUP_DIR_INVALID"
if [ -e "$BACK" ] || [ -L "$BACK" ]; then
    same "$BACK" "$OLD" || die "BACKUP_CONFLICT"
fi
if [ "$MODE" = CHECK ]; then say "PREFLIGHT=PASS"; exit 0; fi
# A fresh pendrive is sufficient: the exact previous known binary is bundled.
if [ ! -e "$BACK" ]; then
    cp "$OLD" "$BACK" && same "$BACK" "$OLD" && sync || die "BACKUP_FAILED"
fi
say "BACKUP=PASS"
if [ "$MODE" = INSTALL ]; then SOURCE="$NEW"; else SOURCE="$OLD"; fi
if same "$LIVE" "$SOURCE" && [ ! -e "$STAGE" ] && [ ! -L "$STAGE" ]; then
    say "NO_CHANGE=YES"
    say "${MODE}_RESULT=PASS"
    exit 0
fi
flash_rw || die "FLASH_RW_FAILED"
if [ -e "$STAGE" ]; then STAGING=1; rm -f "$STAGE" || die "STALE_STAGE_CLEANUP"; fi
stage_file "$SOURCE" || die "STAGE_FAILED"
COMMITTING=1
commit_file "$SOURCE" || die "COMMIT_FAILED"
SUCCESS=1
COMMITTING=0
STAGING=0
flash_ro || die "FLASH_RO_FAILED"
say "FLASH_READONLY=PASS"
say "${MODE}_RESULT=PASS"
say "CIC_RESTART_READY"
exit 0

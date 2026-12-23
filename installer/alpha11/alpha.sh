#!/bin/ksh
# Exact-baseline HMI-only alpha. No firmware image, backend, DSP, key or manifest edits.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
MODE="$1"
USB="$2"
ROOT=""
PKG="$USB/CICMMI11"
BASE="$PKG/BASE"
NEXT="$PKG/NEXT"
BACK="$PKG/BACKUP"
FLASH="$ROOT/mnt/EFS_RO"
TARGET="$FLASH/Hmi/data/ro/Plugins/AAP"
HDD="$ROOT/mnt/hbdebug/aap"
RW=0
STAGING=0
RECOVERY_STAGE=0
COMMITTING=0
SUCCESS=0
FILES="AAPlugin.so AAPlugin.xml"

say() { echo "$*"; }
die() { say "ERROR=$*"; exit 1; }
same() { [ -f "$1" ] && [ -f "$2" ] && [ ! -L "$1" ] && [ ! -L "$2" ] && cmp "$1" "$2" >/dev/null 2>&1; }
flush() { sync; }
flash_rw() {
    mount -uw "$FLASH" || mount -u -w /dev/fs0p3 "$FLASH" || return 1
    RW=1
}
flash_ro() {
    [ "$RW" = 1 ] || return 0
    flush
    mount -ur "$FLASH" || mount -u -r /dev/fs0p3 "$FLASH" || return 1
    RW=0
    flush
}
clean_stages() {
    [ "$STAGING" = 1 ] || return 0
    for F in $FILES; do rm -f "$TARGET/.$F.cicmmi.new" || return 1; done
    STAGING=0
}
stage_all() {
    STAGING=1
    for F in $FILES; do
        cp "$1/$F" "$TARGET/.$F.cicmmi.new" &&
        same "$1/$F" "$TARGET/.$F.cicmmi.new" &&
        chmod 555 "$TARGET/.$F.cicmmi.new" || return 1
    done
    flush
}
commit_all() {
    for F in $FILES; do
        mv -f "$TARGET/.$F.cicmmi.new" "$TARGET/$F" &&
        same "$1/$F" "$TARGET/$F" || return 1
    done
    flush
}
restore_all() {
    for F in $FILES; do same "$BACK/$F" "$BASE/$F" || return 1; done
    clean_stages && stage_all "$BACK" && commit_all "$BACK"
}
finish() {
    RC="$1"
    trap '' HUP INT TERM
    if [ "$COMMITTING" = 1 ] && [ "$SUCCESS" != 1 ]; then
        if restore_all; then say "EMERGENCY_ROLLBACK=PASS"; else say "EMERGENCY_ROLLBACK=FAIL"; RC=2; fi
    fi
    clean_stages || RC=3
    if ! flash_ro; then say "FLASH_READONLY=FAIL"; RC=4; fi
    flush
    say "ALPHA_EXIT=$RC"
    exit "$RC"
}
trap 'finish $?' EXIT
trap 'exit 1' HUP INT TERM

# Explicit log collection excludes GPS, credentials and raw phone logs.
if [ "$MODE" = LOGS ]; then
    LOG="$HDD/logs/plugin.log"
    [ -f "$LOG" ] || die "ENABLE_LOGGING_IN_MMI"
    while IFS= read -r LINE; do
        case "$LINE" in
            "AA focus gained "*|"AA page visible "*|"main page focus event"|"display ON"|"display OFF"|"display start unconfirmed -> retry"|"AA video -> start display"|"user left AA -> stop display"|"AA exit -> stop display"|"focus back -> resume AA display"|"focus lost -> leave AA display"|"visible -> resume AA display"|"hidden -> leave AA display"|"key -> resume AA display"|"autoconnect"|"current source="*|"Video screen busy with another source"|"Close not confirmed."*|"The CIC refused the close."*|"Timeout preparing the video;"*) say "$LINE";;
        esac
    done < "$LOG"
    exit 0
fi
case "$MODE" in CHECK|INSTALL|ROLLBACK) ;; *) die "INVALID_MODE";; esac
[ -d "$TARGET" ] && [ -d "$BACK" ] || die "MISSING_PATH"
# Refuse the alternate HMI installation rather than update unidentified copies.
for ALT in "$ROOT"/mnt/hbuser/*/ro/Plugins/AAP/AAPlugin.xml; do
    [ ! -f "$ALT" ] || die "ALTERNATE_HMI_PRESENT:$ALT"
done
for F in libcicaa.so cicaalive dspload; do
    same "$HDD/$F" "$BASE/$F" || die "BASELINE_RUNTIME_MISMATCH:$F"
    say "BASELINE_OK=$F"
done
same "$TARGET/AAPlugin.manifest" "$BASE/AAPlugin.manifest" || die "BASELINE_MANIFEST_MISMATCH"
[ -s "$HDD/dvd_dm642_aa.bin" ] || die "DSP_IMAGE_MISSING"
for F in $FILES; do
    [ -s "$NEXT/$F" ] && [ ! -L "$NEXT/$F" ] || die "MISSING_CANDIDATE:$F"
    if [ -e "$TARGET/.$F.cicmmi.new" ] || [ -L "$TARGET/.$F.cicmmi.new" ]; then
        [ "$MODE" = ROLLBACK ] && [ -f "$TARGET/.$F.cicmmi.new" ] &&
        [ ! -L "$TARGET/.$F.cicmmi.new" ] || die "STALE_STAGE:$F"
        RECOVERY_STAGE=1
    fi
    if same "$TARGET/$F" "$BASE/$F"; then say "INSTALLED_BASE=$F"
    elif same "$TARGET/$F" "$NEXT/$F"; then say "INSTALLED_ALPHA=$F"
    elif [ "$MODE" = ROLLBACK ] && [ ! -e "$TARGET/$F" ] && [ ! -L "$TARGET/$F" ]; then say "MISSING_DURING_RECOVERY=$F"
    else die "UNKNOWN_INSTALLED_FILE:$F"; fi
done
if [ "$MODE" = CHECK ]; then
    say "PREFLIGHT=PASS"
    SUCCESS=1
    exit 0
fi
if [ "$MODE" = INSTALL ]; then
    for F in $FILES; do
        same "$TARGET/$F" "$BASE/$F" || die "INSTALL_REQUIRES_BASELINE:$F"
        if [ -e "$BACK/$F" ] || [ -L "$BACK/$F" ]; then
            same "$BACK/$F" "$BASE/$F" || die "BACKUP_CONFLICT:$F"
        else
            cp "$TARGET/$F" "$BACK/$F" && same "$BACK/$F" "$BASE/$F" || die "BACKUP_FAILED:$F"
        fi
    done
    flush || die "BACKUP_SYNC_FAILED"
    say "BACKUP=PASS"
    SOURCE="$NEXT"
else
    for F in $FILES; do same "$BACK/$F" "$BASE/$F" || die "ROLLBACK_BACKUP_INVALID:$F"; done
    SOURCE="$BACK"
fi
# No writes to flash until all baseline checks and the USB backup pass.
df -k "$FLASH" 2>/dev/null
flash_rw || die "FLASH_RW_FAILED"
if [ "$RECOVERY_STAGE" = 1 ]; then STAGING=1; clean_stages || die "RECOVERY_CLEANUP_FAILED"; fi
stage_all "$SOURCE" || die "STAGE_FAILED"
COMMITTING=1
commit_all "$SOURCE" || die "COMMIT_FAILED"
SUCCESS=1
COMMITTING=0
clean_stages || die "STAGE_CLEANUP_FAILED"
flash_ro || die "FLASH_RO_FAILED"
say "FLASH_READONLY=PASS"
say "${MODE}_RESULT=PASS"
say "MANUAL_CIC_RESTART_REQUIRED"
exit 0

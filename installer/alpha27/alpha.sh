#!/bin/ksh
# Side-by-side native candidate; original wired backend remains untouched.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
MODE="$1"
USB="$2"
ROOT=""
PKG="$USB/CICMMI27"
BASE="$PKG/BASE"
NEXT="$PKG/NEXT"
BACK="$PKG/BACKUP"
FLASH="$ROOT/mnt/EFS_RO"
TARGET="$FLASH/Hmi/data/ro/Plugins/AAP"
HDD="$ROOT/mnt/hbdebug/aap"
RADIO="$HDD/radio"
RW=0
STAGING=0
RECOVERY_STAGE=0
COMMITTING=0
SUCCESS=0
FILES="AAPlugin.so AAPlugin.xml"
TMP_LOADER="$ROOT/tmp/cicmmi27-loader.$$"
LOADER_CREATED=0
NATIVE_OK=0
RECOVERY_REF=0
CURRENT=""
BACK_MATCH=""
RECOVERY_SOURCE=""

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
    [ "$LOADER_CREATED" != 1 ] || rm -f "$TMP_LOADER"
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
    # Only export fixed state names and known status lines, never bond contents.
    for F in backend21.on ready.on hmi22.auto autoconnect.off usb.only wireless.only; do
        if [ -f "$RADIO/$F" ]; then say "MARKER:$F=YES"; else say "MARKER:$F=NO"; fi
    done
    if [ -s "$RADIO/bonds/bt_bonds.txt" ]; then say "BOND_RECORD=YES"; else say "BOND_RECORD=NO"; fi
    if [ -f "$HDD/logs.on" ]; then say "LOGGING=ON"; else say "LOGGING=OFF"; fi
    if [ -f "$HDD/logs/cicaa.log" ]; then
        while IFS= read -r LINE; do
            MSG="${LINE#*] }"
            case "$MSG" in
                "STATUS Starting wireless radio..."|"STATUS Waiting for wireless Android Auto..."|"STATUS Wireless connection failed"|"STATUS Wireless cleanup failed"|"STATUS Waiting for phone on USB..."|"STATUS Waiting for phone or wireless adapter..."|"STATUS No phone"|"STATUS AA certificate missing"|"STATUS Session ended"|"STATUS Session ended with error"|"RESULT Wireless bootstrap failed ("*")"*|"RESULT Wireless radio launcher failed"|"RESULT Radio start failed ("*")"|"RESULT Radio cleanup uncertain; restart required"|"RESULT No eligible transport"|"RESULT no Android Auto phone detected"|"USB usbd_connect rc="*) say "$MSG";;
            esac
        done < "$HDD/logs/cicaa.log"
    else say "BACKEND_LOG=MISSING"; fi
    for F in H27.TXT S27.TXT P27.TXT; do
        if [ -f "$RADIO/$F" ]; then
            V=$(cat "$RADIO/$F")
            case "$V" in *[!0-9/-]*|"") ;; *) say "$F=$V";; esac
        fi
    done
    LOG="$HDD/logs/plugin.log"
    if [ -f "$RADIO/hmi22.boot" ]; then
        while IFS= read -r LINE; do
            case "$LINE" in HMI_CREATE_ENTER|HMI_APP_ALLOCATED|HMI_HANDLERS_READY|HMI_INIT_DONE|HMI_PAGE_FOCUS) say "$LINE";; esac
        done < "$RADIO/hmi22.boot"
    else say "HMI_BOOT_TRACE=MISSING"; fi
    [ -f "$LOG" ] || { say "PLUGIN_LOG=MISSING"; exit 0; }
    while IFS= read -r LINE; do
        case "$LINE" in
            "AA focus gained "*|"AA page visible "*|"main page focus event"|"display ON"|"display OFF"|"display start unconfirmed -> retry"|"AA video -> start display"|"user left AA -> stop display"|"AA exit -> stop display"|"focus back -> resume AA display"|"focus lost -> leave AA display"|"visible -> resume AA display"|"hidden -> leave AA display"|"key -> resume AA display"|"autoconnect"|"pairing "*|"current source="*|"Video screen busy with another source"|"Close not confirmed."*|"The CIC refused the close."*|"Timeout preparing the video;"*) say "$LINE";;
        esac
    done < "$LOG"
    exit 0
fi
case "$MODE" in CHECK|INSTALL|ROLLBACK|NATIVE|LEGACY) ;; *) die "INVALID_MODE";; esac
[ -d "$TARGET" ] && [ -d "$PKG" ] || die "MISSING_PATH"
[ ! -L "$BACK" ] || die "BACKUP_PATH_INVALID"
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
# The original backend and manifest have already been checked above.
# Recognize the installed HMI independently of any old USB stick.
# A known broken/new HMI can be recovered using the bundled working BASE10.
pair_same() { same "$1/AAPlugin.so" "$2/AAPlugin.so" && same "$1/AAPlugin.xml" "$2/AAPlugin.xml"; }
for C in BASE BASE10 BASE20 BASE21 BASE22 BASE24 BASE25 BASE26 NEXT; do
    if pair_same "$TARGET" "$PKG/$C"; then CURRENT="$C"; break; fi
done
for C in BASE BASE10 BASE20; do
    if pair_same "$BACK" "$PKG/$C"; then BACK_MATCH="$C"; break; fi
done
case "$CURRENT" in
    BASE|BASE10|BASE20)
        MATCH="$CURRENT"; RECOVERY_SOURCE="$TARGET";;
    BASE21|BASE22|BASE24|BASE25|BASE26|NEXT)
        MATCH="${BACK_MATCH:-BASE10}"; RECOVERY_REF=1
        RECOVERY_SOURCE="$PKG/$MATCH";;
    "")
        # Interrupted updates are recoverable only with a verified backup.
        [ "$MODE" = ROLLBACK ] && [ -n "$BACK_MATCH" ] || die "UNKNOWN_PREVIOUS_ALPHA"
        MATCH="$BACK_MATCH"; RECOVERY_REF=1; RECOVERY_SOURCE="$BACK";;
esac
BASE="$PKG/$MATCH"
say "INSTALLED_VERSION=${CURRENT:-PARTIAL}"
say "PREVIOUS=$MATCH"
for F in $FILES; do
    [ -s "$NEXT/$F" ] && [ ! -L "$NEXT/$F" ] || die "MISSING_CANDIDATE:$F"
    if [ -e "$TARGET/.$F.cicmmi.new" ] || [ -L "$TARGET/.$F.cicmmi.new" ]; then
        [ "$MODE" = ROLLBACK ] && [ -f "$TARGET/.$F.cicmmi.new" ] &&
        [ ! -L "$TARGET/.$F.cicmmi.new" ] || die "STALE_STAGE:$F"
        RECOVERY_STAGE=1
    fi
    if [ -n "$CURRENT" ] && same "$TARGET/$F" "$PKG/$CURRENT/$F"; then say "INSTALLED_KNOWN=$F"
    elif same "$TARGET/$F" "$BASE/$F" || same "$TARGET/$F" "$NEXT/$F" || same "$TARGET/$F" "$PKG/BASE21/$F" || same "$TARGET/$F" "$PKG/BASE22/$F" || same "$TARGET/$F" "$PKG/BASE24/$F" || same "$TARGET/$F" "$PKG/BASE25/$F" || same "$TARGET/$F" "$PKG/BASE26/$F"; then say "INSTALLED_KNOWN=$F"
    elif [ "$MODE" = ROLLBACK ] && [ ! -e "$TARGET/$F" ] && [ ! -L "$TARGET/$F" ]; then say "MISSING_DURING_RECOVERY=$F"
    else die "UNKNOWN_INSTALLED_FILE:$F"; fi
done
# Backup generation is done only for an actual install/rollback. Never
# overwrite conflicting backups. A bundled reference is clearly labelled.
ensure_backup() {
    if [ ! -e "$BACK" ]; then mkdir "$BACK" || die "BACKUP_DIR_FAILED"; fi
    [ -d "$BACK" ] && [ ! -L "$BACK" ] || die "BACKUP_PATH_INVALID"
    for F in $FILES; do
        same "$RECOVERY_SOURCE/$F" "$BASE/$F" || die "RECOVERY_SOURCE_INVALID:$F"
        if [ -e "$BACK/$F" ] || [ -L "$BACK/$F" ]; then
            same "$BACK/$F" "$BASE/$F" || die "BACKUP_CONFLICT:$F"
        fi
    done
    for F in $FILES; do
        if [ ! -e "$BACK/$F" ]; then
            cp "$RECOVERY_SOURCE/$F" "$BACK/$F" && same "$BACK/$F" "$BASE/$F" || die "BACKUP_FAILED:$F"
        fi
    done
    flush || die "BACKUP_SYNC_FAILED"
    if [ "$RECOVERY_REF" = 1 ]; then
        if [ -n "$BACK_MATCH" ]; then say "BACKUP_SOURCE=VERIFIED_USB"
        else say "BACKUP_SOURCE=BUNDLED_$MATCH"; fi
    else say "BACKUP_SOURCE=INSTALLED_HMI"; fi
    say "BACKUP=PASS"
}
native_stage() {
    # Never overwrite an existing unrelated directory or seed.
    if [ -e "$RADIO" ] || [ -L "$RADIO" ]; then
        [ -d "$RADIO" ] && [ ! -L "$RADIO" ] && same "$RADIO/ALPHA.ID" "$PKG/RADIO.ID" || return 1
    else
        (umask 077; mkdir "$RADIO") && cp "$PKG/RADIO.ID" "$RADIO/ALPHA.ID" || return 1
    fi
    [ ! -L "$RADIO/backend21.on" ] || return 1
    if [ -e "$RADIO/backend21.on" ]; then
        [ -f "$RADIO/backend21.on" ] || return 1
        read ENABLED < "$RADIO/backend21.on"
        [ "$ENABLED" = ENABLED ] || return 1
    fi
    chmod 700 "$RADIO" || return 1
    for D in firmware bonds; do
        if [ -e "$RADIO/$D" ] || [ -L "$RADIO/$D" ]; then
            [ -d "$RADIO/$D" ] && [ ! -L "$RADIO/$D" ] || return 1
        else mkdir "$RADIO/$D" || return 1; fi
        chmod 700 "$RADIO/$D" || return 1
    done
    for F in libcicaa.launch27.so cic_radio_provider27 cic_radio_supervisor27 cic_radio_pair_ui pair21.sh firmware/rtl8821c_config.bin firmware/rtl8821c_fw.bin firmware/rtw8821c_fw.bin; do
        [ -s "$PKG/RADIO/$F" ] || return 1
        if [ -e "$RADIO/$F" ] || [ -L "$RADIO/$F" ]; then
            same "$PKG/RADIO/$F" "$RADIO/$F" || return 1
        else
            cp "$PKG/RADIO/$F" "$RADIO/$F" && same "$PKG/RADIO/$F" "$RADIO/$F" || return 1
        fi
        chmod 500 "$RADIO/$F" || return 1
    done
    # Seed is provided by the user's trusted computer, never in the release.
    if [ ! -e "$RADIO/entropy.bin" ] && [ ! -L "$RADIO/entropy.bin" ]; then
        [ -f "$PKG/SEED.BIN" ] && [ ! -L "$PKG/SEED.BIN" ] || { say "NATIVE_SEED=MISSING"; return 1; }
        set -- $(ls -l "$PKG/SEED.BIN")
        [ "$5" = 32 ] || return 1
        (umask 077; cp "$PKG/SEED.BIN" "$RADIO/entropy.bin") &&
        chmod 600 "$RADIO/entropy.bin" &&
        same "$PKG/SEED.BIN" "$RADIO/entropy.bin" || return 1
        flush || return 1
        rm -f "$PKG/SEED.BIN" || return 1
        flush
    else
        [ -f "$RADIO/entropy.bin" ] && [ ! -L "$RADIO/entropy.bin" ] || return 1
        [ ! -e "$PKG/SEED.BIN" ] || { say "NATIVE_SEED=ALREADY_PROVISIONED"; return 1; }
    fi
    set -- $(ls -l "$RADIO/entropy.bin")
    [ "$5" = 32 ] && [ "$1" = "-rw-------" ] || { say "NATIVE_SEED=INVALID_ATTRIBUTES"; return 1; }
    [ ! -e "$TMP_LOADER" ] && [ ! -L "$TMP_LOADER" ] || return 1
    LOADER_CREATED=1
    cp "$PKG/cic-loader" "$TMP_LOADER" && same "$PKG/cic-loader" "$TMP_LOADER" &&
        chmod 700 "$TMP_LOADER" || return 1
    "$TMP_LOADER" "$RADIO/libcicaa.launch27.so" || return 1
    # No arguments: usage exit, no radio attachment.
    "$RADIO/cic_radio_supervisor27"; [ "$?" = 2 ] || return 1
    "$RADIO/cic_radio_provider27"; [ "$?" = 2 ] || return 1
    "$RADIO/cic_radio_pair_ui"; [ "$?" = 2 ] || return 1
    say "RADIO_PROCESS_LOADER=PASS"
    NATIVE_OK=1
}
activate_native() {
    [ "$NATIVE_OK" = 1 ] || return 1
    [ ! -L "$RADIO/backend21.on" ] || return 1
    if [ ! -e "$RADIO/backend21.on" ]; then
        (umask 077; echo ENABLED > "$RADIO/backend21.on") || return 1
    fi
    flush
    say "NATIVE_BACKEND=ENABLED"
    if [ -f "$RADIO/ready.on" ]; then say "WIRELESS=EXISTING_PAIRING"; else say "WIRELESS=PAIRING_IN_MENU"; fi
}
if [ "$MODE" = LEGACY ]; then
    [ -d "$RADIO" ] && [ ! -L "$RADIO" ] && same "$RADIO/ALPHA.ID" "$PKG/RADIO.ID" || die "RADIO_DIRECTORY_UNKNOWN"
    rm -f "$RADIO/backend21.on" "$RADIO/hmi22.auto" || die "RADIO_DISABLE_FAILED"
    flush
    say "LEGACY_RESULT=PASS"
    say "CIC_RESTART_READY"
    exit 0
fi
if [ "$MODE" = NATIVE ]; then
    for F in $FILES; do same "$TARGET/$F" "$NEXT/$F" || die "INSTALL_HMI_FIRST"; done
    native_stage && activate_native || die "NATIVE_GATE_FAILED"
    say "NATIVE_RESULT=PASS"
    say "CIC_RESTART_READY"
    exit 0
fi
if [ "$MODE" = CHECK ]; then
    say "PREFLIGHT=PASS"
    SUCCESS=1
    exit 0
fi
if [ "$MODE" = INSTALL ]; then
    ensure_backup
    SOURCE="$NEXT"
    if [ -f "$PKG/SEED.BIN" ] || [ -f "$RADIO/entropy.bin" ]; then
        if native_stage; then say "NATIVE_PREFLIGHT=PASS"; else
            [ ! -e "$RADIO/backend21.on" ] || die "EXISTING_NATIVE_GATE_FAILED"
            say "NATIVE_PREFLIGHT=FAIL_LEGACY_RETAINED"
        fi
    else
        [ ! -e "$RADIO/backend21.on" ] || die "EXISTING_NATIVE_SEED_MISSING"
        say "NATIVE_PREFLIGHT=SKIPPED_NO_SEED"
    fi
    if [ -d "$RADIO" ] && [ ! -L "$RADIO" ] && same "$RADIO/ALPHA.ID" "$PKG/RADIO.ID"; then
        rm -f "$RADIO/hmi22.auto" "$RADIO/hmi22.boot" || die "HMI22_RESET_FAILED"
    fi
else
    ensure_backup
    SOURCE="$BACK"
    if [ -d "$RADIO" ] && [ ! -L "$RADIO" ] && same "$RADIO/ALPHA.ID" "$PKG/RADIO.ID"; then
        rm -f "$RADIO/backend21.on" "$RADIO/hmi22.auto" || die "RADIO_DISABLE_FAILED"
        flush
    fi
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
if [ "$MODE" = INSTALL ]; then
    if [ "$NATIVE_OK" = 1 ]; then activate_native || say "NATIVE_BACKEND=LEGACY_FALLBACK"
    else say "NATIVE_BACKEND=LEGACY_FALLBACK"; fi
fi
say "${MODE}_RESULT=PASS"
say "CIC_RESTART_READY"
exit 0

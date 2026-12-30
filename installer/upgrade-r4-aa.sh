#!/bin/ksh
# SOURCE CANDIDATE. Do not deploy until the matched bundle passes field ABI
# review and the target upgrade is explicitly released. Never writes CP/OEM.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
umask 077
MODE="$1"
USB="$2"
PKG="$USB/BMWSUP"
FLASH=/mnt/EFS_RO
HDD=/mnt/hbdebug
REG="$FLASH/Hmi/data/ro/Plugins"
AA="$REG/AAP"
CP="$REG/CPL"
RADIO="$HDD/aap/radio"
TX="$HDD/bmws-aa-r4-32"
STAGE="$TX.stage"
RW=0
REBOOT=0
HMI_FILES="AAPlugin.so AAPlugin.xml"
RADIO_FILES="libcicaa.launch32.so cic_radio_provider32 cic_radio_supervisor32 cic_radio_pair_ui32"

absent() { [ ! -e "$1" ] && [ ! -L "$1" ]; }
nonempty() { regular "$1" && [ -s "$1" ]; }
regular() { [ -f "$1" ] && [ ! -L "$1" ]; }
dir() { [ -d "$1" ] && [ ! -L "$1" ]; }
same() { regular "$1" && regular "$2" && cmp "$1" "$2" >/dev/null 2>&1; }
die() { echo "ERROR=$*"; exit 1; }
flash_rw() { mount -uw "$FLASH" || mount -u -w /dev/fs0p3 "$FLASH" || return 1; RW=1; }
flash_ro() { sync; mount -ur "$FLASH" || mount -u -r /dev/fs0p3 "$FLASH" || return 1; RW=0; sync; }
finish() {
    RC="$1"; trap - EXIT; trap '' HUP INT TERM
    if [ "$RW" = 1 ]; then flash_ro || { echo FLASH_READONLY=FAIL; RC=4; }; fi
    sync
    if [ "$RC" = 0 ] && [ "$REBOOT" = 1 ]; then echo REBOOT_READY=YES; fi
    echo "INSTALLER_EXIT=$RC"
    exit "$RC"
}
copy_new() { regular "$1" && absent "$2" && cp "$1" "$2" && same "$1" "$2" && chmod "$3" "$2"; }
# Publish only a complete verified copy. No arbitrary names or recursive remove.
publish() {
    SRC="$1"; DST="$2"; PERM="$3"; TEMP="$DST.bmws32-new"
    if same "$SRC" "$DST"; then
        if ! absent "$TEMP"; then
            regular "$TEMP" || return 1
            rm -f "$TEMP" || return 1
        fi
        return 0
    fi
    absent "$DST" || regular "$DST" || return 1
    if ! absent "$TEMP"; then
        # Interrupted staging is ours only when the exact designated file
        # is a regular file. Preserve unrelated or redirected paths.
        regular "$TEMP" || return 1
        rm -f "$TEMP" || return 1
    fi
    copy_new "$SRC" "$TEMP" "$PERM" && mv -f "$TEMP" "$DST" &&
        same "$SRC" "$DST"
}
phase() {
    absent "$TX/PHASE.new" || regular "$TX/PHASE.new" || return 1
    echo "$1" > "$TX/PHASE.new" &&
        mv -f "$TX/PHASE.new" "$TX/PHASE" && sync
}
read_phase() { regular "$TX/PHASE" && read PH < "$TX/PHASE"; }
valid_source() {
    regular "$1/ID" && regular "$1/SOURCE-COMMIT.txt" || return 1
    read ID < "$1/ID"; read REV < "$1/SOURCE-COMMIT.txt"
    [ "$ID" = BMWS_R4_AA32 ] && [ "${#REV}" = 40 ] || return 1
    case "$REV" in *[!0-9a-f]*) return 1;; esac
}
payload_ok() {
    for F in $HMI_FILES $RADIO_FILES; do nonempty "$1/new/$F" || return 1; done
}
radio_paths_ok() {
    for F in $RADIO_FILES; do
        absent "$RADIO/$F" || same "$1/new/$F" "$RADIO/$F" || return 1
    done
}
hmi_known() {
    for F in $HMI_FILES; do
        same "$TX/old/$F" "$AA/$F" || same "$TX/new/$F" "$AA/$F" || return 1
    done
}
cp_unchanged() {
    same "$1/old/CPPlugin.manifest" "$CP/CPPlugin.manifest" &&
        same "$1/old/CPPlugin.so" "$CP/CPPlugin.so" &&
        same "$1/old/CPPlugin.xml" "$CP/CPPlugin.xml" &&
        same "$1/old/CPPlugin.hdd.xml" "$HDD/cpl/CPPlugin.xml" &&
        same "$1/old/libcicplay.so" "$HDD/cpl/libcicplay.so"
}
aa_baseline() {
    for F in AAPlugin.manifest $HMI_FILES; do
        same "$1/old/$F" "$AA/$F" || return 1
    done
    for F in libcicaa.launch214.so cic_radio_provider212 cic_radio_supervisor212 cic_radio_pair_ui213; do
        same "$1/old/$F" "$RADIO/$F" || return 1
    done
}
idle() {
    # Conservative: never proceed with a projection reader/helper present.
    PROCS=$(pidin arg 2>/dev/null) || return 1
    case "$PROCS" in *procnto*) ;; *) return 1;; esac
    case "$PROCS" in *cicaalive*|*cic_radio_*|*cic-radio-*) return 1;; esac
    return 0
}
aa_unloaded() {
    T=0; GOOD=0
    while [ "$T" -lt 30 ]; do
        MAP=$(pidin -p HmiMain mem 2>/dev/null) || MAP=
        case "$MAP" in
            *AAPlugin.so*|*libcicaa.so*|*libcicaa.launch*) GOOD=0;;
            *HmiMain*AppFramework.A.so*)
                if idle; then GOOD=$((GOOD+1)); else GOOD=0; fi;;
            *) GOOD=0;;
        esac
        [ "$GOOD" -ge 3 ] && return 0
        T=$((T+1)); sleep 1 || return 1
    done
    return 1
}
space_scan() {
    DF_COUNT=0
    DF_MATCH_LEN=0
    DF_AMBIG=0
    DF_MOUNT=; DF_FREE=; DF_DEV=
    while read -r DDEV DTOTAL DUSED DFREE DCAP DMOUNT DEXTRA; do
        case "$DTOTAL:$DUSED:$DFREE" in *[!0-9:]*) continue;; esac
        case "$DTOTAL" in ''|0) continue;; esac
        case "$DUSED" in '') continue;; esac
        case "$DFREE" in '') continue;; esac
        case "$DCAP" in *%) ;; *) continue;; esac
        case "$DMOUNT" in /*) ;; *) continue;; esac
        [ -z "$DEXTRA" ] || continue
        DF_COUNT=$((DF_COUNT+1))
        DF_ONLY_MOUNT="$DMOUNT"; DF_ONLY_FREE="$DFREE"; DF_ONLY_DEV="$DDEV"
        DMOUNT=${DMOUNT%/}
        [ -n "$DMOUNT" ] || continue
        case "$SPACE_PATH" in "$DMOUNT"|"$DMOUNT"/*) ;; *) continue;; esac
        MLEN=${#DMOUNT}
        if [ "$MLEN" -gt "$DF_MATCH_LEN" ]; then
            DF_MATCH_LEN="$MLEN"; DF_MOUNT="$DMOUNT"; DF_FREE="$DFREE"; DF_DEV="$DDEV"; DF_AMBIG=0
        elif [ "$MLEN" -eq "$DF_MATCH_LEN" ]; then
            [ "$DF_DEV:$DF_FREE" = "$DDEV:$DFREE" ] || DF_AMBIG=1
        fi
    done <<EOF
$DF_INFO
EOF
    [ "$DF_AMBIG" = 0 ] || return 1
    [ -n "$DF_MOUNT" ] && return 0
    if [ "$1" = QUERY ] && [ "$DF_COUNT" = 1 ]; then
        DF_MOUNT="$DF_ONLY_MOUNT"; DF_FREE="$DF_ONLY_FREE"; DF_DEV="$DF_ONLY_DEV"
        return 0
    fi
    return 1
}
space_query() {
    SPACE_PATH="$1"
    if DF_INFO=$(df -k "$SPACE_PATH" 2>/dev/null) && space_scan QUERY; then
        DF_METHOD=DF_K_PATH
    elif DF_INFO=$(df "$SPACE_PATH" 2>/dev/null) && space_scan QUERY; then
        DF_METHOD=DF_PATH
    elif DF_INFO=$(df -k 2>/dev/null) && space_scan LIST; then
        DF_METHOD=DF_K_LIST
    elif DF_INFO=$(df 2>/dev/null) && space_scan LIST; then
        DF_METHOD=DF_LIST
    else
        echo "SPACE_LOOKUP_FAILED=$SPACE_PATH"
        echo DF_BEGIN
        df -k 2>&1 || df 2>&1
        echo DF_END
        return 1
    fi
    echo "SPACE_SOURCE=$SPACE_PATH:$DF_METHOD:$DF_DEV:$DF_MOUNT"
    echo "FREE_KB=$SPACE_PATH:$DF_FREE"
    return 0
}

# Reserve space for verified copies before removing the live manifest.
size_kb() {
    regular "$1" || return 1
    set -- $(ls -ld "$1" 2>/dev/null)
    case "$5" in ''|*[!0-9]*) return 1;; esac
    [ "$5" -le 8388608 ] || return 1
    FILE_KB=$((($5+1023)/1024))
}
space_preflight() {
    DATA="$1"; FLASH_NEED=128; HDD_NEED=1024
    for N in $HMI_FILES; do
        size_kb "$DATA/new/$N" || return 1
        FLASH_NEED=$((FLASH_NEED+FILE_KB))
        HDD_NEED=$((HDD_NEED+FILE_KB))
        size_kb "$DATA/old/$N" || return 1
        FLASH_NEED=$((FLASH_NEED+FILE_KB))
    done
    for N in AAPlugin.manifest $HMI_FILES CPPlugin.manifest CPPlugin.so CPPlugin.xml CPPlugin.hdd.xml libcicplay.so libcicaa.launch214.so cic_radio_provider212 cic_radio_supervisor212 cic_radio_pair_ui213; do
        size_kb "$DATA/old/$N" || return 1
        HDD_NEED=$((HDD_NEED+FILE_KB))
    done
    for N in $RADIO_FILES; do
        size_kb "$DATA/new/$N" || return 1
        HDD_NEED=$((HDD_NEED+2*FILE_KB))
    done
    space_query "$FLASH" || return 1
    [ "$DF_MOUNT" = "$FLASH" ] && [ "$DF_FREE" -ge "$FLASH_NEED" ] || return 1
    FLASH_DEV="$DF_DEV"
    space_query "$HDD" || return 1
    case "$DF_MOUNT" in /|/fs|/fs/*|"$FLASH"|"$FLASH"/*) return 1;; esac
    [ "$DF_DEV" != "$FLASH_DEV" ] && [ "$DF_FREE" -ge "$HDD_NEED" ] || return 1
    echo "SPACE_REQUIRED_KB=FLASH:$FLASH_NEED HDD:$HDD_NEED"
}

stage() {
    valid_source "$PKG" && dir "$PKG/old" && dir "$PKG/new" || return 1
    aa_baseline "$PKG" && cp_unchanged "$PKG" && payload_ok "$PKG" && radio_paths_ok "$PKG" || return 1
    absent "$STAGE" && mkdir "$STAGE" && chmod 700 "$STAGE" || return 1
    mkdir "$STAGE/old" "$STAGE/new" || return 1
    for F in AAPlugin.manifest $HMI_FILES CPPlugin.manifest CPPlugin.so CPPlugin.xml CPPlugin.hdd.xml libcicplay.so libcicaa.launch214.so cic_radio_provider212 cic_radio_supervisor212 cic_radio_pair_ui213; do
        copy_new "$PKG/old/$F" "$STAGE/old/$F" 600 || return 1
    done
    for F in $HMI_FILES $RADIO_FILES; do
        copy_new "$PKG/new/$F" "$STAGE/new/$F" 600 || return 1
    done
    for F in ID SOURCE-COMMIT.txt; do copy_new "$PKG/$F" "$STAGE/$F" 600 || return 1; done
    echo PREPARED > "$STAGE/PHASE" && sync &&
        absent "$TX" && mv "$STAGE" "$TX" && sync
}
install_radio() {
    for F in $RADIO_FILES; do
        # New versioned paths only; previous runtime and bonds stay intact.
        if ! same "$TX/new/$F" "$RADIO/$F"; then
            absent "$RADIO/$F" || return 1
            publish "$TX/new/$F" "$RADIO/$F" 755 || return 1
        fi
    done
}
restore_old() {
    # Never overwrite a loaded plugin; leave it disabled if uncertain.
    absent "$AA/AAPlugin.manifest" && aa_unloaded && cp_unchanged "$TX" && hmi_known || return 1
    [ "$RW" = 1 ] || flash_rw || return 1
    for F in $HMI_FILES; do
        publish "$TX/old/$F" "$AA/$F" 555 || return 1
    done
    publish "$TX/old/AAPlugin.manifest" "$AA/AAPlugin.manifest" 555 || return 1
    flash_ro && phase ROLLED_BACK
}
apply_new() {
    absent "$AA/AAPlugin.manifest" && aa_unloaded && cp_unchanged "$TX" && hmi_known || return 1
    install_radio || return 1
    phase SWITCHING && flash_rw || return 1
    for F in $HMI_FILES; do
        publish "$TX/new/$F" "$AA/$F" 555 || return 1
    done
    # Manifest is unchanged and published last. Both menu connector IDs remain.
    publish "$TX/old/AAPlugin.manifest" "$AA/AAPlugin.manifest" 555 || return 1
    flash_ro && phase INSTALLED
}

case "$MODE" in CHECK|INSTALL|ROLLBACK) ;; *) die MODE;; esac
dir "$REG" && dir "$AA" && dir "$CP" && dir "$HDD" && dir "$HDD/aap" && dir "$RADIO" || die PATH
trap 'finish $?' EXIT
trap 'exit 1' HUP INT TERM
if absent "$TX"; then
    [ "$MODE" != ROLLBACK ] || die NO_TRANSACTION
    valid_source "$PKG" && dir "$PKG/old" && dir "$PKG/new" || die PACKAGE
    aa_baseline "$PKG" && cp_unchanged "$PKG" || die BASELINE_MISMATCH
    payload_ok "$PKG" && radio_paths_ok "$PKG" || die PAYLOAD_OR_COLLISION
    space_preflight "$PKG" || die INSUFFICIENT_OR_UNVERIFIED_SPACE
    idle || die PROJECTION_BUSY
    echo PREFLIGHT=PASS
    [ "$MODE" = INSTALL ] || exit 0
    stage || die STAGING_FAILED
fi
dir "$TX" && dir "$TX/old" && dir "$TX/new" && valid_source "$TX" && read_phase || die JOURNAL
echo "PHASE=$PH"
cp_unchanged "$TX" || die CP_BASELINE_CHANGED
case "$PH" in PREPARED|DISABLED|SWITCHING|INSTALLED|ROLLBACK_PENDING|ROLLBACK_DISABLED|ROLLED_BACK) ;; *) die UNKNOWN_PHASE;; esac
[ "$MODE" != CHECK ] || exit 0
if [ "$MODE" = ROLLBACK ] || [ "$PH" = ROLLBACK_PENDING ] || [ "$PH" = ROLLBACK_DISABLED ]; then
    if [ "$PH" = ROLLED_BACK ]; then echo ALREADY_ROLLED_BACK=YES; exit 0; fi
    hmi_known || die HMI_UNKNOWN
    if ! absent "$AA/AAPlugin.manifest"; then
        same "$TX/old/AAPlugin.manifest" "$AA/AAPlugin.manifest" && idle || die ROLLBACK_NOT_IDLE
        # A completed restore whose final journal write was interrupted.
        if [ "$PH" = ROLLBACK_DISABLED ] &&
           same "$TX/old/AAPlugin.so" "$AA/AAPlugin.so" &&
           same "$TX/old/AAPlugin.xml" "$AA/AAPlugin.xml"; then
            phase ROLLED_BACK || die JOURNAL
            echo ALREADY_ROLLED_BACK=YES; exit 0
        fi
        phase ROLLBACK_PENDING || die JOURNAL
        flash_rw && rm -f "$AA/AAPlugin.manifest" && flash_ro && phase ROLLBACK_DISABLED || die DISABLE_FAILED
        echo ROLLBACK_PHASE1=PASS; REBOOT=1; exit 0
    fi
    phase ROLLBACK_DISABLED || die JOURNAL
    restore_old || die ROLLBACK_FAILED
    echo ROLLBACK=PASS; REBOOT=1; exit 0
fi
case "$PH" in
    PREPARED)
        space_preflight "$TX" || die INSUFFICIENT_OR_UNVERIFIED_SPACE
        idle || die PROJECTION_BUSY
        if ! absent "$AA/AAPlugin.manifest"; then
            aa_baseline "$TX" || die BASELINE_CHANGED
            flash_rw && rm -f "$AA/AAPlugin.manifest" && flash_ro || die DISABLE_FAILED
        fi
        phase DISABLED || die JOURNAL
        echo UPDATE_PHASE1=PASS; REBOOT=1;;
    DISABLED|SWITCHING)
        # A power loss after publishing the manifest must never lead to
        # rewriting a loaded plugin on the next boot.
        if ! absent "$AA/AAPlugin.manifest"; then
            same "$TX/old/AAPlugin.manifest" "$AA/AAPlugin.manifest" || die MANIFEST_CHANGED
            for F in $HMI_FILES; do same "$TX/new/$F" "$AA/$F" || die RECOVERY_REQUIRED; done
            for F in $RADIO_FILES; do same "$TX/new/$F" "$RADIO/$F" || die RECOVERY_REQUIRED; done
            phase INSTALLED || die JOURNAL
            echo INSTALL_RESULT=PASS; echo ALREADY_INSTALLED=YES; exit 0
        fi
        aa_unloaded || die AA_STILL_LOADED
        if apply_new; then
            echo INSTALL_RESULT=PASS; echo PAIRINGS_UNCHANGED=YES
            echo CP_UNCHANGED=YES; REBOOT=1
        else
            if phase ROLLBACK_DISABLED && restore_old; then echo ROLLBACK=PASS; echo MANUAL_REBOOT_RECOMMENDED=YES; else echo ROLLBACK=DEFERRED; fi
            die APPLY_FAILED
        fi;;
    INSTALLED)
        same "$TX/old/AAPlugin.manifest" "$AA/AAPlugin.manifest" || die MANIFEST_CHANGED
        for F in $HMI_FILES; do same "$TX/new/$F" "$AA/$F" || die HMI_CHANGED; done
        for F in $RADIO_FILES; do same "$TX/new/$F" "$RADIO/$F" || die RADIO_CHANGED; done
        echo ALREADY_INSTALLED=YES;;
    ROLLED_BACK) die PREVIOUS_ROLLBACK;;
esac
exit 0

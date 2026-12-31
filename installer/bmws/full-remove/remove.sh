#!/bin/ksh
# BMWS Retrofit CIC -- remove only AAP/CPL. Archive private data on HDD.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
umask 077
MODE="$1"
USB="$2"
PKG="$USB/BMWSREMOVE"
FLASH=/mnt/EFS_RO
REG="$FLASH/Hmi/data/ro/Plugins"
HDD=/mnt/hbdebug
AA="$HDD/aap"
CP="$HDD/cpl"
TAG=BMWS_REMOVE_R1_PAUSE
RW=0
DIRTY=0
OK=0
BACK=
PAUSED=0
absent() { [ ! -e "$1" ] && [ ! -L "$1" ]; }
regular() { [ -f "$1" ] && [ ! -L "$1" ]; }
dir() { [ -d "$1" ] && [ ! -L "$1" ]; }
same() { regular "$1" && regular "$2" && cmp "$1" "$2" >/dev/null 2>&1; }
die() { echo "ERROR=$*"; exit 1; }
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
# Names are constrained to the two dedicated application directories.
allowed() {
    case "$1/$2" in
        AAP/AAPlugin.so|AAP/AAPlugin.manifest|AAP/AAPlugin.xml|AAP/.AAPlugin.so.*|AAP/.AAPlugin.xml.*|AAP/.AAPlugin.manifest.*|CPL/CPPlugin.so|CPL/CPPlugin.manifest|CPL/CPPlugin.xml|CPL/.CPPlugin.so.*|CPL/.CPPlugin.manifest.*|CPL/.CPPlugin.xml.*) return 0;;
        *) return 1;;
    esac
}
validate_tree() {
    KIND="$1"; P="$REG/$KIND"
    absent "$P" && return 0
    dir "$P" || die "PLUGIN_PATH:$KIND"
    for X in "$P"/* "$P"/.[!.]* "$P"/..?*; do
        absent "$X" && continue
        N=${X##*/}
        allowed "$KIND" "$N" && regular "$X" || die "UNEXPECTED_FLASH_ENTRY:$KIND/$N"
    done
    # No unrelated app may be removed from these paths.
    case "$KIND" in AAP) NAME=AAPlugin;; CPL) NAME=CPPlugin;; esac
    if regular "$P/$NAME.manifest"; then
        grep "<name>$NAME</name>" "$P/$NAME.manifest" >/dev/null 2>&1 || die "MANIFEST_OWNER:$KIND"
    fi
}
no_alt() {
    for P in /mnt/hbuser/*/ro/Plugins/AAP /mnt/hbuser/*/ro/Plugins/CPL; do
        absent "$P" || die ALTERNATE_PLUGIN_REGISTRY
    done
}
check_hdd() {
    for P in "$AA" "$CP"; do absent "$P" || dir "$P" || die "HDD_PATH:$P"; done
    if ! absent "$AA/radio"; then dir "$AA/radio" || die RADIO_PATH; fi
}
# Markers introduced by this operation alone are removed on failure or from the archive.
add_pause() {
    P="$1"; FLAG="$2"
    if absent "$P"; then
        (set -C; echo "$TAG" > "$P") || return 1
        echo CREATED > "$FLAG" || { rm -f "$P"; return 1; }
    else
        regular "$P" || return 1
    fi
}
undo_marker() {
    P="$1"; FLAG="$2"
    if regular "$FLAG"; then
        regular "$P" || return 1
        read V < "$P"
        [ "$V" = "$TAG" ] || return 1
        rm -f "$P" && rm -f "$FLAG" || return 1
    fi
}
restore_pause() {
    AP="$1"; PP="$2"
    undo_marker "$AP/radio/autoconnect.off" "$BACK/aa-off.created" || return 1
    undo_marker "$PP/autostart.off" "$BACK/cp-off.created" || return 1
    if regular "$BACK/aa-autoconnect.original"; then
        absent "$AP/autoconnect.on" && mv "$BACK/aa-autoconnect.original" "$AP/autoconnect.on" || return 1
    fi
    sync
}
pause_auto() {
    PAUSED=1
    if dir "$AA/radio"; then add_pause "$AA/radio/autoconnect.off" "$BACK/aa-off.created" || die AA_PAUSE; fi
    if ! absent "$AA/autoconnect.on"; then
        regular "$AA/autoconnect.on" && mv "$AA/autoconnect.on" "$BACK/aa-autoconnect.original" || die AA_AUTO_ON
    fi
    if dir "$CP"; then add_pause "$CP/autostart.off" "$BACK/cp-off.created" || die CP_PAUSE; fi
    sync
    echo AUTOCONNECT_PAUSED=YES
}
idle() {
    T=0; GOOD=0
    while [ "$T" -lt 30 ]; do
        PROCS=$(pidin arg 2>/dev/null) || return 1
        case "$PROCS" in *procnto*) ;; *) return 1;; esac
        case "$PROCS" in *cic_radio_provider*|*cic_radio_supervisor*|*cic_radio_pair*|*cic-radio-service*|*cic-radio-supervisor*|*cic-radio-pair*|*cicaalive*|*cpl_dspload*) GOOD=0;; *) GOOD=$((GOOD+1));; esac
        [ "$GOOD" -ge 3 ] && return 0
        T=$((T+1)); sleep 1 || return 1
    done
    return 1
}
backup_flash() {
    for K in AAP CPL; do
        P="$REG/$K"; absent "$P" && continue
        mkdir "$BACK/flash-$K" || return 1
        for X in "$P"/* "$P"/.[!.]* "$P"/..?*; do
            absent "$X" && continue
            N=${X##*/}
            allowed "$K" "$N" && regular "$X" && cp "$X" "$BACK/flash-$K/$N" && same "$X" "$BACK/flash-$K/$N" || return 1
        done
    done
    sync
}
verify_flash_backup() {
    for K in AAP CPL; do
        P="$REG/$K"; B="$BACK/flash-$K"
        if absent "$P"; then absent "$B" || return 1; continue; fi
        dir "$P" && dir "$B" || return 1
        for X in "$P"/* "$P"/.[!.]* "$P"/..?*; do
            absent "$X" && continue
            same "$X" "$B/${X##*/}" || return 1
        done
        for X in "$B"/* "$B"/.[!.]* "$B"/..?*; do
            absent "$X" && continue
            same "$X" "$P/${X##*/}" || return 1
        done
    done
}
remove_flash() {
    for K in AAP CPL; do
        P="$REG/$K"; B="$BACK/flash-$K"; absent "$P" && continue
        # First remove the manifest, then only backed-up files. No recursive deletion.
        case "$K" in AAP) MAN=AAPlugin.manifest;; CPL) MAN=CPPlugin.manifest;; esac
        if ! absent "$P/$MAN"; then same "$P/$MAN" "$B/$MAN" && rm -f "$P/$MAN" || return 1; fi
        for X in "$P"/* "$P"/.[!.]* "$P"/..?*; do
            absent "$X" && continue
            N=${X##*/}
            allowed "$K" "$N" && same "$X" "$B/$N" && rm -f "$X" || return 1
        done
        # Some stripped QNX images omit rmdir. Only use rm -r after proving the directory is empty.
        if ! rmdir "$P" 2>/dev/null; then
            for X in "$P"/* "$P"/.[!.]* "$P"/..?*; do absent "$X" || return 1; done
            rm -r "$P" || return 1
        fi
        absent "$P" || return 1
        echo "FLASH_REMOVED=$K"
    done
    sync
}
restore_flash() {
    flash_rw || return 1
    for K in AAP CPL; do
        P="$REG/$K"; B="$BACK/flash-$K"
        absent "$B" && continue
        dir "$B" || return 1
        if absent "$P"; then mkdir "$P" || return 1; fi
        dir "$P" || return 1
        for X in "$B"/* "$B"/.[!.]* "$B"/..?*; do
            absent "$X" && continue
            N=${X##*/}
            allowed "$K" "$N" && regular "$X" || return 1
            if absent "$P/$N"; then cp "$X" "$P/$N" && chmod 555 "$P/$N" && same "$X" "$P/$N" || return 1
            else same "$X" "$P/$N" || return 1; fi
        done
    done
    sync
}
finish() {
    RC="$1"
    trap - EXIT
    trap '' HUP INT TERM
    if [ "$MODE" = REMOVE ] && [ "$OK" != 1 ]; then
        if [ "$DIRTY" = 1 ]; then
            if restore_flash; then echo EMERGENCY_FLASH_RESTORE=PASS; else echo EMERGENCY_FLASH_RESTORE=FAIL; RC=3; fi
        fi
        if [ "$PAUSED" = 1 ]; then restore_pause "$AA" "$CP" || { echo AUTO_RESTORE=FAIL; RC=4; }; fi
    fi
    if [ "$RW" = 1 ]; then flash_ro || { echo FLASH_READONLY=FAIL; RC=5; }; fi
    sync
    echo "REMOVE_EXIT=$RC"
    exit "$RC"
}
# After reboot require the HMI and its framework to be present with neither app mapped.
wait_clean_hmi() {
    T=0; GOOD=0
    while [ "$T" -lt 90 ]; do
        MAP=$(pidin -p HmiMain mem 2>/dev/null) || MAP=
        case "$MAP" in
            *AAPlugin.so*|*CPPlugin.so*|*libcicaa.so*|*libcicplay.so*) GOOD=0;;
            *HmiMain*AppFramework.A.so*) GOOD=$((GOOD+1));;
            *) GOOD=0;;
        esac
        [ "$GOOD" -ge 3 ] && return 0
        T=$((T+1)); sleep 1 || return 1
    done
    return 1
}
# Only archive when the OEM DSP path is not a link into the directories being removed.
check_dsp() {
    for P in "$FLASH/DSP/DM642/dvd_dm642.bin" /usr/DSP/DM642/dvd_dm642.bin; do
        if [ -L "$P" ]; then
            LINK=$(ls -l "$P" 2>/dev/null) || return 1
            case "$LINK" in *aap*|*cpl*|*cicmmi*) return 1;; esac
        fi
    done
}
archive_hdd() {
    P="$1"; D="$2"
    if absent "$P"; then
        absent "$D" || dir "$D" || return 1
        return 0
    fi
    dir "$P" && absent "$D" || return 1
    mv "$P" "$D" && absent "$P" && dir "$D" || return 1
    sync
}
case "$MODE" in REMOVE|CLEANUP) ;; *) die MODE;; esac
dir "$PKG" && dir "$REG" && dir "$HDD" || die PATH
no_alt
check_hdd
trap 'finish $?' EXIT
trap 'exit 1' HUP INT TERM
if [ "$MODE" = REMOVE ]; then
    validate_tree AAP
    validate_tree CPL
    N=1
    while [ "$N" -le 99 ]; do
        BACK="$HDD/bmws-remove-$N"
        absent "$BACK" && break
        N=$((N+1))
    done
    [ "$N" -le 99 ] && mkdir "$BACK" && chmod 700 "$BACK" || die BACKUP_CREATE
    echo "$N" > "$PKG/SESSION.TXT" && sync || die SESSION_WRITE
    echo BMWS_REMOVE_R1 > "$BACK/ID" || die BACKUP_ID
    backup_flash && verify_flash_backup || die FLASH_BACKUP
    echo "BACKUP=$BACK"
    echo FLASH_BACKUP=PASS
    pause_auto
    idle || die PROJECTION_BUSY_UNPLUG_PHONE_AND_ADAPTER
    echo PROJECTION_IDLE=PASS
    verify_flash_backup || die FLASH_CHANGED
    if ! absent "$REG/AAP" || ! absent "$REG/CPL"; then
        flash_rw || die FLASH_RW
        DIRTY=1
        remove_flash || die FLASH_REMOVE
        flash_ro || die FLASH_RO
        echo FLASH_READONLY=PASS
    else
        echo FLASH_ALREADY_CLEAN=YES
    fi
    absent "$REG/AAP" && absent "$REG/CPL" || die FLASH_VERIFY
    echo FLASH_REMOVED > "$BACK/PHASE" && sync || die PHASE_WRITE
    OK=1
    echo REMOVE_PHASE1=PASS
    echo REBOOT_READY=YES
    exit 0
fi
regular "$PKG/SESSION.TXT" || die SESSION_MISSING
read N < "$PKG/SESSION.TXT"
case "$N" in ''|*[!0-9]*) die SESSION_INVALID;; esac
[ "$N" -ge 1 ] && [ "$N" -le 99 ] || die SESSION_INVALID
BACK="$HDD/bmws-remove-$N"
dir "$BACK" && regular "$BACK/ID" && regular "$BACK/PHASE" || die BACKUP_MISSING
read V < "$BACK/ID"; [ "$V" = BMWS_REMOVE_R1 ] || die BACKUP_ID
read V < "$BACK/PHASE"; case "$V" in FLASH_REMOVED|COMPLETE) ;; *) die PHASE_INVALID;; esac
absent "$REG/AAP" && absent "$REG/CPL" || die FLASH_NOT_CLEAN
wait_clean_hmi || die HMI_NOT_REBOOTED_OR_PLUGIN_MAPPED
echo HMI_UNLOADED=PASS
idle || die PROJECTION_BUSY_UNPLUG_PHONE_AND_ADAPTER
check_dsp || die DSP_LINK_STILL_ACTIVE
# A successful previous move can be retried safely. Do not overwrite any archive.
archive_hdd "$AA" "$BACK/aap" || die AA_ARCHIVE
archive_hdd "$CP" "$BACK/cpl" || die CP_ARCHIVE
restore_pause "$BACK/aap" "$BACK/cpl" || die ARCHIVE_PREF_RESTORE
absent "$AA" && absent "$CP" && absent "$REG/AAP" && absent "$REG/CPL" || die FINAL_VERIFY
echo COMPLETE > "$BACK/PHASE" && sync || die PHASE_WRITE
OK=1
echo "BACKUP=$BACK"
echo AA_REMOVED=YES
echo CP_REMOVED=YES
echo ACTIVE_PAIRINGS_REMOVED=YES
echo FACTORY_FILES_UNCHANGED=YES
echo REMOVE_RESULT=PASS
exit 0

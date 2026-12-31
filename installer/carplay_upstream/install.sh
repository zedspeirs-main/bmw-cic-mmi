#!/bin/ksh
# BMWS CIC initial side-by-side installation, only known AA 0.2.16/17.
# Reuses the pinned upstream CarPlay installer. No shared radio claim in
# that binary: pause AA automatically and retain manual-only mode until rollback.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
umask 077
MODE="$1"
USB="$2"
[ -n "$USB" ] || exit 1
PKG="$USB/BMWS"
FLASH=/mnt/EFS_RO
AAP="$FLASH/Hmi/data/ro/Plugins/AAP"
CPL="$FLASH/Hmi/data/ro/Plugins/CPL"
AAH=/mnt/hbdebug/aap
CPH=/mnt/hbdebug/cpl
OWNER="$CPH/bmws.owner"
ID=BMWS-CIC-CPL-PR2-1
STAGE="$AAP/.AAPlugin.xml.bmws.new"
DEFER="$USB/BMWS.REBOOT"
RW=0
DIRTY=0
SUCCESS=0
RESUME=0
RADIO="$AAH/radio"
AUTO_OFF="$RADIO/autoconnect.off"
AUTO_ON="$AAH/autoconnect.on"
AUTO_SAVED="$AAH/.autoconnect.on.bmws-cpl.saved"
AUTO_TAG=BMWS_CPL_R3_MANUAL_ONLY
PREF_OWNED=0
PREF_PREEXISTING=0
regular() { [ -f "$1" ] && [ ! -L "$1" ]; }
absent() { [ ! -e "$1" ] && [ ! -L "$1" ]; }
same() { regular "$1" && regular "$2" && cmp "$1" "$2" >/dev/null 2>&1; }
nonempty() { regular "$1" && [ -s "$1" ]; }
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
owned() {
    regular "$OWNER" || return 1
    read V < "$OWNER"
    [ "$V" = "$ID" ]
}
restore_xml() {
    if same "$AAP/AAPlugin.xml" "$PKG/AA-OLD.xml"; then return 0; fi
    # A missing destination or the exact candidate are our only supported states.
    if [ -e "$AAP/AAPlugin.xml" ] || [ -L "$AAP/AAPlugin.xml" ]; then
        same "$AAP/AAPlugin.xml" "$PKG/AA-NEW.xml" || return 1
    fi
    if [ -e "$STAGE" ] || [ -L "$STAGE" ]; then
        regular "$STAGE" && rm -f "$STAGE" || return 1
    fi
    cp "$PKG/AA-OLD.xml" "$STAGE" && same "$PKG/AA-OLD.xml" "$STAGE" &&
        chmod 555 "$STAGE" && mv -f "$STAGE" "$AAP/AAPlugin.xml" &&
        same "$PKG/AA-OLD.xml" "$AAP/AAPlugin.xml"
}
# Only the two flash files created by the original installer are removed.
# Never delete the AA tree, CP credentials, CP state, or an unknown CP install.
rollback_flash() {
    owned || return 1
    # Do not remove a different CP version installed after our marker.
    for N in CPPlugin.so CPPlugin.manifest; do
        F="$CPL/$N"
        if [ -e "$F" ] || [ -L "$F" ]; then
            same "$F" "$USB/CPL/$N" || return 1
        fi
    done
    flash_rw || return 1
    R=0
    restore_xml || R=1
    for N in CPPlugin.so CPPlugin.manifest .CPPlugin.so.new .CPPlugin.manifest.new; do
        F="$CPL/$N"
        if [ -e "$F" ] || [ -L "$F" ]; then
            regular "$F" && rm -f "$F" || R=1
        fi
    done
    if [ -e "$STAGE" ] || [ -L "$STAGE" ]; then
        regular "$STAGE" && rm -f "$STAGE" || R=1
    fi
    flash_ro || R=1
    if [ "$R" = 0 ] && regular "$DEFER"; then rm -f "$DEFER" || R=1; fi
    [ "$R" = 0 ]
}
# Same marker/rename protocol as the field-proven 0.2.16 recovery.
# A user-created off marker is never overwritten or removed.
our_off() {
    regular "$AUTO_OFF" || return 1
    read AV < "$AUTO_OFF"
    [ "$AV" = "$AUTO_TAG" ]
}
restore_auto() {
    [ "$PREF_OWNED" = 1 ] || return 0
    if ! absent "$AUTO_SAVED"; then
        regular "$AUTO_SAVED" && absent "$AUTO_ON" &&
            mv "$AUTO_SAVED" "$AUTO_ON" || return 1
    fi
    if our_off; then rm -f "$AUTO_OFF" || return 1; fi
    sync
    echo AUTOCONNECT_RESTORED=YES
}
pause_auto() {
    [ -d "$RADIO" ] && [ ! -L "$RADIO" ] || die RADIO_PATH
    for A in "$AUTO_OFF" "$AUTO_ON" "$AUTO_SAVED"; do
        if ! absent "$A"; then regular "$A" || die AUTO_PREF_CONFLICT; fi
    done
    if ! absent "$AUTO_SAVED" && ! absent "$AUTO_ON"; then die AUTO_PREF_CONFLICT; fi
    if ! absent "$AUTO_SAVED" && absent "$AUTO_OFF"; then die AUTO_PREF_RECOVERY_CONFLICT; fi
    if our_off || ! absent "$AUTO_SAVED"; then PREF_PREEXISTING=1; fi
    PREF_OWNED=1
    if absent "$AUTO_OFF"; then
        (set -C; echo "$AUTO_TAG" > "$AUTO_OFF") || die AUTO_PAUSE_FAILED
        our_off || die AUTO_PAUSE_FAILED
    fi
    if ! absent "$AUTO_ON"; then
        absent "$AUTO_SAVED" && mv "$AUTO_ON" "$AUTO_SAVED" || die AUTO_PAUSE_FAILED
    fi
    sync
    echo AUTOCONNECT_PAUSED=YES
}
wait_projection_idle() {
    N=0; IDLE=0
    echo WAITING_FOR_PROJECTION_IDLE
    while [ "$N" -lt 30 ]; do
        PROCS=$(pidin arg 2>/dev/null) || die PROCESS_QUERY_FAILED
        case "$PROCS" in *procnto*) ;; *) die PROCESS_QUERY_INCOMPLETE;; esac
        case "$PROCS" in *BMWS/cpl.sh*) die PREVIOUS_CPL_INSTALLER_ACTIVE;; esac
        case "$PROCS" in
            *cic_radio_provider*|*cic_radio_supervisor*|*cic_radio_pair*|*cicaalive*) IDLE=0;;
            *) IDLE=$((IDLE+1));;
        esac
        if [ "$IDLE" -ge 3 ]; then echo PROJECTION_IDLE=PASS; return 0; fi
        N=$((N+1))
        sleep 1 || die WAIT_FAILED
    done
    die PROJECTION_BUSY_UNPLUG_PHONE_AND_ADAPTER
}
finish() {
    RC="$1"
    trap - EXIT
    trap '' HUP INT TERM
    if [ "$DIRTY" = 1 ] && [ "$SUCCESS" != 1 ]; then
        if [ "$RESUME" = 1 ]; then
            if flash_rw && restore_xml && flash_ro; then echo RESUME_XML_ROLLBACK=PASS; DIRTY=0; else echo RESUME_XML_ROLLBACK=FAIL; RC=2; fi
        elif rollback_flash; then echo "EMERGENCY_ROLLBACK=PASS"; DIRTY=0; else echo "EMERGENCY_ROLLBACK=FAIL"; RC=2; fi
    fi
    if [ "$RW" = 1 ]; then flash_ro || { echo "FLASH_READONLY=FAIL"; RC=3; }; fi
    # Restore after rollback or a cleanly recovered failed attempt only.
    # After successful side-by-side installation, keep AA manual until CP
    # gains cooperative radio admission. Preserve the old preference for rollback.
    if [ "$PREF_OWNED" = 1 ]; then
        if [ "$MODE" = ROLLBACK ] && [ "$SUCCESS" = 1 ]; then
            restore_auto || { echo AUTOCONNECT_RESTORE=FAIL; RC=4; }
        elif [ "$SUCCESS" != 1 ] && [ "$DIRTY" = 0 ] && [ "$RW" = 0 ] && [ "$PREF_PREEXISTING" = 0 ]; then
            restore_auto || { echo AUTOCONNECT_RESTORE=FAIL; RC=4; }
        else
            echo AUTOCONNECT_MANUAL_ONLY=YES
        fi
    fi
    sync
    echo "INSTALLER_EXIT=$RC"
    exit "$RC"
}
trap 'finish $?' EXIT
trap 'exit 1' HUP INT TERM
case "$MODE" in CHECK|INSTALL|ROLLBACK) ;; *) die INVALID_MODE;; esac
[ -d "$AAP" ] && [ ! -L "$AAP" ] && [ -d "$PKG" ] && [ ! -L "$PKG" ] || die PATH
# Reject symbolic-link directories and a second plugin registry.
for D in "$CPL" "$CPH"; do [ ! -L "$D" ] || die SYMLINK; done
for ALT in /mnt/hbuser/*/ro/Plugins; do
    [ ! -d "$ALT" ] || die ALTERNATE_PLUGIN_REGISTRY
done
# Only exact, known AA revisions; rollback needs no original pendrive.
if same "$AAP/AAPlugin.so" "$PKG/AA-216.so"; then echo AA_BASELINE=216
elif same "$AAP/AAPlugin.so" "$PKG/AA-217.so"; then echo AA_BASELINE=217
else die UNKNOWN_AA_HMI; fi
same "$AAP/AAPlugin.manifest" "$PKG/AA.manifest" || die AA_MANIFEST
if ! same "$AAP/AAPlugin.xml" "$PKG/AA-OLD.xml" &&
   ! same "$AAP/AAPlugin.xml" "$PKG/AA-NEW.xml"; then
    # A failed atomic rename is recoverable only on the owned rollback path.
    [ "$MODE" = ROLLBACK ] && owned && [ ! -e "$AAP/AAPlugin.xml" ] || die AA_XML
fi
for F in libcicaa.so cicaalive dspload; do same "$AAH/$F" "$PKG/AA-RUNTIME/$F" || die "AA_RUNTIME:$F"; done
if [ "$MODE" = ROLLBACK ]; then
    owned || die NOT_BMWS_CPL
    pause_auto
    wait_projection_idle
    rollback_flash || die ROLLBACK_FAILED
    echo "ROLLBACK_RESULT=PASS"
    echo "CP_HDD_RETAINED=YES"
    echo "REBOOT_READY=YES"
    SUCCESS=1
    exit 0
fi
# Check before touching any persistent CIC file.
if [ -d "$CPH" ] || [ -d "$CPL" ]; then
    owned || die EXISTING_CARPLAY_NOT_OURS
    if same "$CPL/CPPlugin.so" "$USB/CPL/CPPlugin.so" &&
       same "$CPL/CPPlugin.manifest" "$USB/CPL/CPPlugin.manifest"; then
        RESUME=1
        for F in "$CPL"/* "$CPL"/.[!.]*; do
            case "$F" in "$CPL/CPPlugin.so"|"$CPL/CPPlugin.manifest") ;; *) absent "$F" || die UNEXPECTED_CP_FLASH;; esac
        done
        echo EXISTING_CP_FLASH=MATCH
    else
        for F in "$CPL"/* "$CPL"/.[!.]*; do absent "$F" || die ROLLBACK_FIRST; done
    fi
else
    [ ! -e "$CPH" ] && [ ! -e "$CPL" ] || die CP_PATH_CONFLICT
fi
if [ "$RESUME" = 0 ]; then same "$AAP/AAPlugin.xml" "$PKG/AA-OLD.xml" || die ROLLBACK_FIRST; fi
[ ! -e "$STAGE" ] && [ ! -L "$STAGE" ] || die STALE_AA_STAGE
regular "$USB/CPLSET/autostart.off" || die CP_AUTO_OFF_REQUIRED
# Only user-authorized MFi pair; never embed/obtain keys in this package.
nonempty "$USB/MFI/certificate.p7b" && nonempty "$USB/MFI/identity.pk8" || die ADD_AUTHORIZED_MFI_PAIR
for F in CPPlugin.so CPPlugin.manifest CPPlugin.xml libcicplay.so cicaalive dspload auxsrc install.sh; do
    nonempty "$USB/CPL/$F" || die "PAYLOAD:$F"
done
nonempty "$PKG/cpl.sh" || die UPSTREAM_SCRIPT
# QNX 6.3.2 does not necessarily ship cksum or sha256sum. The PC builder
# verifies the pinned archives and writes the expected byte sizes here.
# Reject malformed or truncated files before executing the upstream helper.
regular "$PKG/SIZES.TXT" || die PAYLOAD_SIZES
while read EXPECT REL; do
    case "$EXPECT" in ''|*[!0-9]*) die SIZE_FORMAT;; esac
    case "$REL" in CPL/*|CPLSET/*|ICONS/*|BMWS/cpl.sh|BMWS/AA-OLD.xml|BMWS/AA-NEW.xml|BMWS/AA-216.so|BMWS/AA-217.so|BMWS/AA.manifest|BMWS/AA-RUNTIME/*) ;; *) die SIZE_PATH;; esac
    case "$REL" in *..*|*//*|*/*/) die SIZE_PATH;; esac
    regular "$USB/$REL" || die "PAYLOAD_MISSING:$REL"
    set -- $(ls -l "$USB/$REL")
    [ "$5" = "$EXPECT" ] || die "PAYLOAD_SIZE:$REL"
done < "$PKG/SIZES.TXT"
# Original installer uses /tmp/cpl_dspload; never overwrite another operation.
if [ "$RESUME" = 0 ]; then
    absent /tmp/cpl_dspload && absent /tmp/cpl_dsp.bin || die UPSTREAM_HELPER_BUSY
fi
verify_cp_files() {
    for F in CPPlugin.so CPPlugin.manifest; do same "$CPL/$F" "$USB/CPL/$F" || die "CP_FLASH:$F"; done
    for F in CPPlugin.xml libcicplay.so cicaalive dspload auxsrc; do same "$CPH/$F" "$USB/CPL/$F" || die "CP_HDD:$F"; done
    nonempty "$CPH/dvd_dm642_cpl.bin" || die CP_DSP
    regular "$CPH/autostart.off" || die CP_AUTO_OFF_FAILED
    same "$CPH/mfi/certificate.p7b" "$USB/MFI/certificate.p7b" &&
    same "$CPH/mfi/identity.pk8" "$USB/MFI/identity.pk8" || die CP_IDENTITY_COPY
    for F in rtl8821c_config.bin rtl8821c_fw.bin rtw8821c_fw.bin; do
        same "$CPH/fw/$F" "$USB/CPL/fw/$F" || die "CP_FW:$F"
    done
    for F in icon_104.png icon_156.png icon_256.png; do
        same "$CPH/icons/$F" "$USB/ICONS/$F" || die "CP_ICON:$F"
    done
    if [ "$RESUME" = 1 ]; then
        # The reported field install used C1A 2363004 and PATCH_OK, 3448740 bytes.
        # Only the exact known C1A blob and generated image size are accepted for
        # resume. No recomputation or write to the installed DSP.
        same "$CPH/h264blob.bin" "$USB/CPL/h264blob_2363004.bin" || die RESUME_DSP_BLOB
        set -- $(ls -l "$CPH/dvd_dm642_cpl.bin")
        [ "$5" = 3448740 ] || die RESUME_DSP_SIZE
        echo EXISTING_CP_FILES=PASS
    fi
}
if [ "$RESUME" = 1 ]; then verify_cp_files; fi
FREE=
P=
for W in $(df -k "$FLASH" 2>/dev/null); do
    case "$W" in *%) case "$P" in ''|*[!0-9]*) ;; *) FREE=$P;; esac;; esac
    P=$W
done
[ -n "$FREE" ] && [ "$FREE" -ge 128 ] || die FLASH_SPACE_UNVERIFIED
echo "PREFLIGHT=PASS"
if [ "$MODE" = CHECK ]; then SUCCESS=1; exit 0; fi
pause_auto
wait_projection_idle
regular "$AUTO_OFF" && absent "$AUTO_ON" || die AUTO_PAUSE_LOST
if ! same "$AAP/AAPlugin.xml" "$PKG/AA-OLD.xml"; then
    [ "$RESUME" = 1 ] && same "$AAP/AAPlugin.xml" "$PKG/AA-NEW.xml" || die AA_XML_CHANGED
fi
if ! same "$AAP/AAPlugin.so" "$PKG/AA-216.so" && ! same "$AAP/AAPlugin.so" "$PKG/AA-217.so"; then die AA_BINARY_CHANGED; fi
if [ ! -d "$CPH" ]; then mkdir "$CPH" || die CP_HDD_CREATE; fi
if ! owned; then
    echo "$ID" > "$OWNER" && owned && sync || die OWNER_WRITE
fi
# From this point rollback is available on a fresh copy of the same stick.
# The marker belongs to this package, and is only advisory to the
# upstream installer. A fresh copy of the same stick can always roll back.
[ ! -e "$DEFER" ] && [ ! -L "$DEFER" ] || die STALE_REBOOT_MARKER
if [ "$RESUME" = 0 ]; then
    DIRTY=1
    echo CPL_INSTALL_START
    sync
    BMWS_USB="$USB" CPL_DEFER_REBOOT="$DEFER" CPL_SKIP_LOGS=1 CPL_SKIP_INFO=1 /bin/ksh "$PKG/cpl.sh"
    UP_RC=$?
    echo "CPL_INSTALL_EXIT=$UP_RC"
    rm -f /tmp/cpl_dspload
    RW=1
    flash_ro || die UPSTREAM_FLASH_RO
    [ "$UP_RC" = 0 ] || die "UPSTREAM_INSTALL:$UP_RC"
else
    echo CPL_ALREADY_INSTALLED=YES
    RW=1
    flash_ro || die RESUME_FLASH_RO
fi
echo FLASH_READONLY=PASS
verify_cp_files
# Rename only the AA XML labels after CP finished and was verified.
flash_rw || die AA_XML_RW
cp "$PKG/AA-NEW.xml" "$STAGE" && same "$PKG/AA-NEW.xml" "$STAGE" &&
chmod 555 "$STAGE" && mv -f "$STAGE" "$AAP/AAPlugin.xml" &&
same "$AAP/AAPlugin.xml" "$PKG/AA-NEW.xml" || die AA_XML_WRITE
flash_ro || die AA_XML_RO
if ! same "$AAP/AAPlugin.so" "$PKG/AA-216.so" && ! same "$AAP/AAPlugin.so" "$PKG/AA-217.so"; then die AA_BINARY_CHANGED; fi
same "$AAP/AAPlugin.manifest" "$PKG/AA.manifest" || die AA_MANIFEST_CHANGED
for F in libcicaa.so cicaalive dspload; do same "$AAH/$F" "$PKG/AA-RUNTIME/$F" || die "AA_RUNTIME_CHANGED:$F"; done
SUCCESS=1
DIRTY=0
rm -f "$DEFER"
echo "AA_BINARY_UNCHANGED=YES"
echo "AUTO_MODE=MANUAL_ONLY"
echo "INSTALL_RESULT=PASS"
echo "REBOOT_READY=YES"
exit 0

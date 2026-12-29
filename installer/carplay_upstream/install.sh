#!/bin/ksh
# BMWS CIC initial side-by-side installation, only known AA 0.2.16/17.
# Reuses the pinned upstream CarPlay installer. No shared radio claim in
# that binary: both automatic starts must be off; first test wired only.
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
regular() { [ -f "$1" ] && [ ! -L "$1" ]; }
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
wait_projection_idle() {
    N=0; IDLE=0
    echo WAITING_FOR_PROJECTION_IDLE
    while [ "$N" -lt 30 ]; do
        PROCS=$(pidin arg 2>/dev/null) || die PROCESS_QUERY_FAILED
        case "$PROCS" in *procnto*) ;; *) die PROCESS_QUERY_INCOMPLETE;; esac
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
        if rollback_flash; then echo "EMERGENCY_ROLLBACK=PASS"; else echo "EMERGENCY_ROLLBACK=FAIL"; RC=2; fi
    fi
    if [ "$RW" = 1 ]; then flash_ro || { echo "FLASH_READONLY=FAIL"; RC=3; }; fi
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
    # Reinstallation only after the previous test was rolled back.
    for F in "$CPL"/* "$CPL"/.[!.]*; do [ ! -e "$F" ] && [ ! -L "$F" ] || die ROLLBACK_FIRST; done
else
    [ ! -e "$CPH" ] && [ ! -e "$CPL" ] || die CP_PATH_CONFLICT
fi
same "$AAP/AAPlugin.xml" "$PKG/AA-OLD.xml" || die ROLLBACK_FIRST
[ ! -e "$STAGE" ] && [ ! -L "$STAGE" ] || die STALE_AA_STAGE
if [ -f "$AAH/radio/backend21.on" ] && [ -f "$AAH/radio/ready211.on" ]; then
    regular "$AAH/radio/autoconnect.off" || die DISABLE_AA_AUTOCONNECT_IN_MENU
else
    [ ! -e "$AAH/autoconnect.on" ] || die DISABLE_AA_AUTOCONNECT_IN_MENU
fi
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
[ ! -e /tmp/cpl_dspload ] && [ ! -L /tmp/cpl_dspload ] &&
    [ ! -e /tmp/cpl_dsp.bin ] && [ ! -L /tmp/cpl_dsp.bin ] || die UPSTREAM_HELPER_BUSY
FREE=
P=
for W in $(df -k "$FLASH" 2>/dev/null); do
    case "$W" in *%) case "$P" in ''|*[!0-9]*) ;; *) FREE=$P;; esac;; esac
    P=$W
done
[ -n "$FREE" ] && [ "$FREE" -ge 128 ] || die FLASH_SPACE_UNVERIFIED
echo "PREFLIGHT=PASS"
if [ "$MODE" = CHECK ]; then SUCCESS=1; exit 0; fi
wait_projection_idle
if [ ! -d "$CPH" ]; then mkdir "$CPH" || die CP_HDD_CREATE; fi
if ! owned; then
    echo "$ID" > "$OWNER" && owned && sync || die OWNER_WRITE
fi
# From this point rollback is available on a fresh copy of the same stick.
# The marker belongs to this package, and is only advisory to the
# upstream installer. A fresh copy of the same stick can always roll back.
[ ! -e "$DEFER" ] && [ ! -L "$DEFER" ] || die STALE_REBOOT_MARKER
DIRTY=1
BMWS_USB="$USB" CPL_DEFER_REBOOT="$DEFER" CPL_SKIP_LOGS=1 /bin/ksh "$PKG/cpl.sh"
UP_RC=$?
# Upstream helper is ours (absent before invocation); do not retain in /tmp.
rm -f /tmp/cpl_dspload
# Original helper always attempts RO; explicitly require it again.
RW=1
flash_ro || die UPSTREAM_FLASH_RO
[ "$UP_RC" = 0 ] || die "UPSTREAM_INSTALL:$UP_RC"
for F in CPPlugin.so CPPlugin.manifest; do same "$CPL/$F" "$USB/CPL/$F" || die "CP_FLASH:$F"; done
for F in CPPlugin.xml libcicplay.so cicaalive dspload auxsrc; do same "$CPH/$F" "$USB/CPL/$F" || die "CP_HDD:$F"; done
nonempty "$CPH/dvd_dm642_cpl.bin" || die CP_DSP
regular "$CPH/autostart.off" || die CP_AUTO_OFF_FAILED
same "$CPH/mfi/certificate.p7b" "$USB/MFI/certificate.p7b" &&
same "$CPH/mfi/identity.pk8" "$USB/MFI/identity.pk8" || die CP_IDENTITY_COPY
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

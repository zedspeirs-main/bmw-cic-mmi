#!/bin/ksh
# Fresh-install candidate. Only dedicated AAP/CPL directories, never OEM files.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
umask 077
MODE="$1"
USB="$2"
PKG="$USB/BMWSCLEAN"
FLASH=/mnt/EFS_RO
REG="$FLASH/Hmi/data/ro/Plugins"
HDD=/mnt/hbdebug
AA="$HDD/aap"
CP="$HDD/cpl"
TX=
RW=0
DIRTY=0
OK=0
MADEAA=0
MADECP=0
MADEFA=0
MADEFC=0
MOVEDAA=0
MOVEDCP=0
absent() { [ ! -e "$1" ] && [ ! -L "$1" ]; }
regular() { [ -f "$1" ] && [ ! -L "$1" ]; }
dir() { [ -d "$1" ] && [ ! -L "$1" ]; }
same() { regular "$1" && regular "$2" && cmp "$1" "$2" >/dev/null 2>&1; }
die() { echo "ERROR=$*"; exit 1; }
size_is() {
    regular "$1" || return 1
    set -- $(ls -ld "$1" 2>/dev/null) "$2"
    [ "$#" -ge 10 ] || return 1
    # QNX ls -l field 5 is byte count; path may contain spaces, expected is last.
    N="$5"; for LAST in "$@"; do :; done
    [ "$N" = "$LAST" ]
}
flash_rw() { mount -uw "$FLASH" || mount -u -w /dev/fs0p3 "$FLASH" || return 1; RW=1; }
flash_ro() { sync; mount -ur "$FLASH" || mount -u -r /dev/fs0p3 "$FLASH" || return 1; RW=0; sync; }
copy() { regular "$1" && absent "$2" && cp "$1" "$2" && same "$1" "$2" && chmod "$3" "$2"; }
clean_hmi() {
    T=0; GOOD=0
    while [ "$T" -lt 45 ]; do
        MAP=$(pidin -p HmiMain mem 2>/dev/null) || MAP=
        PROCS=$(pidin arg 2>/dev/null) || PROCS=
        case "$MAP" in
            *AAPlugin.so*|*CPPlugin.so*|*libcicaa.so*|*libcicplay.so*) GOOD=0;;
            *HmiMain*AppFramework.A.so*)
                case "$PROCS" in *cicaalive*|*cic_radio_*|*cic-radio-*) GOOD=0;; *procnto*) GOOD=$((GOOD+1));; *) GOOD=0;; esac;;
            *) GOOD=0;;
        esac
        [ "$GOOD" -ge 3 ] && return 0
        T=$((T+1)); sleep 1 || return 1
    done
    return 1
}
# Resolve AA and CP identities independently. USB pairs are optional; the
# complete archive is used per platform only if its own pair is present.
pair_ok() { regular "$1" && [ -s "$1" ] && regular "$2" && [ -s "$2" ]; }
complete_archive() {
    dir "$1" && regular "$1/ID" && regular "$1/PHASE" || return 1
    read BID < "$1/ID"; read PH < "$1/PHASE"
    [ "$BID" = BMWS_REMOVE_R1 ] && [ "$PH" = COMPLETE ]
}
find_identity() {
    PLATFORM="$1"
    if [ "$PLATFORM" = AA ]; then
        USB_CERT="$USB/AAHU.CRT"; USB_KEY="$USB/AAHU.KEY"
    else
        USB_CERT="$USB/MFI/certificate.p7b"; USB_KEY="$USB/MFI/identity.pk8"
    fi
    if ! absent "$USB_CERT" || ! absent "$USB_KEY"; then
        if [ "$PLATFORM" = CP ]; then dir "$USB/MFI" || return 1; fi
        pair_ok "$USB_CERT" "$USB_KEY" || { echo "CREDENTIAL_USB_PAIR_INCOMPLETE=$PLATFORM"; return 1; }
        CERT="$USB_CERT"; KEY="$USB_KEY"; SRC=USB
        return 0
    fi
    if [ "$ARCHIVE_INDEX" = AUTO ]; then IDX=99; else IDX="$ARCHIVE_INDEX"; fi
    while [ "$IDX" -ge 1 ]; do
        B="$HDD/bmws-remove-$IDX"
        if complete_archive "$B"; then
            if [ "$PLATFORM" = AA ]; then
                if dir "$B/aap" && pair_ok "$B/aap/hu.crt" "$B/aap/hu.key"; then
                    CERT="$B/aap/hu.crt"; KEY="$B/aap/hu.key"; SRC="BACKUP-$IDX"; return 0
                fi
            else
                if dir "$B/cpl" && dir "$B/cpl/mfi" && pair_ok "$B/cpl/mfi/certificate.p7b" "$B/cpl/mfi/identity.pk8"; then
                    CERT="$B/cpl/mfi/certificate.p7b"; KEY="$B/cpl/mfi/identity.pk8"; SRC="BACKUP-$IDX"; return 0
                fi
            fi
        fi
        [ "$ARCHIVE_INDEX" = AUTO ] || break
        IDX=$((IDX-1))
    done
    echo "CREDENTIAL_PAIR_MISSING=$PLATFORM"
    return 1
}
credentials() {
    read ARCHIVE_INDEX < "$PKG/BACKUP.TXT" || return 1
    case "$ARCHIVE_INDEX" in
        AUTO) ;;
        ''|*[!0-9]*) return 1;;
        *) [ "$ARCHIVE_INDEX" -ge 1 ] && [ "$ARCHIVE_INDEX" -le 99 ] || return 1;;
    esac
    find_identity AA || return 1
    AA_CERT="$CERT"; AA_KEY="$KEY"
    echo "AA_CREDENTIAL_SOURCE=$SRC"
    find_identity CP || return 1
    CP_CERT="$CERT"; CP_KEY="$KEY"
    echo "CP_CREDENTIAL_SOURCE=$SRC"
}
# Target sizes are generated from the exact host-verified payload.
verify_payload() {
    regular "$PKG/SIZES.TXT" || return 1
    CNT=0
    while read -r LEN REL; do
        case "$LEN" in ''|*[!0-9]*) return 1;; esac
        case "$REL" in flash/AAP/*|flash/CPL/*|hdd/aap/*|hdd/cpl/*) ;; *) return 1;; esac
        case "$REL" in *..*|*//*|*\\*|*:*|*' '*) return 1;; esac
        size_is "$PKG/$REL" "$LEN" || { echo "BAD_PAYLOAD=$REL"; return 1; }
        CNT=$((CNT+1))
    done < "$PKG/SIZES.TXT"
    [ "$CNT" = 37 ] || { echo "PAYLOAD_COUNT=$CNT"; return 1; }
}
# On rollback only remove files in directories created by this invocation, and
# only names we can recognize. Archive HDD dirs instead of recursive deletion.
undo_flash_dir() {
    D="$1"; N="$2"
    dir "$D" || return 1
    for X in "$D"/* "$D"/.[!.]* "$D"/..?*; do
        absent "$X" && continue
        case "${X##*/}" in "$N.manifest"|"$N.so"|"$N.xml") regular "$X" || return 1;; *) return 1;; esac
    done
    for X in "$N.manifest" "$N.so" "$N.xml"; do
        absent "$D/$X" || rm -f "$D/$X" || return 1
    done
    for X in "$D"/* "$D"/.[!.]* "$D"/..?*; do absent "$X" || return 1; done
    rmdir "$D" 2>/dev/null || rm -r "$D"
}
rollback() {
    if [ "$MADEFA" = 1 ] || [ "$MADEFC" = 1 ]; then
        [ "$RW" = 1 ] || flash_rw || return 1
        if [ "$MADEFA" = 1 ]; then undo_flash_dir "$REG/AAP" AAPlugin || return 1; fi
        if [ "$MADEFC" = 1 ]; then undo_flash_dir "$REG/CPL" CPPlugin || return 1; fi
        flash_ro || return 1
    fi
    if [ "$MADEAA" = 1 ]; then absent "$TX/aap" && mv "$AA" "$TX/aap" || return 1; fi
    if [ "$MADECP" = 1 ]; then absent "$TX/cpl" && mv "$CP" "$TX/cpl" || return 1; fi
    if [ "$MOVEDAA" = 1 ]; then absent "$AA" && mv "$TX/residual-aap" "$AA" || return 1; fi
    if [ "$MOVEDCP" = 1 ]; then absent "$CP" && mv "$TX/residual-cpl" "$CP" || return 1; fi
    echo FAILED > "$TX/PHASE" && sync
}
finish() {
    RC="$1"; trap - EXIT; trap '' HUP INT TERM
    if [ "$DIRTY" = 1 ] && [ "$OK" != 1 ]; then
        if rollback; then echo ROLLBACK=PASS; else echo ROLLBACK=FAIL; RC=3; fi
    fi
    if [ "$RW" = 1 ]; then flash_ro || { echo FLASH_READONLY=FAIL; RC=4; }; fi
    sync
    echo "INSTALLER_EXIT=$RC"
    exit "$RC"
}
case "$MODE" in CHECK|INSTALL) ;; *) die MODE;; esac
dir "$PKG" && dir "$REG" && dir "$HDD" || die PATH
echo INSTALLER_REV=R3
# Flash registry must be clean. HDD remnants alone do not prove active projection.
for X in "$REG/AAP" "$REG/CPL"; do absent "$X" || die "NOT_CLEAN:$X"; done
for X in "$AA" "$CP"; do
    if ! absent "$X"; then
        dir "$X" || die "RESIDUAL_NOT_DIRECTORY:$X"
        echo "HDD_RESIDUAL_PRESENT=$X"
    fi
done
for X in /mnt/hbuser/*/ro/Plugins/AAP /mnt/hbuser/*/ro/Plugins/CPL; do absent "$X" || die ALTERNATE_REGISTRY; done
clean_hmi || die HMI_NOT_CLEAN
echo HMI_CLEAN=PASS
verify_payload || die PAYLOAD
credentials || die REQUIRED_CREDENTIAL_PAIR_MISSING
size_is "$PKG/ENTROPY.BIN" 32 || die PREPARE_ENTROPY_REQUIRED
STOCK="$FLASH/DSP/DM642/dvd_dm642.bin"
size_is "$STOCK" 2363004 || die UNSUPPORTED_C1A_DSP
# No link remapping or factory DSP writes during install.
[ ! -L /usr/DSP/DM642/dvd_dm642.bin ] || die DSP_LINK_PRESENT
space_ok() {
    INFO=$(df "$1" 2>/dev/null) || return 1
    while read DEV TOTAL USED FREE CAP MPOINT EXTRA; do
        [ "$MPOINT" = "$1" ] || continue
        case "$FREE" in ''|*[!0-9]*) return 1;; esac
        echo "FREE_KB=$MPOINT:$FREE"
        [ "$FREE" -ge "$2" ] && return 0
        return 1
    done <<EOF
$INFO
EOF
    return 1
}
# The two new plugin directories need about 140 KiB; leave NOR headroom.
# HDD includes both patched DSP images and radio runtimes.
space_ok "$FLASH" 300 || die FLASH_SPACE
space_ok "$HDD" 24000 || die HDD_SPACE
echo PREFLIGHT=PASS
[ "$MODE" = INSTALL ] || exit 0
trap 'finish $?' EXIT
trap 'exit 1' HUP INT TERM
I=1
while [ "$I" -le 99 ]; do
    TX="$HDD/bmws-clean-r1-$I"
    absent "$TX" && break
    I=$((I+1))
done
[ "$I" -le 99 ] && mkdir "$TX" && chmod 700 "$TX" || die TX_CREATE
DIRTY=1
echo BMWS_CLEAN_R3 > "$TX/ID" && echo STAGING > "$TX/PHASE" && sync || die JOURNAL
# Require valid identity sources, idle HMI and clean flash again before
# moving any residual HDD data. Preserve it privately in the transaction.
clean_hmi || die HMI_CHANGED_BEFORE_ARCHIVE
absent "$REG/AAP" && absent "$REG/CPL" || die REGISTRY_CHANGED_BEFORE_ARCHIVE
if ! absent "$AA"; then
    dir "$AA" && absent "$TX/residual-aap" || die AA_RESIDUAL_UNSAFE
    mv "$AA" "$TX/residual-aap" || die AA_RESIDUAL_ARCHIVE
    MOVEDAA=1
    absent "$AA" && dir "$TX/residual-aap" || die AA_RESIDUAL_VERIFY
    echo "HDD_RESIDUAL_ARCHIVED=$TX/residual-aap"
fi
if ! absent "$CP"; then
    dir "$CP" && absent "$TX/residual-cpl" || die CP_RESIDUAL_UNSAFE
    mv "$CP" "$TX/residual-cpl" || die CP_RESIDUAL_ARCHIVE
    MOVEDCP=1
    absent "$CP" && dir "$TX/residual-cpl" || die CP_RESIDUAL_VERIFY
    echo "HDD_RESIDUAL_ARCHIVED=$TX/residual-cpl"
fi
sync
mkdir "$AA" || die AA_DIR
MADEAA=1
mkdir "$CP" || die CP_DIR
MADECP=1
for X in "$AA/radio" "$AA/radio/firmware" "$AA/radio/bonds211" "$CP/fw" "$CP/mfi" "$CP/icons"; do mkdir "$X" || die "MKDIR:$X"; done
# Fixed allowlist, no old phone state/settings are restored.
for F in cicaalive dspload libcicaa.so; do copy "$PKG/hdd/aap/$F" "$AA/$F" 755 || die "AA_COPY:$F"; done
for F in cic_radio_pair_ui213 cic_radio_provider212 cic_radio_supervisor212 libcicaa.launch214.so; do copy "$PKG/hdd/aap/radio/$F" "$AA/radio/$F" 755 || die "AA_RADIO:$F"; done
for F in ALPHA.ID backend21.on autoconnect.off; do copy "$PKG/hdd/aap/radio/$F" "$AA/radio/$F" 600 || die "AA_SETTING:$F"; done
for F in rtl8821c_config.bin rtl8821c_fw.bin rtw8821c_fw.bin; do
    copy "$PKG/hdd/aap/radio/firmware/$F" "$AA/radio/firmware/$F" 644 || die "AA_FW:$F"
    copy "$PKG/hdd/cpl/fw/$F" "$CP/fw/$F" 644 || die "CP_FW:$F"
done
copy "$AA_CERT" "$AA/hu.crt" 600 && copy "$AA_KEY" "$AA/hu.key" 600 || die AA_CREDENTIAL_COPY
copy "$PKG/ENTROPY.BIN" "$AA/radio/entropy.bin" 600 || die ENTROPY_COPY
for F in cicaalive dspload auxsrc libcicplay.so; do copy "$PKG/hdd/cpl/$F" "$CP/$F" 755 || die "CP_COPY:$F"; done
for F in CPPlugin.xml h264blob.bin autostart.off name.txt drive.txt buttons.txt maxfps.txt logs.on; do copy "$PKG/hdd/cpl/$F" "$CP/$F" 644 || die "CP_COPY:$F"; done
for F in icon_104.png icon_156.png icon_256.png; do copy "$PKG/hdd/cpl/icons/$F" "$CP/icons/$F" 644 || die "CP_ICON:$F"; done
copy "$CP_CERT" "$CP/mfi/certificate.p7b" 600 && copy "$CP_KEY" "$CP/mfi/identity.pk8" 600 || die CP_CREDENTIAL_COPY
echo FRESH_PAIRINGS=YES
# Verify C1A image and blob; patch to dedicated app paths only.
"$CP/dspload" image 2363004 && "$CP/dspload" blob "$CP/h264blob.bin" || die CP_DSP_CHECK
"$AA/dspload" patch "$AA/dvd_dm642_aa.bin" && size_is "$AA/dvd_dm642_aa.bin" 2363004 || die AA_DSP_PATCH
"$CP/dspload" patch "$CP/dvd_dm642_cpl.bin" && size_is "$CP/dvd_dm642_cpl.bin" 3448740 || die CP_DSP_PATCH
echo DSP_IMAGES_READY=YES
sync
# Direct new files only; both manifests are published last.
clean_hmi || die HMI_CHANGED_DURING_STAGE
space_ok "$FLASH" 300 || die FLASH_SPACE
absent "$REG/AAP" && absent "$REG/CPL" || die REGISTRY_CHANGED
flash_rw || die FLASH_RW
mkdir "$REG/AAP" || die AA_FLASH_DIR
MADEFA=1
mkdir "$REG/CPL" || die CP_FLASH_DIR
MADEFC=1
for F in AAPlugin.so AAPlugin.xml; do copy "$PKG/flash/AAP/$F" "$REG/AAP/$F" 555 || die "AA_FLASH:$F"; done
for F in CPPlugin.so CPPlugin.xml; do copy "$PKG/flash/CPL/$F" "$REG/CPL/$F" 555 || die "CP_FLASH:$F"; done
copy "$PKG/flash/AAP/AAPlugin.manifest" "$REG/AAP/AAPlugin.manifest" 555 || die AA_MANIFEST
copy "$PKG/flash/CPL/CPPlugin.manifest" "$REG/CPL/CPPlugin.manifest" 555 || die CP_MANIFEST
sync
flash_ro || die FLASH_RO
echo FLASH_READONLY=PASS
echo INSTALLED > "$TX/PHASE" && sync || die JOURNAL
OK=1
echo BOTH_PLUGINS_INSTALLED=YES
echo AUTOCONNECT=MANUAL_ONLY
echo INSTALL_RESULT=PASS
echo REBOOT_READY=YES
exit 0

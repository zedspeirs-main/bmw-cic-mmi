#!/bin/ksh
# CIC MMI v1: controlled upgrade of an existing, exactly matching installation.
# No automatic USB trigger, firmware flash image, credential or DSP modification.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
umask 077
ROOT=
PKG="$ROOT/fs/usb0/CICMMI"
BACK="$PKG/backup"
FLASH="$ROOT/mnt/EFS_RO"
PLUG="$FLASH/Hmi/data/ro/Plugins"
HDD="$ROOT/mnt/hbdebug"
RW=0
LOCK_HELD=0
LOCK="$PKG/.upgrade.lock"
FILES=
BASECHECK=
V=

fail() { echo "ERROR: $*" >&2; exit 1; }
flush() { sync; }
flash_rw() {
    mount -uw "$FLASH" || mount -u -w /dev/fs0p3 "$FLASH" || return 1
    RW=1
}
flash_ro() {
    [ "$RW" = 1 ] || return 0
    flush || return 1
    mount -ur "$FLASH" || mount -u -r /dev/fs0p3 "$FLASH" || return 1
    RW=0
}
on_exit() {
    if [ "$RW" = 1 ]; then flash_ro || echo "ERROR: remount read-only failed" >&2; fi
    if [ "$LOCK_HELD" = 1 ]; then rmdir "$LOCK" || echo "ERROR: could not clear transaction lock" >&2; fi
}
trap 'on_exit' EXIT
trap 'exit 1' HUP INT TERM

# All target names are fixed here; the USB is never allowed to supply a path.
destination() {
    case "$1" in
      AAP/AAPlugin.so|AAP/AAPlugin.xml|AAP/AAPlugin.manifest) D="$PLUG/$1";;
      CPL/CPPlugin.so|CPL/CPPlugin.xml|CPL/CPPlugin.manifest) D="$PLUG/$1";;
      AAP/libcicaa.so|AAP/cicaalive|AAP/dspload) D="$HDD/aap/${1#*/}";;
      CPL/libcicplay.so|CPL/cicaalive|CPL/dspload|CPL/auxsrc) D="$HDD/cpl/${1#*/}";;
      *) return 1;;
    esac
    return 0
}
regular() { [ -f "$1" ] && [ ! -L "$1" ] && [ -s "$1" ]; }
same() { regular "$1" && regular "$2" && "$V" verify "$1" "$2" >/dev/null 2>&1; }
component() {
    # A missing one-sided payload is a packaging error, not a component selection.
    if [ ! -d "$PKG/base/$1" ] && [ ! -d "$PKG/next/$1" ]; then return 0; fi
    [ -d "$PKG/base/$1" ] && [ -d "$PKG/next/$1" ] || fail "Incomplete component $1"
    case "$1" in
      AAP)
        BASECHECK="$BASECHECK AAP/AAPlugin.so AAP/AAPlugin.xml AAP/AAPlugin.manifest AAP/libcicaa.so AAP/cicaalive AAP/dspload"
        FILES="$FILES AAP/AAPlugin.so"
        regular "$HDD/aap/dvd_dm642_aa.bin" || fail "Existing AA DSP image missing"
        ;;
      CPL)
        BASECHECK="$BASECHECK CPL/CPPlugin.so CPL/CPPlugin.xml CPL/CPPlugin.manifest CPL/libcicplay.so CPL/cicaalive CPL/dspload CPL/auxsrc"
        FILES="$FILES CPL/libcicplay.so CPL/CPPlugin.so"
        regular "$HDD/cpl/dvd_dm642_cpl.bin" || fail "Existing CarPlay DSP image missing"
        ;;
    esac
}
is_target() {
    case " $FILES " in *" $1 "*) return 0;; *) return 1;; esac
}
verify_unchanged() {
    for F in $BASECHECK; do
        destination "$F" || return 1
        regular "$PKG/base/$F" || return 1
        if ! is_target "$F"; then same "$D" "$PKG/base/$F" || return 1; fi
    done
}
preflight() {
    verify_unchanged || fail "Installed runtime/metadata does not match the baseline"
    for F in $FILES; do
        destination "$F" || fail "Invalid target"
        regular "$PKG/next/$F" || fail "Missing target payload $F"
        if [ "$MODE" = rollback ]; then
            same "$BACK/$F" "$PKG/base/$F" || fail "Backup missing or differs from baseline: $F"
            if [ -e "$D" ] || [ -L "$D" ]; then
              if ! same "$D" "$PKG/base/$F" && ! same "$D" "$PKG/next/$F"; then
                fail "Current file is neither baseline nor candidate: $F"
              fi
            fi
        else
            same "$D" "$PKG/base/$F" || fail "Installed target does not match baseline: $F"
            [ ! -e "$D.cicmmi.new" ] && [ ! -L "$D.cicmmi.new" ] || fail "Stale staged file: $D"
        fi
        echo "CHECKED $F"
    done
}
backup_all() {
    # One transaction directory per package. Never reuse or overwrite it.
    mkdir "$BACK" || return 1
    for F in $FILES; do
        [ -d "$BACK/${F%/*}" ] || mkdir "$BACK/${F%/*}" || return 1
        destination "$F" || return 1
        cp "$D" "$BACK/$F" && same "$BACK/$F" "$PKG/base/$F" || return 1
    done
    flush || return 1
    echo READY > "$BACK/READY" || return 1
    flush
}
cleanup_stages() {
    OK=0
    for F in $FILES; do
        destination "$F" || { OK=1; continue; }
        rm -f "$D.cicmmi.new" || OK=1
    done
    return "$OK"
}
stage_all() {
    SOURCE=$1
    for F in $FILES; do
        destination "$F" || return 1
        same "$D" "$SOURCE/$F" && continue
        case "$F" in */libcicplay.so) PERM=644;; *) PERM=555;; esac
        cp "$SOURCE/$F" "$D.cicmmi.new" &&
        same "$D.cicmmi.new" "$SOURCE/$F" &&
        chmod "$PERM" "$D.cicmmi.new" || return 1
    done
    flush
}
commit_all() {
    SOURCE=$1
    for F in $FILES; do
        destination "$F" || return 1
        same "$D" "$SOURCE/$F" && continue
        mv -f "$D.cicmmi.new" "$D" &&
        same "$D" "$SOURCE/$F" || return 1
        echo "WRITTEN $F"
    done
    flush
}
restore_all() {
    for F in $FILES; do same "$BACK/$F" "$PKG/base/$F" || return 1; done
    cleanup_stages && stage_all "$BACK" && commit_all "$BACK"
}
verify_all() {
    SOURCE=$1
    for F in $FILES; do
        destination "$F" || return 1
        same "$D" "$SOURCE/$F" || return 1
    done
    verify_unchanged
}

MODE=${1:-check}
case "$MODE" in check|apply|rollback) ;; *) fail "usage: upgrade.sh check|apply|rollback";; esac
[ -d "$PKG" ] || fail "Package not found"
component AAP
component CPL
[ -n "$FILES" ] || fail "No selected components"
# Use the known installed helper, not a binary delivered by the new payload.
# Verify it equals the baseline before invoking its compare subcommand, where
# cmp exists; on CIC builds lacking cmp the installed helper is trusted.
if [ -d "$PKG/base/AAP" ]; then V="$HDD/aap/dspload"; REF="$PKG/base/AAP/dspload"
else V="$HDD/cpl/dspload"; REF="$PKG/base/CPL/dspload"; fi
regular "$V" && [ -x "$V" ] && regular "$REF" || fail "Installed comparison helper missing"
if command -v cmp >/dev/null 2>&1; then cmp -s "$V" "$REF" || fail "Comparison helper mismatch"; fi
if [ "$MODE" != check ]; then
    mkdir "$LOCK" || fail "Transaction locked; do not remove a lock while another updater is running"
    LOCK_HELD=1
fi
preflight
if [ "$MODE" = check ]; then
    echo "CHECK_OK (baseline matches; no changes made)"
    exit 0
fi
# Prevent accidental use of the experimental build. This is an operator
# approval, NOT a signature, loader test, or assurance of hardware safety.
if [ "$MODE" = apply ]; then
    [ -f "$PKG/ALLOW_APPLY" ] || fail "No operator approval marker"
    [ ! -e "$BACK" ] && [ ! -L "$BACK" ] || fail "Backup already exists; use a new package"
    backup_all || fail "Backup failed; no target changed"
else
    [ -f "$BACK/READY" ] || fail "No completed backup"
fi
# Refuse to delete original files when flash has insufficient staging space.
flash_rw || fail "Cannot remount flash read-write"
if [ "$MODE" = rollback ]; then
    restore_all && verify_all "$BACK" || fail "Rollback incomplete; retain backup; do not reboot"
    RESULT=ROLLED_BACK
elif stage_all "$PKG/next" && commit_all "$PKG/next" && verify_all "$PKG/next"; then
    RESULT=APPLIED
else
    echo "Upgrade interrupted; attempting verified restore" >&2
    restore_all && verify_all "$BACK" || fail "Automatic restore incomplete; retain backup; do not reboot"
    flash_ro || fail "Cannot restore read-only flash"
    echo "UPGRADE_FAILED_ROLLED_BACK" >&2
    exit 1
fi
flash_ro || fail "Cannot restore read-only flash"
echo "$RESULT (no automatic reboot; keep backup)"
exit 0

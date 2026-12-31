#!/bin/ksh
# Read-only inspection of the CIC, report and selected runtime libraries to USB.
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot
export PATH
umask 077
USB="$1"
PKG="$USB/BMWSUP"
FLASH=/mnt/EFS_RO
HDD=/mnt/hbdebug
AA="$FLASH/Hmi/data/ro/Plugins/AAP"
CP="$FLASH/Hmi/data/ro/Plugins/CPL"
RADIO="$HDD/aap/radio"
OUT="$USB/ABIOUT"
regular() { [ -f "$1" ] && [ ! -L "$1" ]; }
same() { regular "$1" && regular "$2" && cmp "$1" "$2" >/dev/null 2>&1; }
FAIL=0
compare() {
    if same "$1" "$2"; then echo "BASELINE_MATCH=$2"; else
        echo "BASELINE_MISMATCH=$2"; FAIL=1
    fi
}
[ -d "$PKG/old" ] && [ -d "$PKG/new" ] || exit 2
read ID < "$PKG/ID"
[ "$ID" = BMWS_R4_AA32 ] || exit 2
read REV < "$PKG/SOURCE-COMMIT.txt"
echo "SOURCE_COMMIT=$REV"
for F in AAPlugin.manifest AAPlugin.so AAPlugin.xml; do
    compare "$PKG/old/$F" "$AA/$F"
done
for F in CPPlugin.manifest CPPlugin.so CPPlugin.xml; do
    compare "$PKG/old/$F" "$CP/$F"
done
compare "$PKG/old/CPPlugin.hdd.xml" "$HDD/cpl/CPPlugin.xml"
compare "$PKG/old/libcicplay.so" "$HDD/cpl/libcicplay.so"
for F in libcicaa.launch214.so cic_radio_provider212 cic_radio_supervisor212 cic_radio_pair_ui213; do
    compare "$PKG/old/$F" "$RADIO/$F"
done
[ "$FAIL" = 0 ] && echo R4_BASELINE=PASS || echo R4_BASELINE=FAIL
echo SPACE_BEGIN
df -k "$FLASH" 2>&1 || df "$FLASH" 2>&1
df -k "$HDD" 2>&1 || df "$HDD" 2>&1
echo SPACE_END
echo HMI_MAP_BEGIN
pidin -p HmiMain mem 2>&1
echo HMI_MAP_END
# No secrets, firmware images, arbitrary directories or private settings.
# Record all distinct copies if system paths disagree; the host can choose
# the actual mapped provider rather than guessing from the basename.
[ ! -e "$OUT" ] && [ ! -L "$OUT" ] && mkdir "$OUT" || {
    echo ERROR=ABIOUT_ALREADY_EXISTS
    exit 3
}
MISSING=0
for F in libc.so.2 libsocket.so.2 libusbdi.so.2 libAppFramework.A.so libCoreFramework.A.so libecpp-ne.so.4; do
    N=0; FOUND=0
    for D in /lib /usr/lib /lib/dll /usr/lib/dll /proc/boot "$FLASH/lib" "$FLASH/usr/lib" "$FLASH/lib/dll" "$FLASH/usr/lib/dll" /usr/Hmi/lib "$FLASH/Hmi/lib" /usr/Hmi/bin "$FLASH/Hmi/bin" /opt/lib "$FLASH/opt/lib"; do
        [ -f "$D/$F" ] && [ -s "$D/$F" ] || continue
        if [ "$FOUND" = 1 ] && cmp "$D/$F" "$OUT/$F" >/dev/null 2>&1; then
            echo "PROVIDER_ALIAS=$D/$F"
            continue
        fi
        if [ "$FOUND" = 0 ]; then TARGET="$OUT/$F"; else
            N=$((N+1)); TARGET="$OUT/$F.$N"
        fi
        [ ! -e "$TARGET" ] && cp "$D/$F" "$TARGET" &&
            cmp "$D/$F" "$TARGET" >/dev/null 2>&1 || {
                echo "PROVIDER_COPY_FAILED=$D/$F"; MISSING=1; continue
            }
        echo "PROVIDER_COPIED=$D/$F -> ${TARGET##*/}"
        FOUND=1
    done
    if [ "$FOUND" = 0 ]; then echo "PROVIDER_MISSING=$F"; MISSING=1; fi
done
sync
echo CIC_STORAGE_UNCHANGED=YES
echo REBOOT=NO
[ "$MISSING" = 0 ] && echo PROVIDER_CAPTURE=PASS || echo PROVIDER_CAPTURE=INCOMPLETE
[ "$FAIL" = 0 ] && [ "$MISSING" = 0 ]

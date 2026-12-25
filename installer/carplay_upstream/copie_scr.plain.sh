#!/bin/ksh
# One-shot root script: consume mode before persistent writes, reboot only
# after the guarded script fully succeeds and verifies flash read-only.
USB=/fs/usb0
[ -f "$USB/BMWS/ID" ] && [ -f "$USB/MMIMODE.TXT" ] || exit 1
read ID < "$USB/BMWS/ID"
[ "$ID" = BMWS-CIC-CPL-PR2-1 ] || exit 1
read MODE < "$USB/MMIMODE.TXT"
case "$MODE" in CHECK|INSTALL|ROLLBACK) ;; *) exit 0;; esac
echo "RUNNING=$MODE" > "$USB/CICBOOT.TXT" || exit 1
echo DONE > "$USB/MMIMODE.TXT" && sync || exit 1
/bin/ksh "$USB/BMWS/install.sh" "$MODE" >> "$USB/CICBOOT.TXT" 2>&1
RC=$?
echo "WRAPPER_EXIT=$RC" >> "$USB/CICBOOT.TXT" && sync || exit 1
if [ "$RC" = 0 ] && grep '^REBOOT_READY=YES$' "$USB/CICBOOT.TXT" >/dev/null 2>&1; then
    echo AUTO_REBOOT=REQUESTED >> "$USB/CICBOOT.TXT" && sync || exit 1
    /mnt/hbdebug/aap/dspload sysreboot >> "$USB/CICBOOT.TXT" 2>&1
fi
exit "$RC"

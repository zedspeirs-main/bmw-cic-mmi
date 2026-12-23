#!/bin/ksh
# Run only from a trusted interactive CIC terminal with AA disconnected.
R=/mnt/hbdebug/aap/radio
[ -f "$R/backend21.on" ] && [ ! -L "$R/backend21.on" ] || exit 1
[ ! -e "$R/ready.on" ] && [ ! -L "$R/ready.on" ] || exit 1
[ -t 0 ] && [ -t 2 ] || exit 1
"$R/cic_radio_pair_ui" "$R/owner.lock" "$R/firmware" "$R/bonds" BMW-CIC-MMI || exit 2
[ -s "$R/bonds/bt_bonds.txt" ] && [ ! -L "$R/bonds/bt_bonds.txt" ] || exit 3
(umask 077; echo ENABLED > "$R/ready.on") || exit 4
sync
echo WIRELESS_PAIRING=PASS
echo Restart_CIC_before_use

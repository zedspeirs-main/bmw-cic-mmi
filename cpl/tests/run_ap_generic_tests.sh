#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
cc=${CC:-cc}
flags="-std=gnu99 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -pthread"
$cc $flags ${TEST_CFLAGS:-} -DCP_DHCPD_PACKET_ONLY -Icpl/src \
    cpl/tests/test_ap_profile_dhcp.c cpl/src/wireless/cp_ap_profile.c \
    cpl/src/net/cp_dhcpd.c -o "$work/profile"
"$work/profile"
$cc $flags ${TEST_CFLAGS:-} -Icpl/tests/fakes -Icpl/src/common -Icpl/src \
    cpl/tests/test_ap_lifecycle.c cpl/src/wireless/cp_wireless.c \
    cpl/src/wireless/cp_ap_profile.c cpl/src/wireless/ap_mlme.c \
    cpl/src/common/cp_log.c -o "$work/lifecycle"
"$work/lifecycle"

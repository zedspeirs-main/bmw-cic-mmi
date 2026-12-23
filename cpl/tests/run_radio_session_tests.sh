#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
cc=${CC:-cc}
flags="-std=gnu99 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -pthread"
$cc $flags ${TEST_CFLAGS:-} -Icpl/src/radio_service -Icpl/src/common -Icpl/src \
    cpl/tests/test_radio_session.c cpl/src/radio_service/cp_radio_session.c \
    cpl/src/radio_service/cp_byte_bridge.c cpl/src/radio_service/cp_local_byte_io.c \
    cpl/src/wireless/cp_ap_profile.c cpl/src/radio_service/bt_pairing.c cpl/src/radio_service/bt_pair_store.c -o "$work/radio"
"$work/radio"
$cc $flags ${TEST_CFLAGS:-} -Iaa/src/libcicaa aa/tests/test_aa_wl_worker.c \
    aa/src/libcicaa/aa_wl_worker.c aa/src/libcicaa/aa_wl_bootstrap.c -o "$work/bootstrap"
"$work/bootstrap"

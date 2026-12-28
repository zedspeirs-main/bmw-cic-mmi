#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
cc=${CC:-cc}
flags="-std=gnu99 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -pthread"
$cc $flags ${TEST_CFLAGS:-} -Icpl/src -Icpl/src/common -Icpl/src/radio_service cpl/tests/test_bt_pairing.c \
    cpl/src/radio_service/bt_pairing.c cpl/src/radio_service/bt_pairing_worker.c cpl/src/radio_service/bt_pair_store.c \
    cpl/src/bt/bt_l2cap.c cpl/src/bt/bt_sdp.c cpl/src/common/cp_log.c -o "$work/pair"
"$work/pair"
$cc $flags ${TEST_CFLAGS:-} -Ishared -Icpl/src -Icpl/src/common \
    -c cpl/src/radio_service/cp_radio_pair_main.c -o "$work/pair-main.o"
$cc $flags ${TEST_CFLAGS:-} -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -Ishared -Icpl/src -Icpl/src/radio_service cpl/tests/test_pair_ui_child.c -o "$work/ui-child"
"$work/ui-child"
$cc $flags ${TEST_CFLAGS:-} -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -Ishared -Icpl/src -Icpl/src/radio_service cpl/tests/test_bt_phone_manage.c \
    cpl/src/radio_service/bt_pair_store.c cpl/src/radio_service/bt_pairing.c -o "$work/manage"
"$work/manage"
python3 aa/tests/test_pair_ui.py

#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
cc=${CC:-cc}
flags="-std=gnu99 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -pthread"
# Host-only tests; UBSAN can be enabled by setting TEST_CFLAGS.
$cc $flags ${TEST_CFLAGS:-} -Icpl/src/common -Icpl/src/bt \
    cpl/tests/test_bt_generic_service.c cpl/src/bt/bt_sdp.c \
    cpl/src/bt/bt_rfcomm.c cpl/src/common/cp_log.c -o "$work/service"
"$work/service"
$cc $flags ${TEST_CFLAGS:-} -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -Icpl/src/common -Icpl/src/bt cpl/tests/test_bt_service_policy.c \
    cpl/src/bt/bt_l2cap.c cpl/src/bt/bt_rfcomm.c cpl/src/bt/bt_sdp.c \
    cpl/src/common/cp_log.c -o "$work/policy"
"$work/policy"

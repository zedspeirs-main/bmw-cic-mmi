#!/bin/sh
set -eu
cd "$(dirname "$0")"
src=${CPL_SRC_ROOT:-../src}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
"${CC:-cc}" -std=gnu99 -Wall -Wextra -Werror -pthread -ffunction-sections -fdata-sections \
  -I"$src/bt" -I"$src/common" test_bt_page_policy.c \
  "$src/bt/bt_l2cap.c" "$src/bt/bt_rfcomm.c" ../src/bt/bt_sdp.c "$src/common/cp_log.c" \
  -Wl,--gc-sections -o "$tmp/test"
"$tmp/test"

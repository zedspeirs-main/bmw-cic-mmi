#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic test_bt_sdp_probe.c ../src/bt/bt_sdp.c -o "$tmp/test"
"$tmp/test"

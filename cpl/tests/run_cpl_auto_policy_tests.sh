#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic test_cpl_auto_policy.c -o "$tmp/test"
"$tmp/test"
"${CXX:-c++}" -x c++ -std=c++98 -Wall -Wextra -Werror -pedantic test_cpl_auto_policy.c -o "$tmp/test-cpp"
"$tmp/test-cpp"
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic test_cpl_wireless_preference.c -o "$tmp/pref"
"$tmp/pref"

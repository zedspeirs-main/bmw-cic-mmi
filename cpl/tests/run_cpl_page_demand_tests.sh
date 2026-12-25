#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
"${CXX:-c++}" -std=c++98 -Wall -Wextra -Werror -pedantic test_cpl_page_demand.cpp -o "$tmp/test"
"$tmp/test"

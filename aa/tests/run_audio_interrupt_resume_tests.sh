#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
"${CXX:-c++}" -std=c++98 -Wall -Wextra -Werror -pedantic -Wno-unused-function test_audio_interrupt_resume.cpp -o "$tmp/test"
"$tmp/test"

#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
cc=${CC:-cc}
flags="-std=gnu99 -D_GNU_SOURCE -Wall -Wextra -Werror -pthread"
radio=cpl/src/radio_service
$cc $flags ${TEST_CFLAGS:-} -I"$radio" cpl/tests/test_byte_bridge.c \
    "$radio/cp_byte_bridge.c" "$radio/cp_local_byte_io.c" -o "$work/unit"
"$work/unit"

# Full integration requires pinned submodule (or an explicit source checkout).
lwip=${LWIP_DIR:-cpl/third_party/lwip}
port=${LWIP_PORT_DIR:-cpl/src/lwip_port}
if [ ! -f "$lwip/src/include/lwip/sockets.h" ] || [ ! -f "$port/sys_arch.c" ]; then
    echo "Missing lwIP sources: git submodule update --init cpl/third_party/lwip" >&2
    exit 1
fi
# AA process has no radio-provider objects linked into it.
$cc $flags ${TEST_CFLAGS:-} -Iaa/src/libcicaa aa/tests/test_aa_ipc_client.c \
    aa/src/libcicaa/aa_tcp.c -o "$work/aa-client"
# Separate compilation for the integration test against the actual headers.
$cc $flags ${TEST_CFLAGS:-} -I"$port" -I"$lwip/src/include" -I"$radio" \
    -Icpl/src -Icpl/src/common -Icpl/tests -c cpl/tests/test_projection_lwip.c -o "$work/test.o"
$cc $flags ${TEST_CFLAGS:-} -I"$port" -I"$lwip/src/include" -I"$radio" \
    -c "$radio/cp_projection_listener.c" -o "$work/listener.o"
# Compile the unchanged pinned lwIP sources with the project's own port/config.
# Repository sources.txt lists only the subset actually used by CarPlay.
set --
while read -r lib src rest; do
    if [ "$lib" = lwip ]; then set -- "$@" "$lwip/$src"; fi
done < cpl/third_party/sources.txt
$cc -std=gnu99 -D_GNU_SOURCE -O1 -g -pthread ${TEST_CFLAGS:-} \
    -I"$port" -I"$lwip/src/include" -I"$radio" -Icpl/src -Icpl/src/common -Icpl/tests \
    "$work/test.o" "$work/listener.o" cpl/tests/projection_host_wire.c \
    "$radio/cp_local_byte_io.c" "$radio/cp_byte_bridge.c" cpl/src/common/cp_log.c \
    "$port/sys_arch.c" cpl/src/net/cp_net_radio.c "$@" -o "$work/integration"
timeout -k 2 35 "$work/integration" "$work/aa-client"

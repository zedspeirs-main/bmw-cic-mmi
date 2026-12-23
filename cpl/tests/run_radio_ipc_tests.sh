#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
cc=${CC:-cc}
flags="-std=gnu99 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -pthread"
$cc $flags ${TEST_CFLAGS:-} -Ishared -Iaa/src/libcicaa \
    aa/tests/test_aa_radio_ipc_client.c aa/src/libcicaa/aa_radio_ipc.c \
    aa/src/libcicaa/aa_radio_projection.c aa/src/libcicaa/aa_tcp.c aa/src/libcicaa/aa_wl_worker.c aa/src/libcicaa/aa_wl_bootstrap.c -o "$work/aa"
$cc $flags ${TEST_CFLAGS:-} -DCP_RADIO_IPC_TEST -Ishared -Icpl/src/radio_service -Icpl/src/common -Icpl/src \
    cpl/tests/test_radio_session.c cpl/src/radio_service/cp_radio_session.c \
    cpl/src/radio_service/cp_radio_ipc.c cpl/src/radio_service/cp_byte_bridge.c \
    cpl/src/radio_service/cp_local_byte_io.c cpl/src/wireless/cp_ap_profile.c cpl/src/radio_service/bt_pairing.c cpl/src/radio_service/bt_pair_store.c -o "$work/radio"
timeout -k 2 15 "$work/radio" "$work/aa"
$cc $flags ${TEST_CFLAGS:-} -DCP_RADIO_DAEMON_TEST -Ishared -Icpl/src/radio_service -Icpl/src/common -Icpl/src \
    cpl/tests/test_radio_session.c cpl/src/radio_service/cp_radio_service_main.c \
    cpl/src/radio_service/cp_radio_session.c cpl/src/radio_service/cp_radio_ipc.c \
    cpl/src/radio_service/cp_byte_bridge.c cpl/src/radio_service/cp_local_byte_io.c \
    cpl/src/wireless/cp_ap_profile.c cpl/src/radio_service/bt_pairing.c cpl/src/radio_service/bt_pair_store.c -o "$work/daemon"
python3 cpl/tests/test_radio_daemon.py "$work/daemon" "$work/aa"
$cc $flags ${TEST_CFLAGS:-} -Ishared supervisor/radio_supervisor.c -o "$work/supervisor"
python3 cpl/tests/test_radio_supervisor.py "$work/supervisor" "$work/daemon" "$work/aa"

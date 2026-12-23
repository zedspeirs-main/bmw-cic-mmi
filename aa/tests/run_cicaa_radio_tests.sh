#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
cc=${CC:-cc}
$cc -std=gnu99 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -pthread ${TEST_CFLAGS:-} \
  -DCICAA_HOST_TEST -DCICAA_EXPERIMENTAL_RADIO -Iaa/tests/fakes -Ishared -Iaa/src/libcicaa \
  aa/tests/test_cicaa_radio_worker.c aa/src/libcicaa/cicaa.c \
  aa/src/libcicaa/aa_radio_launcher.c aa/src/libcicaa/aa_radio_runtime.c aa/src/libcicaa/aa_radio_projection.c \
  aa/src/libcicaa/aa_radio_ipc.c aa/src/libcicaa/aa_tcp.c \
  aa/src/libcicaa/aa_wl_worker.c aa/src/libcicaa/aa_wl_bootstrap.c \
  aa/tests/fakes/qnx_closed_peer.c -Wl,--wrap=getpeername -o "$work/worker"
python3 aa/tests/test_cicaa_radio_worker.py "$work/worker"
flags="-std=gnu99 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -pthread"
$cc $flags ${TEST_CFLAGS:-} -Ishared supervisor/radio_supervisor.c aa/tests/fakes/qnx_closed_peer.c -Wl,--wrap=getpeername -o "$work/supervisor"
$cc $flags ${TEST_CFLAGS:-} -DCP_RADIO_DAEMON_TEST -Ishared -Icpl/src/radio_service -Icpl/src/common -Icpl/src \
    cpl/tests/test_radio_session.c cpl/src/radio_service/cp_radio_service_main.c \
    cpl/src/radio_service/cp_radio_session.c cpl/src/radio_service/cp_radio_ipc.c \
    cpl/src/radio_service/cp_byte_bridge.c cpl/src/radio_service/cp_local_byte_io.c \
    cpl/src/wireless/cp_ap_profile.c cpl/src/radio_service/bt_pairing.c cpl/src/radio_service/bt_pair_store.c -o "$work/provider"
python3 aa/tests/test_cicaa_radio_launcher.py "$work/worker" "$work/supervisor" "$work/provider"

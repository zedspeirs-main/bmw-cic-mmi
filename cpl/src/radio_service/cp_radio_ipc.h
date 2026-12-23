#ifndef CP_RADIO_IPC_H
#define CP_RADIO_IPC_H
#include "cp_radio_session.h"
/* Worker-side local control + RFCOMM relay. The other process uses the neutral
 * shared/radio_ipc_wire.h contract, not any provider library. */
struct cp_radio_ipc;
/* On success: takes ownership of session and connected control_fd.
 * On failure caller still owns both. Attach may change socket flags.
 * Exactly one worker; clock_ms must be a functioning monotonic clock. Supply
 * a fresh guard callback on every step (e.g. supervisor cancellation). */
struct cp_radio_ipc *cp_radio_ipc_attach(struct cp_radio_session *, int control_fd,
    uint32_t (*clock_ms)(void *), int (*guard)(void *), void *user);
/* 0 waiting/idle, 1 progressed, -1 terminal with both local channels closed.
 * Bounded stream buffers; Bluetooth backend reads can wait 50 ms and writes
 * can wait for credits. Caller schedules periodic steps, never concurrently.
 * Successful ACK closes bootstrap IPC only, then continues projection relay. */
int cp_radio_ipc_step(struct cp_radio_ipc *);
enum cp_radio_phase cp_radio_ipc_phase(const struct cp_radio_ipc *);
void cp_radio_ipc_stop(struct cp_radio_ipc *);
#endif

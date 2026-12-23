#ifndef AA_RADIO_LAUNCHER_H
#define AA_RADIO_LAUNCHER_H
#include <sys/types.h>
#define AA_RADIO_ARG_COUNT 11
#define AA_RADIO_ARG_LEN 256
struct aa_radio_launch_config {
    char args[AA_RADIO_ARG_COUNT][AA_RADIO_ARG_LEN];
};
struct aa_radio_launch {
    pid_t pid;
    int watchdog;
    int failure_stage, failure_errno;
};
int aa_radio_launch_config_init(struct aa_radio_launch_config *,const char *const args[AA_RADIO_ARG_COUNT]);
/* Takes ownership of source; -1 selects trusted system entropy in the helper.
 * Returns three owned endpoints on success. */
int aa_radio_launch_open(struct aa_radio_launch *,const struct aa_radio_launch_config *,
                         int source,int out[3]);
/* Revoke the child and reap if possible. No signal to an uncertain HMI child PID. */
int aa_radio_launch_close(struct aa_radio_launch *);
#endif

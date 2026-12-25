#ifndef AA_PAIR_REQUEST_H
#define AA_PAIR_REQUEST_H
/* HMI thread owns all transitions. Other threads only observe waiting to
 * avoid queueing autoconnect and overwriting the pairing status. */
struct AaPairRequest {
    volatile int waiting;
    unsigned long requested_at;
    enum Result { NONE, WAIT, START, TIMEOUT, RESTART };
    void begin(unsigned long now) { requested_at=now; waiting=1; }
    void cancel() { waiting=0; }
    Result tick(int busy, int unsafe, unsigned long now) {
        if(!waiting)return NONE;
        if(unsafe){cancel();return RESTART;}
        if(!busy){cancel();return START;}
        if(now-requested_at>=45000UL){cancel();return TIMEOUT;}
        return WAIT;
    }
};
#endif

/* Latest-value mailbox for RHMI GPS events. Caller owns the mutex.
 * No QNX-specific dependencies; monotonic microseconds supplied by caller. */
#ifndef AA_GPS_LATEST_H
#define AA_GPS_LATEST_H
#define AA_GPS_MAX_AGE_US 2500000ULL
typedef struct {
    int lat, lon;
    unsigned long long captured;
    int pending;
} aa_gps_sample;
typedef struct {
    aa_gps_sample newest;
    unsigned replaced, expired, invalid;
} aa_gps_latest;
static void aa_gps_put(aa_gps_latest *g, int lat, int lon,
                       unsigned long long now)
{
    /* CIC uses 2^32 units per revolution. Latitude must be within +/-90. */
    if (!now || lat < -1073741824 || lat > 1073741824) {
        ++g->invalid;
        return;
    }
    if (g->newest.pending) ++g->replaced;
    g->newest.lat = lat; g->newest.lon = lon;
    g->newest.captured = now; g->newest.pending = 1;
}
static int aa_gps_take(aa_gps_latest *g, unsigned long long now,
                       aa_gps_sample *out)
{
    if (!g->newest.pending) return 0;
    g->newest.pending = 0;
    if (now < g->newest.captured || now - g->newest.captured > AA_GPS_MAX_AGE_US) {
        ++g->expired;
        return 0;
    }
    *out = g->newest;
    return 1;
}
/* Report once when another block of 60 frames has actually arrived.
 * Non-video messages must not repeat the same status indefinitely. */
static int aa_video_status_due(unsigned long frames, unsigned long *last)
{
    if (frames / 60 == *last / 60) return 0;
    *last = frames;
    return frames != 0;
}
#endif

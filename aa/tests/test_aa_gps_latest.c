#include <assert.h>
#include <stdio.h>
#include "../src/libcicaa/aa_gps_latest.h"
int main(void)
{
    aa_gps_latest g = {0};
    aa_gps_sample f;
    unsigned long last = 0;
    assert(!aa_gps_take(&g, 100, &f));
    aa_gps_put(&g, 10, 20, 100);
    aa_gps_put(&g, 11, 21, 200);
    assert(g.replaced == 1);
    assert(aa_gps_take(&g, 300, &f) && f.lat == 11 && f.lon == 21 && f.captured == 200);
    assert(!aa_gps_take(&g, 301, &f));
    aa_gps_put(&g, 10, 20, 100);
    assert(aa_gps_take(&g, 100 + AA_GPS_MAX_AGE_US, &f));
    aa_gps_put(&g, 10, 20, 100);
    assert(!aa_gps_take(&g, 101 + AA_GPS_MAX_AGE_US, &f) && g.expired == 1);
    aa_gps_put(&g, 10, 20, 100);
    assert(!aa_gps_take(&g, 99, &f) && g.expired == 2);
    aa_gps_put(&g, 1073741825, 0, 100);
    aa_gps_put(&g, -1073741825, 0, 100);
    aa_gps_put(&g, 0, 0, 0);
    assert(g.invalid == 3 && !g.newest.pending);
    aa_gps_put(&g, 1073741824, -2147483647-1, 0xffffffffULL);
    assert(aa_gps_take(&g, 0x100000001ULL, &f));
    aa_gps_put(&g, -1073741824, 0, 0x100000001ULL);
    assert(aa_gps_take(&g, 0x100000002ULL, &f));
    assert(!aa_video_status_due(0, &last));
    assert(!aa_video_status_due(59, &last));
    assert(aa_video_status_due(60, &last));
    assert(!aa_video_status_due(60, &last));
    assert(!aa_video_status_due(61, &last));
    assert(aa_video_status_due(125, &last));
    assert(!aa_video_status_due(125, &last));
    puts("PASS: newest GPS, stale/backward clock, bounds, 32-bit boundary, video status deduplication");
    return 0;
}

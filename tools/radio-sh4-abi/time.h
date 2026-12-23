#ifndef CIC_RADIO_TIME_H
#define CIC_RADIO_TIME_H
/* QNX SH4 32-bit timespec used by the already-in-car AA backend. */
typedef long time_t;
struct timespec {time_t tv_sec;long tv_nsec;};
int nanosleep(const struct timespec *,struct timespec *);
#define CLOCK_REALTIME 0
#define CLOCK_MONOTONIC 2
int clock_gettime(int,struct timespec *);
typedef long clock_t;
struct tm {int tm_sec,tm_min,tm_hour,tm_mday,tm_mon,tm_year,tm_wday,tm_yday,tm_isdst;long tm_gmtoff;const char *tm_zone;};
time_t time(time_t *);
struct tm *gmtime_r(const time_t *,struct tm *);
struct tm *gmtime(const time_t *);
clock_t clock(void);
#endif

/* Experimental AA transport; distributed under aa/LICENSE.md. */
#include "aa_tcp.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdint.h>
#include <sys/socket.h>
#include <time.h>

/* Old Neutrino may have neither MSG_NOSIGNAL nor SO_NOSIGPIPE.
 * POSIX thread-local block/drain avoids changing HmiMain's disposition.
 * Do not consume a signal that was already pending when we entered. */
#if defined(AA_TCP_FORCE_THREAD_SIGPIPE) || (!defined(MSG_NOSIGNAL) && !defined(SO_NOSIGPIPE))
#define AA_TCP_THREAD_SIGPIPE 1
#include <signal.h>
#include <pthread.h>
static int send_safe(int fd,const void *buf,size_t len)
{
    sigset_t pipe,old,pending;
    struct timespec zero={0,0};
    int n,err,was_pending,rc;
    if(sigemptyset(&pipe)||sigaddset(&pipe,SIGPIPE))return -1;
    rc=pthread_sigmask(SIG_BLOCK,&pipe,&old);
    if(rc){errno=rc;return -1;}
    if(sigpending(&pending))goto restore_error;
    was_pending=sigismember(&pending,SIGPIPE);
    if(was_pending<0)goto restore_error;
    n=(int)send(fd,buf,len,0);err=errno;
    if(n<0&&err==EPIPE&&!was_pending){
        do{rc=sigtimedwait(&pipe,NULL,&zero);}while(rc<0&&errno==EINTR);
        /* EAGAIN is normal when SIGPIPE was ignored or not generated.
         * On an unexpected drain failure leave this thread masked rather
         * than deliver a potentially fatal pending signal on restoration. */
        if(rc<0&&errno!=EAGAIN)return -1;
    }
    rc=pthread_sigmask(SIG_SETMASK,&old,NULL);
    if(rc){errno=rc;return -1;}
    errno=err;return n;
restore_error:
    err=errno;rc=pthread_sigmask(SIG_SETMASK,&old,NULL);
    errno=rc?rc:err;return -1;
}
#else
static int send_safe(int fd,const void *buf,size_t len)
{
#ifdef MSG_NOSIGNAL
    return (int)send(fd,buf,len,MSG_NOSIGNAL);
#else
    return (int)send(fd,buf,len,0);
#endif
}
#endif

static int64_t monotonic_ms(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return -1;
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

/* 1 ready, 0 deadline, -1 fatal. POLLHUP is readable (EOF or queued data). */
static int wait_fd(int fd, short events, int64_t deadline)
{
    struct pollfd p;
    int rc, remaining;
    int64_t now;
    p.fd = fd; p.events = events;
    for (;;) {
        now = monotonic_ms();
        if (now < 0) return -1;
        remaining = now >= deadline ? 0 : (int)(deadline - now);
        p.revents = 0;
        rc = poll(&p, 1, remaining);
        if (rc < 0 && errno == EINTR) {
            if (now >= deadline) return 0;
            continue;
        }
        if (rc <= 0) return rc;
        if (p.revents & POLLNVAL) { errno = EBADF; return -1; }
        if (p.revents & (events | POLLHUP | POLLERR)) return 1;
        if (now >= deadline) return 0;
    }
}

static int tcp_send(void *opaque, const unsigned char *buf, int n)
{
    struct aa_tcp *ctx = opaque;
    int sent = 0, rc;
    int64_t deadline = monotonic_ms();
    if (deadline < 0 || n < 0 || (!buf && n)) return -1;
    deadline += ctx->send_timeout_ms;
    while (sent < n) {
        int64_t now = monotonic_ms();
        if (now < 0) return -1;
        if (now >= deadline) { errno = ETIMEDOUT; return -1; }
        rc = wait_fd(ctx->fd, POLLOUT, deadline);
        if (rc <= 0) { if (!rc) errno = ETIMEDOUT; return -1; }
        rc = send_safe(ctx->fd, buf + sent, (size_t)(n - sent));
        if (rc > 0) { sent += rc; continue; }
        if (rc < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) continue;
        if (!rc) errno = EPIPE;
        return -1;
    }
    return sent;
}

static int tcp_recv(void *opaque, unsigned char *buf, int n, int timeout_ms)
{
    struct aa_tcp *ctx = opaque;
    int rc;
    int64_t deadline = monotonic_ms();
    if (deadline < 0 || !buf || n <= 0 || timeout_ms < 0) return -1;
    deadline += timeout_ms;
    for (;;) {
        rc = wait_fd(ctx->fd, POLLIN, deadline);
        if (rc <= 0) return rc;
        rc = (int)recv(ctx->fd, buf, (size_t)n, 0);
        if (rc > 0) return rc;
        if (!rc) { errno = ECONNRESET; return -1; }
        if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK) return -1;
        { int64_t now = monotonic_ms(); if (now < 0) return -1; if (now >= deadline) return 0; }
    }
}

int aa_tcp_attach(struct aa_tcp *ctx, int fd, int send_timeout_ms,
                  aa_transport_t *transport)
{
    int flags, type;
    socklen_t len = sizeof type;
    struct sockaddr_storage peer;
    socklen_t peerlen = sizeof peer;
    if (!ctx || !transport || fd < 0 || send_timeout_ms <= 0) { errno = EINVAL; return -1; }
    if (getsockopt(fd, SOL_SOCKET, SO_TYPE, &type, &len) != 0) return -1;
    if (len != sizeof type || type != SOCK_STREAM) { errno = EINVAL; return -1; }
    if (getpeername(fd, (struct sockaddr *)&peer, &peerlen) != 0) return -1;
#if !defined(AA_TCP_THREAD_SIGPIPE) && !defined(MSG_NOSIGNAL) && defined(SO_NOSIGPIPE)
    { int one = 1; if (setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one) != 0) return -1; }
#endif
    flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) return -1;
    ctx->fd = fd; ctx->send_timeout_ms = send_timeout_ms;
    transport->ctx = ctx; transport->send = tcp_send; transport->recv = tcp_recv;
    return 0;
}

/* Host-only transport test. No QNX, Wi-Fi or Android phone required. */
#include "aa_tcp.h"
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#define N (512 * 1024)
struct reader { int fd; unsigned char *data; };
static void *read_all(void *opaque)
{
    struct reader *r = opaque;
    size_t n = 0;
    while (n < N) {
        ssize_t got = read(r->fd, r->data + n, N - n);
        assert(got > 0); n += (size_t)got;
    }
    return NULL;
}
int main(void)
{
    int s[2], small = 4096, i;
    unsigned char b[16], *payload = malloc(N), *out = malloc(N);
    struct aa_tcp ctx;
    aa_transport_t t;
    pthread_t thread;
    struct reader r;
    /* The test runner may inherit SIG_IGN. Exercise fatal default explicitly. */
    {struct sigaction a;sigset_t set;
     memset(&a,0,sizeof a);a.sa_handler=SIG_DFL;assert(!sigemptyset(&a.sa_mask));
     assert(!sigaction(SIGPIPE,&a,NULL));assert(!sigemptyset(&set));assert(!sigaddset(&set,SIGPIPE));
     assert(!pthread_sigmask(SIG_UNBLOCK,&set,NULL));}
    assert(payload && out);
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, s) == 0);
    assert(aa_tcp_attach(&ctx, s[0], 2000, &t) == 0);
    assert(t.recv(t.ctx, b, sizeof b, 0) == 0);
    assert(t.recv(t.ctx, b, sizeof b, 25) == 0);
    assert(write(s[1], "abc", 3) == 3);
    assert(t.recv(t.ctx, b, 2, 100) == 2 && !memcmp(b, "ab", 2));
    assert(t.recv(t.ctx, b, sizeof b, 100) == 1 && b[0] == 'c');
    assert(setsockopt(s[0], SOL_SOCKET, SO_SNDBUF, &small, sizeof small) == 0);
    for (i = 0; i < N; ++i) payload[i] = (unsigned char)i;
    r.fd = s[1]; r.data = out;
    assert(pthread_create(&thread, NULL, read_all, &r) == 0);
    assert(t.send(t.ctx, payload, N) == N);
    assert(pthread_join(thread, NULL) == 0);
    assert(!memcmp(payload, out, N));
    ctx.send_timeout_ms = 25;
    assert(t.send(t.ctx, payload, N) < 0 && errno == ETIMEDOUT);
    close(s[1]);
    assert(t.recv(t.ctx, b, sizeof b, 100) < 0);
    assert(t.send(t.ctx, payload, 1) < 0); /* no process SIGPIPE */
    /* Thread-local fallback must neither change the disposition nor
     * consume a signal that was pending before the send. */
    {
        sigset_t one,old,cur,pending;
        struct sigaction action;
        struct timespec zero={0,0};
        assert(!sigaction(SIGPIPE,NULL,&action)&&action.sa_handler==SIG_DFL);
        assert(!pthread_sigmask(SIG_SETMASK,NULL,&cur)&&!sigismember(&cur,SIGPIPE));
        assert(!sigemptyset(&one)&&!sigaddset(&one,SIGPIPE));
        assert(!pthread_sigmask(SIG_BLOCK,&one,&old));
        assert(!pthread_kill(pthread_self(),SIGPIPE));
        assert(t.send(t.ctx,payload,1)<0);
        assert(!sigpending(&pending)&&sigismember(&pending,SIGPIPE)==1);
        assert(sigtimedwait(&one,NULL,&zero)==SIGPIPE);
        assert(!pthread_sigmask(SIG_SETMASK,&old,NULL));
        assert(!sigaction(SIGPIPE,NULL,&action)&&action.sa_handler==SIG_DFL);
    }
    close(s[0]);
    assert(socketpair(AF_UNIX, SOCK_DGRAM, 0, s) == 0);
    assert(aa_tcp_attach(&ctx, s[0], 100, &t) < 0);
    close(s[0]); close(s[1]);
    free(payload); free(out);
    puts("aa_tcp: OK (timeout, partial read/write, backpressure, EOF, no SIGPIPE, reject datagram)");
    return 0;
}

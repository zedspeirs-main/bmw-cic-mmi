#include "cp_local_byte_io.h"
#include <errno.h>
#include <string.h>
#include <fcntl.h>
#include <sys/socket.h>

#ifdef AF_UNIX
static int local_read(void *opaque, unsigned char *buf, unsigned n)
{
    struct cp_local_byte_io *s = opaque;
    int rc = (int)recv(s->fd, buf, n, 0);
    if (rc > 0) return rc;
    if (rc < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) return 0;
    return -1;
}
static int local_write(void *opaque, const unsigned char *buf, unsigned n)
{
    struct cp_local_byte_io *s = opaque;
#if defined(MSG_NOSIGNAL) && !defined(CP_RADIO_STANDALONE_SIGPIPE)
    int rc = (int)send(s->fd, buf, n, MSG_NOSIGNAL);
#else
    int rc = (int)send(s->fd, buf, n, 0);
#endif
    if (rc > 0) return rc;
    if (rc < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) return 0;
    return -1;
}
#endif /* AF_UNIX */
int cp_local_byte_io_attach(struct cp_local_byte_io *s, int fd, struct cp_byte_io *io)
{
#ifdef AF_UNIX
    struct sockaddr_storage peer;
    socklen_t plen = sizeof peer, tlen;
    int type, flags;
    if (!s || !io || fd < 0) return -1;
    memset(&peer,0,sizeof peer);
    tlen = sizeof type;
    if (getsockopt(fd, SOL_SOCKET, SO_TYPE, &type, &tlen) || tlen != sizeof type || type != SOCK_STREAM ||
        getpeername(fd, (struct sockaddr *)&peer, &plen) || plen < 2 || peer.ss_family != AF_UNIX)
        return -1;
#if !defined(MSG_NOSIGNAL) && !defined(CP_RADIO_STANDALONE_SIGPIPE)
#ifdef SO_NOSIGPIPE
    { int one = 1; if (setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one)) return -1; }
#else
    /* No global signal changes in the head unit. */
    return -1;
#endif
#endif
    flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) return -1;
    s->fd = fd; io->user = s; io->read = local_read; io->write = local_write;
    return 0;
#else
    (void)s; (void)fd; (void)io;
    return -1;
#endif
}

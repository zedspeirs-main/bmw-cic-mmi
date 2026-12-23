#ifndef CP_LOCAL_BYTE_IO_H
#define CP_LOCAL_BYTE_IO_H
#include "cp_byte_bridge.h"

/* Generic local IPC endpoint, separate from the lwIP socket namespace.
 * Accepts only an already connected AF_UNIX SOCK_STREAM; caller owns fd.
 * Nonblocking, no global SIGPIPE changes; fails closed if unsupported. */
struct cp_local_byte_io { int fd; };
int cp_local_byte_io_attach(struct cp_local_byte_io *, int fd, struct cp_byte_io *);
#endif

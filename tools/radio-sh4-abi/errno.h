#ifndef CIC_RADIO_ERRNO_H
#define CIC_RADIO_ERRNO_H
/* QNX errno values for the lwIP socket interface. */
int *__get_errno_ptr(void);
#define errno (*__get_errno_ptr())
#define EPERM 1
#define ENOENT 2
#define ESRCH 3
#define EINTR 4
#define EIO 5
#define EBADF 9
#define EAGAIN 11
#define ENOMEM 12
#define EACCES 13
#define EFAULT 14
#define EBUSY 16
#define EEXIST 17
#define ENODEV 19
#define EINVAL 22
#define ENFILE 23
#define EMFILE 24
#define ENOTTY 25
#define ENOSPC 28
#define EPIPE 32
#define ENOSYS 89
#define EOPNOTSUPP 103
#define EWOULDBLOCK EAGAIN
#define EINPROGRESS 236
#define EALREADY EBUSY
#define ENOTSOCK 238
#define EMSGSIZE 240
#define ENOPROTOOPT 242
#define EPROTONOSUPPORT 243
#define EAFNOSUPPORT 247
#define EADDRINUSE 248
#define EADDRNOTAVAIL 249
#define ENETDOWN 250
#define ENETUNREACH 251
#define ECONNABORTED 253
#define ECONNRESET 254
#define ENOBUFS 255
#define EISCONN 256
#define ENOTCONN 257
#define ETIMEDOUT 260
#define ECONNREFUSED 261
#define EHOSTUNREACH 265
#define ENOTSUP 103
#endif

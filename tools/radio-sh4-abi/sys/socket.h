#ifndef CIC_RADIO_SOCKET_H
#define CIC_RADIO_SOCKET_H
/* Native BSD socket ABI only. Never include with lwIP socket headers.
 * The storage is only a receive buffer; the family byte is at offset 1.
 * QNX 6.3.2 documents 104-byte UNIX pathname and a leading length byte. */
#include <unistd.h>
typedef uint32_t socklen_t;
struct sockaddr {uint8_t sa_len,sa_family;char data[14];};
struct sockaddr_storage {uint8_t ss_len,ss_family;uint8_t pad[126];} __attribute__((aligned(8)));
#define AF_UNIX 1
#define SOCK_STREAM 1
#define SOL_SOCKET 0xffff
#define SO_TYPE 0x1008
int socketpair(int,int,int,int [2]);
int getpeername(int,struct sockaddr *,socklen_t *);
int getsockopt(int,int,int,void *,socklen_t *);
ssize_t send(int,const void *,size_t,int);
ssize_t recv(int,void *,size_t,int);
#endif

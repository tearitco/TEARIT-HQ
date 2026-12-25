/* win-compat/more/sys/socket.h, also behind netinet/in.h, arpa/inet.h and netdb.h (2026-12-24): Linux-style sockets over Winsock. A socket is a file number from 1000 up that read, write, close, poll,
 * select and fcntl(O_NONBLOCK) accept; it cannot be given to a child program or to fdopen. AF_UNIX is not mapped. In house_posix_more_win.c. */
#ifndef HOUSE_MORE_SOCKET_H
#define HOUSE_MORE_SOCKET_H
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
typedef int socklen_t; typedef unsigned short sa_family_t; typedef uint32_t in_addr_t; typedef uint16_t in_port_t;
struct sockaddr { sa_family_t sa_family; char sa_data[14]; };
struct sockaddr_storage { sa_family_t ss_family; char pad[126] __attribute__((aligned(8))); };
struct in_addr { in_addr_t s_addr; };
struct sockaddr_in { sa_family_t sin_family; in_port_t sin_port; struct in_addr sin_addr; char sin_zero[8]; };
struct in6_addr { unsigned char s6_addr[16]; };
struct sockaddr_in6 { sa_family_t sin6_family; in_port_t sin6_port; uint32_t sin6_flowinfo; struct in6_addr sin6_addr; uint32_t sin6_scope_id; };
struct addrinfo { int ai_flags, ai_family, ai_socktype, ai_protocol; size_t ai_addrlen; char *ai_canonname; struct sockaddr *ai_addr; struct addrinfo *ai_next; };      /* Winsock's order */
#define AF_UNSPEC 0
#define AF_UNIX 1
#define AF_INET 2
#define AF_INET6 23
#define PF_INET AF_INET
#define SOCK_STREAM 1
#define SOCK_DGRAM 2
#define SOCK_CLOEXEC 0
#define SOCK_NONBLOCK 0x800
#define SOL_SOCKET 0xffff
#define SO_REUSEADDR 0x0004
#define SO_KEEPALIVE 0x0008
#define SO_BROADCAST 0x0020
#define SO_SNDBUF 0x1001
#define SO_RCVBUF 0x1002
#define SO_SNDTIMEO 0x1005
#define SO_RCVTIMEO 0x1006
#define SO_ERROR 0x1007
#define IPPROTO_TCP 6
#define IPPROTO_UDP 17
#define TCP_NODELAY 1
#define MSG_NOSIGNAL 0
#define MSG_PEEK 2
#define INADDR_ANY 0u
#define INADDR_LOOPBACK 0x7f000001u
#define INADDR_NONE 0xffffffffu
#define SHUT_RD 0
#define SHUT_WR 1
#define SHUT_RDWR 2
#define AI_PASSIVE 1
#define NI_NUMERICHOST 2
#define NI_NUMERICSERV 8
#define NI_MAXHOST 1025
#define NI_MAXSERV 32
#define INET_ADDRSTRLEN 16
#define INET6_ADDRSTRLEN 46
#define htons(x) __builtin_bswap16((uint16_t)(x))
#define ntohs(x) __builtin_bswap16((uint16_t)(x))
#define htonl(x) __builtin_bswap32((uint32_t)(x))
#define ntohl(x) __builtin_bswap32((uint32_t)(x))
int hs_socket(int f, int t, int p); int hs_connect(int s, const struct sockaddr *a, socklen_t n); int hs_bind(int s, const struct sockaddr *a, socklen_t n); int hs_listen(int s, int n); int hs_accept(int s, struct sockaddr *a, socklen_t *n);
ssize_t hs_send(int s, const void *b, size_t n, int fl); ssize_t hs_recv(int s, void *b, size_t n, int fl); ssize_t hs_sendto(int s, const void *b, size_t n, int fl, const struct sockaddr *a, socklen_t al); ssize_t hs_recvfrom(int s, void *b, size_t n, int fl, struct sockaddr *a, socklen_t *al);
int hs_setsockopt(int s, int l, int o, const void *v, socklen_t n); int hs_getsockopt(int s, int l, int o, void *v, socklen_t *n); int hs_shutdown(int s, int how); int hs_getsockname(int s, struct sockaddr *a, socklen_t *n);
int hs_getaddrinfo(const char *h, const char *p, const struct addrinfo *hint, struct addrinfo **o); void hs_freeaddrinfo(struct addrinfo *a); int hs_getnameinfo(const struct sockaddr *a, socklen_t n, char *h, size_t hn, char *s, size_t sn, int fl); const char *hs_gai_strerror(int e);
int hs_pton(int f, const char *s, void *d); const char *hs_ntop(int f, const void *s, char *d, socklen_t n); in_addr_t hs_inet_addr(const char *s); char *hs_ntoa(struct in_addr a);
#define socket hs_socket
#define connect hs_connect
#define bind hs_bind
#define listen hs_listen
#define accept hs_accept
#define send hs_send
#define recv hs_recv
#define sendto hs_sendto
#define recvfrom hs_recvfrom
#define setsockopt hs_setsockopt
#define getsockopt hs_getsockopt
#define shutdown hs_shutdown
#define getsockname hs_getsockname
#define getaddrinfo hs_getaddrinfo
#define freeaddrinfo hs_freeaddrinfo
#define getnameinfo hs_getnameinfo
#define gai_strerror hs_gai_strerror
#define inet_pton hs_pton
#define inet_ntop hs_ntop
#define inet_addr hs_inet_addr
#define inet_ntoa hs_ntoa
#define socketpair(a, b, c, d) (errno = EAFNOSUPPORT, -1)
#endif

#ifndef DOA3_LINUX_WINSOCK2_H
#define DOA3_LINUX_WINSOCK2_H

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <poll.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int SOCKET;
#define INVALID_SOCKET  (-1)
#define SOCKET_ERROR    (-1)

#define SD_RECEIVE SHUT_RD
#define SD_SEND    SHUT_WR
#define SD_BOTH    SHUT_RDWR

#define WSAEWOULDBLOCK  EWOULDBLOCK
#define WSAEINPROGRESS  EINPROGRESS
#define WSAECONNRESET   ECONNRESET
#define WSAEINTR        EINTR
#define WSAEMSGSIZE     EMSGSIZE
#define WSAETIMEDOUT    ETIMEDOUT
#define WSAEADDRINUSE   EADDRINUSE

#define MAKEWORD(a, b) ((WORD)(((BYTE)((a) & 0xff)) | ((WORD)((BYTE)((b) & 0xff))) << 8))

typedef struct WSAData {
    WORD wVersion;
    WORD wHighVersion;
    char szDescription[257];
    char szSystemStatus[129];
} WSADATA, *LPWSADATA;

static inline int WSAStartup(WORD wVersionRequested, LPWSADATA lpWSAData) {
    if (lpWSAData) {
        memset(lpWSAData, 0, sizeof(*lpWSAData));
        lpWSAData->wVersion = wVersionRequested;
        lpWSAData->wHighVersion = wVersionRequested;
    }
    return 0;
}
static inline int WSACleanup(void) { return 0; }
static inline int WSAGetLastError(void) { return errno; }
static inline int closesocket(SOCKET s) { return close(s); }
static inline int ioctlsocket(SOCKET s, long cmd, unsigned long *argp) {
    if (cmd == (long)FIONBIO && argp) {
        int fl = fcntl(s, F_GETFL, 0);
        if (fl < 0) return SOCKET_ERROR;
        fl = *argp ? (fl | O_NONBLOCK) : (fl & ~O_NONBLOCK);
        return fcntl(s, F_SETFL, fl) < 0 ? SOCKET_ERROR : 0;
    }
    return ioctl(s, (unsigned long)cmd, argp);
}
static inline int WSAIoctl(SOCKET s, DWORD code, LPVOID inbuf, DWORD inlen,
                           LPVOID outbuf, DWORD outlen, LPDWORD ret, LPVOID ov, LPVOID cb) {
    (void)s; (void)code; (void)inbuf; (void)inlen; (void)outbuf; (void)outlen; (void)ov; (void)cb;
    if (ret) *ret = 0;
    return 0;
}

typedef struct pollfd WSAPOLLFD;
static inline int WSAPoll(WSAPOLLFD *fds, ULONG nfds, INT timeout) {
    return poll(fds, (nfds_t)nfds, timeout);
}

#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET 0x9800000Cu
#endif

#ifdef __cplusplus
}
#endif

#endif /* DOA3_LINUX_WINSOCK2_H */

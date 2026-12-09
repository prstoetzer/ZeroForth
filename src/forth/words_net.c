// SPDX-License-Identifier: MIT
//
// Networking: TCP and UDP sockets.  Sockets are file ids, so READ-FILE,
// WRITE-FILE, READ-LINE, READ-AVAILABLE and CLOSE-FILE work on them.
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "zf.h"

static FILE *wrap(int fd) {
    FILE *f = fdopen(fd, "r+");
    if (!f) {
        close(fd);
        return NULL;
    }
    setvbuf(f, NULL, _IONBF, 0);
    return f;
}

static void w_tcp_connect(void) {
    // ( c-addr u port -- fileid ior )
    NEED(3);
    cell port = DPOP(), u = DPOP();
    char *a = (char *)DPOP();
    char host[256], ports[16];
    snprintf(host, sizeof host, "%.*s", (int)(u > 255 ? 255 : u), a);
    snprintf(ports, sizeof ports, "%ld", (long)port);
    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    int gr = getaddrinfo(host, ports, &hints, &res);
    if (gr != 0) {
        snprintf(zf_err_detail, sizeof zf_err_detail, "%s", host);
        DPUSH(0);
        DPUSH(IOR(gr == EAI_SYSTEM ? errno : EHOSTUNREACH));
        return;
    }
    int fd = -1, err = ECONNREFUSED;
    for (struct addrinfo *p = res; p; p = p->ai_next) {
        fd = socket(p->ai_family, p->ai_socktype | SOCK_CLOEXEC, p->ai_protocol);
        if (fd < 0) {
            err = errno;
            continue;
        }
        // Connect with a timeout so a dead host cannot hang the system.
        fcntl(fd, F_SETFL, O_NONBLOCK);
        int r = connect(fd, p->ai_addr, p->ai_addrlen);
        if (r != 0 && errno == EINPROGRESS) {
            struct pollfd pf = {fd, POLLOUT, 0};
            int waited = 0;
            while ((r = poll(&pf, 1, 100)) == 0 && waited < 10000 && !vm.irq) waited += 100;
            int soerr = ETIMEDOUT;
            socklen_t sl = sizeof soerr;
            if (r > 0) getsockopt(fd, SOL_SOCKET, SO_ERROR, &soerr, &sl);
            r = (r > 0 && soerr == 0) ? 0 : -1;
            if (r != 0) errno = soerr;
        }
        if (r == 0) {
            fcntl(fd, F_SETFL, 0);
            break;
        }
        err = errno;
        close(fd);
        fd = -1;
    }
    freeaddrinfo(res);
    if (fd < 0) {
        DPUSH(0);
        DPUSH(IOR(err));
        return;
    }
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
    FILE *f = wrap(fd);
    DPUSH(f);
    DPUSH(f ? 0 : IOR(errno));
}

static void w_tcp_listen(void) {
    // ( port -- fileid ior )
    NEED(1);
    cell port = DPOP();
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        DPUSH(0);
        DPUSH(IOR(errno));
        return;
    }
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof sa);
    sa.sin_family = AF_INET;
    sa.sin_port = htons((uint16_t)port);
    sa.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(fd, (struct sockaddr *)&sa, sizeof sa) != 0 || listen(fd, 4) != 0) {
        int e = errno;
        close(fd);
        DPUSH(0);
        DPUSH(IOR(e));
        return;
    }
    FILE *f = wrap(fd);
    DPUSH(f);
    DPUSH(f ? 0 : IOR(errno));
}

static void w_tcp_accept(void) {
    // ( lfileid -- fileid ior ) (TCP-ACCEPT): TCP-ACCEPT in the kernel waits
    // with MS first, so other tasks run; this loop only covers direct use.
    NEED(1);
    FILE *lf = (FILE *)DPOP();
    int lfd = fileno(lf);
    for (;;) {
        struct pollfd pf = {lfd, POLLIN, 0};
        int r = poll(&pf, 1, 100);
        if (vm.irq) {
            vm.irq = 0;
            THROW(-28);
        }
        if (r > 0) break;
    }
    int fd = accept4(lfd, NULL, NULL, SOCK_CLOEXEC);
    if (fd < 0) {
        DPUSH(0);
        DPUSH(IOR(errno));
        return;
    }
    FILE *f = wrap(fd);
    DPUSH(f);
    DPUSH(f ? 0 : IOR(errno));
}

static void w_udp_open(void) {
    // ( port -- fileid ior ) port 0 picks a free port
    NEED(1);
    cell port = DPOP();
    int fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        DPUSH(0);
        DPUSH(IOR(errno));
        return;
    }
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &one, sizeof one);
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof sa);
    sa.sin_family = AF_INET;
    sa.sin_port = htons((uint16_t)port);
    sa.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(fd, (struct sockaddr *)&sa, sizeof sa) != 0) {
        int e = errno;
        close(fd);
        DPUSH(0);
        DPUSH(IOR(e));
        return;
    }
    FILE *f = wrap(fd);
    DPUSH(f);
    DPUSH(f ? 0 : IOR(errno));
}

static void w_udp_send(void) {
    // ( c-addr u host-addr host-u port fileid -- ior )
    NEED(6);
    FILE *f = (FILE *)DPOP();
    cell port = DPOP(), hu = DPOP();
    char *ha = (char *)DPOP();
    cell u = DPOP();
    char *a = (char *)DPOP();
    char host[256], ports[16];
    snprintf(host, sizeof host, "%.*s", (int)(hu > 255 ? 255 : hu), ha);
    snprintf(ports, sizeof ports, "%ld", (long)port);
    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(host, ports, &hints, &res) != 0 || !res) {
        DPUSH(IOR(EHOSTUNREACH));
        return;
    }
    ssize_t n = sendto(fileno(f), a, (size_t)u, 0, res->ai_addr, res->ai_addrlen);
    freeaddrinfo(res);
    DPUSH(n < 0 ? IOR(errno) : 0);
}

static void w_udp_recv(void) {
    // ( c-addr u fileid -- n ior ) n = 0 when nothing has arrived
    NEED(3);
    FILE *f = (FILE *)DPOP();
    cell u = DPOP();
    char *a = (char *)DPOP();
    ssize_t n = recv(fileno(f), a, (size_t)u, MSG_DONTWAIT);
    if (n < 0) {
        DPUSH(0);
        DPUSH(errno == EAGAIN || errno == EWOULDBLOCK ? 0 : IOR(errno));
        return;
    }
    DPUSH(n);
    DPUSH(0);
}

static void w_hostname(void) {
    static char h[256];
    if (gethostname(h, sizeof h) != 0) h[0] = 0;
    DPUSH(h);
    DPUSH(strlen(h));
}

static void w_ip_address(void) {
    static char buf[64];
    buf[0] = 0;
    struct ifaddrs *ifs;
    if (getifaddrs(&ifs) == 0) {
        for (struct ifaddrs *i = ifs; i; i = i->ifa_next) {
            if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET) continue;
            if (i->ifa_flags & IFF_LOOPBACK) continue;
            inet_ntop(AF_INET, &((struct sockaddr_in *)i->ifa_addr)->sin_addr, buf, sizeof buf);
            break;
        }
        freeifaddrs(ifs);
    }
    DPUSH(buf);
    DPUSH(strlen(buf));
}

static const CWord net_words[] = {
    {"TCP-CONNECT", w_tcp_connect, 0},
    {"TCP-LISTEN", w_tcp_listen, 0},
    {"(TCP-ACCEPT)", w_tcp_accept, 0},
    {"UDP-OPEN", w_udp_open, 0},
    {"UDP-SEND", w_udp_send, 0},
    {"UDP-RECV", w_udp_recv, 0},
    {"HOSTNAME", w_hostname, 0},
    {"IP-ADDRESS", w_ip_address, 0},
};

void words_net_init(void) { VM_REGISTER(net_words); }

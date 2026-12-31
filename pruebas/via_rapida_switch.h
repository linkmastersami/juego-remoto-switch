// The little of the console that UdpmVideo.c needs, on a computer.
#pragma once
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;
#define BIT(n) (1u << (n))
#define NetworkSupportLine(...) (printf("  sala: " __VA_ARGS__), puts(""))
#define g_bsdErrno errno
#define bsdSendTo sendto
#define bsdPoll poll
#define bsdBind bind
#define bsdClose close
static inline u64 armGetSystemTick(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (u64)t.tv_sec * 1000000000ull + (u64)t.tv_nsec; }
static inline u64 armTicksToNs(u64 t) { return t; }
static inline void svcSleepThread(u64 ns) { usleep((useconds_t)(ns / 1000)); }
static inline void randomGet(void *p, size_t n) { for (size_t i = 0; i < n; i++) ((u8 *)p)[i] = (u8)rand(); }
int SocketUdp(void);
ssize_t Oye(int s, void *b, size_t n, int f, struct sockaddr *a, socklen_t *l); // deaf for a while
#define bsdRecvFrom Oye
static inline bool SocketMakeNonBlocking(int s) { return fcntl(s, F_SETFL, O_NONBLOCK) == 0; }
static inline bool SocketPeer(int s, struct sockaddr_in *a) { socklen_t n = sizeof(*a); return getpeername(s, (struct sockaddr *)a, &n) == 0; }
static inline u32 SocketResolveHostV4(const char *h) { return INADDR_NONE; }
static inline u32 SocketBsdSessions(void) { return 9; }
static inline bool Directo_Es(int s) { return false; }
static inline bool Directo_EnCasa(int s) { return false; }
static inline ssize_t Directo_EnviaSuelto(int s, const void *d, size_t n) { return -1; }
static inline ssize_t Directo_RecibeSuelto(int s, void *d, size_t n) { return -1; }
void NxrpVideo_RequestKeyframe(void);
static inline u32 NxrpVideo_SourceEpoch(void) { return 1; }

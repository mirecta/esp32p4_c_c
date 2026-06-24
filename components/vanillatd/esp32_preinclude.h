// Force-included before every vanillatd translation unit.
//
// Problem: function.h includes "common/sockets.h" which pulls in lwIP → FreeRTOS
// task.h → list.h.  FreeRTOS's list.h and Vanilla Conquer's list.h both use
// "#ifndef LIST_H" as their include guard, so FreeRTOS's version wins and
// ListClass is never defined, causing a cascade of "not declared" errors.
//
// Fix: define COMMON_SOCKETS_H here so sockets.h's content is skipped entirely,
// preventing the lwIP/FreeRTOS pull-in before the game headers can define their types.
// We don't need real socket I/O (NONETWORK is always set).

#define COMMON_SOCKETS_H

// Minimal socket stubs so any headers that reference these outside
// NONETWORK guards still compile:
#ifndef _WIN32
typedef int SOCKET;
#define INVALID_SOCKET  (-1)
#define SOCKET_ERROR    (-1)
#define closesocket(fd)         (void)(fd)
#define ioctlsocket(fd, req, p) (void)(fd)
#define LastSocketError         (0)

// fd_set — needed by wsproto.h even with NONETWORK; use the real system header.
// newlib's sys/select.h only includes cdefs/sigset/timeval, no lwIP/FreeRTOS chain.
#include <sys/select.h>

// wwstd.h defines 'inline static char* strupr(char*)'. With -fpermissive the compiler
// allows it even though some system header already declared 'extern char* strupr(char*)'.
// The result: all compiled objects emit strupr with EXTERNAL linkage → multiple definition
// at link time. Rename the game's version to keep internal linkage per TU.
#define strupr __vc_strupr
#endif

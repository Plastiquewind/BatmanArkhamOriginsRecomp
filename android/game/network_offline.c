/*
 * network_offline.c - name lookups through getaddrinfo answer "host not found".
 *
 * The WB ID sign-in resolves its servers' hosts this way before its HTTP requests. The port does not use the
 * game's online services, so every lookup fails at once with WSAHOST_NOT_FOUND, as on a PC whose network cannot
 * reach them: the sign-in gives up quietly and the game goes on to its main menu. (The host has no getaddrinfo;
 * gethostbyname, which the game uses for its own address, stays the host's.)
 *
 * getaddrinfo(pNodeName, pServiceName, pHints, ppResult) and freeaddrinfo(pAddrInfo) are stdcall (WSAAPI).
 */
#include "host.h"

#define WSAHOST_NOT_FOUND 11001u

static void ws2_getaddrinfo(void)
{
    static int logged;
    if (!logged++) void_log("[network] getaddrinfo: the port has no online services; host not found");
    if (ARG(3) && void_vm_writable(ARG(3), 4)) MEM32(ARG(3)) = 0;
    void_set_last_error(WSAHOST_NOT_FOUND);
    g_eax = WSAHOST_NOT_FOUND;
    g_esp += 4u + 16u;
}

static void ws2_freeaddrinfo(void)
{
    g_esp += 4u + 4u;
}

static const void_shim ws2_getaddrinfo_shim VOID_SHIM_SECTION = { "ws2_32.dll", "getaddrinfo", 0, ws2_getaddrinfo };
static const void_shim ws2_freeaddrinfo_shim VOID_SHIM_SECTION = { "ws2_32.dll", "freeaddrinfo", 0, ws2_freeaddrinfo };

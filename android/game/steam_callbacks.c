/*
 * steam_callbacks.c - Steam call results for the fake Steam (steam.c).
 *
 * A Steam API call that answers later (it returns a SteamAPICall_t) reports its result through the
 * CCallResult object the game registered for that handle with SteamAPI_RegisterCallResult; Steam calls the object
 * from SteamAPI_RunCallbacks. The fake Steam answers such a call with a handle and a result at once
 * (steam_call_result_post), and the next SteamAPI_RunCallbacks after the game registered for the handle delivers it.
 *
 * Without this the game waited for answers that never came: its WB ID sign-in asks for an encrypted app ticket
 * (ISteamUser::RequestEncryptedAppTicket) and showed "busy" for about half a minute. See steam_answers.c for the
 * ticket it gets now.
 *
 * CCallbackBase as the game's compiler laid it out: vtable, m_nCallbackFlags (uint8 at +4), m_iCallback (int at +8).
 * MSVC puts overloaded virtual functions into the vtable in reverse order of declaration, so slot 0 is
 * Run(void *pvParam, bool bIOFailure, SteamAPICall_t), slot 1 Run(void *pvParam) and slot 2 GetCallbackSizeBytes().
 * Slot 0 is thiscall and pops its 16 bytes of arguments; void_call_guest checks that it did.
 */
#include "host.h"
#include <pthread.h>

#define RET(eax_value, argc) do { g_eax = (uint32_t)(eax_value); g_esp += 4u + 4u * (uint32_t)(argc); return; } while (0)

#define MAX_RESULTS 32
#define MAX_PAYLOAD 64

typedef struct { uint64_t handle; int callback; uint32_t size; uint8_t payload[MAX_PAYLOAD]; } pending_result;
typedef struct { uint32_t object; uint64_t handle; } registered_result;

static pthread_mutex_t steam_lock = PTHREAD_MUTEX_INITIALIZER;
static pending_result pending[MAX_RESULTS];
static int pending_count;
static registered_result registered[MAX_RESULTS];
static int registered_count;
static uint64_t next_handle = 1;

/* A call that answers later: its handle, with `payload` (the callback struct `callback`) delivered on the next
 * SteamAPI_RunCallbacks after the game registered for it. 0 (k_uAPICallInvalid) when the table is full. */
uint64_t steam_call_result_post(int callback, const void *payload, uint32_t size)
{
    if (size > MAX_PAYLOAD) return 0;
    pthread_mutex_lock(&steam_lock);
    uint64_t handle = 0;
    if (pending_count < MAX_RESULTS) {
        handle = next_handle++;
        pending_result *p = &pending[pending_count++];
        p->handle = handle; p->callback = callback; p->size = size;
        memcpy(p->payload, payload, size);
    }
    pthread_mutex_unlock(&steam_lock);
    return handle;
}

/* SteamAPI_RegisterCallResult(CCallbackBase *pCallback, SteamAPICall_t hAPICall), cdecl. */
static void steam_register_call_result(void)
{
    uint32_t object = ARG(0);
    uint64_t handle = (uint64_t)ARG(1) | (uint64_t)ARG(2) << 32;
    if (object && handle) {
        pthread_mutex_lock(&steam_lock);
        int i = 0;
        while (i < registered_count && registered[i].object != object) ++i;
        if (i < MAX_RESULTS) {
            registered[i].object = object; registered[i].handle = handle;
            if (i == registered_count) ++registered_count;
        }
        pthread_mutex_unlock(&steam_lock);
    }
    RET(0, 0);
}

/* SteamAPI_UnregisterCallResult(CCallbackBase *pCallback, SteamAPICall_t hAPICall), cdecl. */
static void steam_unregister_call_result(void)
{
    uint32_t object = ARG(0);
    uint64_t handle = (uint64_t)ARG(1) | (uint64_t)ARG(2) << 32;
    pthread_mutex_lock(&steam_lock);
    for (int i = 0; i < registered_count; ++i)
        if (registered[i].object == object && registered[i].handle == handle) {
            registered[i] = registered[--registered_count];
            break;
        }
    pthread_mutex_unlock(&steam_lock);
    RET(0, 0);
}

/* SteamAPI_RunCallbacks(), cdecl: delivers each pending result whose handle has a registered object. */
static void steam_run_callbacks(void)
{
    for (;;) {
        uint32_t object = 0;
        pending_result result;
        pthread_mutex_lock(&steam_lock);
        for (int p = 0; p < pending_count && !object; ++p)
            for (int r = 0; r < registered_count; ++r)
                if (registered[r].handle == pending[p].handle) {
                    object = registered[r].object;
                    result = pending[p];
                    pending[p] = pending[--pending_count];
                    registered[r] = registered[--registered_count];
                    break;
                }
        pthread_mutex_unlock(&steam_lock);
        if (!object) break;
        int expected = (int)MEM32(object + 8);
        if (expected != result.callback) {
            void_log("[steam] call result %llu: object %08X expects callback %d, not %d; dropped",
                     (unsigned long long)result.handle, object, expected, result.callback);
            continue;
        }
        void_log("[steam] call result %llu: callback %d to %08X", (unsigned long long)result.handle,
                 result.callback, object);
        uint32_t param = void_galloc(result.size);
        memcpy(GPTR(param), result.payload, result.size);
        uint32_t args[4] = { param, 0 /* bIOFailure */, (uint32_t)result.handle, (uint32_t)(result.handle >> 32) };
        void_call_guest_this(MEM32(MEM32(object)), object, 4, args);
        void_gfree(param);
    }
    RET(0, 0);
}

static const void_shim steam_RegisterCallResult_shim VOID_SHIM_SECTION =
    { "steam_api.dll", "SteamAPI_RegisterCallResult", 0, steam_register_call_result };
static const void_shim steam_UnregisterCallResult_shim VOID_SHIM_SECTION =
    { "steam_api.dll", "SteamAPI_UnregisterCallResult", 0, steam_unregister_call_result };
static const void_shim steam_RunCallbacks_shim VOID_SHIM_SECTION =
    { "steam_api.dll", "SteamAPI_RunCallbacks", 0, steam_run_callbacks };

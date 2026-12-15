/* APEX clothing's two "can AVX be used" checks. Each reads CPUID leaf 1 and, when OSXSAVE and AVX are both set
 * (the host's CPUID reports a Ryzen that has them), reads XCR0 with xgetbv, which the lifter does not lift. The
 * wraps give the answer the original gives when XCR0 lacks the AVX state (XCR0 = 3: x87 and SSE only): AVX is not
 * usable, so APEX keeps its SSE paths, the only ones the lift can run. Neither body is called.
 *
 * sub_3609E9B0 (APEX_ClothingCHECKED_x86.dll): returns 0 in eax; plain ret.
 * sub_3613F010 (APEX_ClothingCHECKED_x86.dll): stores 0 at 0x36181640, returns 0 in eax; plain ret. */
#include "host.h"

void __wrap_sub_3609E9B0(void);
void __wrap_sub_3613F010(void);

static void apex_avx_log(void)
{
    static int logged;
    if (!logged) {
        logged = 1;
        void_log("[apex] AVX check: XCR0 without AVX state, SSE paths");
    }
}

void __wrap_sub_3609E9B0(void)
{
    apex_avx_log();
    g_eax = 0;
    g_esp += 4u; /* ret */
}

void __wrap_sub_3613F010(void)
{
    apex_avx_log();
    MEM32(0x36181640u) = 0;
    g_eax = 0;
    g_esp += 4u; /* ret */
}

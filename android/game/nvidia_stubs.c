/* NVIDIA GameWorks libraries the game imports (ambient occlusion, depth of field, shadows, particle shadows,
 * options). They are not lifted and the port has no D3D11 path for them, so each entry point reports
 * "not available" (status 1, not OK in the status enums) and writes nothing. Calling convention assumed cdecl
 * (the caller pops) for every entry point; no output is written. Effects that depend on these stay off. */
#include "host.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NV_NOT_AVAILABLE 1u
#define RET_NV(v) do { g_eax = (uint32_t)(v); g_esp += 4u; return; } while (0)

static void nv_stub_0(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_1(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_2(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_3(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_4(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_5(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_6(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_7(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_8(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_9(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_10(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_11(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_12(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_13(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_14(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_15(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_16(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_17(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_18(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_19(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_20(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_21(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_22(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_23(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_24(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_25(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_26(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_27(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_28(void) { RET_NV(NV_NOT_AVAILABLE); }
static void nv_stub_29(void) { RET_NV(NV_NOT_AVAILABLE); }
/* GFSDK_GSA options: the store behind the game's graphics menu. A value is 4 bytes, passed by value to
 * SetOptionValue(value, name) and written by GetOptionValue(&value, name): an int (type 0), a float (1), a pointer
 * to a wide string (2, an enum: the game compares the text, 00F65860) or a bool byte (3). RegisterOption(desc) gets
 * {name (wide), default value, type, ...}. The values are kept here, SaveConfigFile writes them to
 * userdata/gsa_options.txt (name, type, value; enums as their text) and LoadConfigFile reads them back, the text of
 * an enum into a guest copy. An unknown name reads 0. */
#define GSA_OPTIONS 64
#define GSA_NAME 64
static struct { uint16_t name[GSA_NAME]; uint32_t value, type; } gsa_options[GSA_OPTIONS];
static int gsa_count;

static int gsa_read_name(uint32_t va, uint16_t *out)
{
    if (!va || !void_vm_readable(va, 2)) return 0;
    for (int i = 0; i < GSA_NAME; ++i) {
        if (!void_vm_readable(va + 2u * (uint32_t)i, 2)) return 0;
        out[i] = *(const uint16_t *)GPTR(va + 2u * (uint32_t)i);
        if (!out[i]) return 1;
    }
    out[GSA_NAME - 1] = 0;
    return 1;
}

static int gsa_find(const uint16_t *name)
{
    for (int i = 0; i < gsa_count; ++i)
        if (!memcmp(gsa_options[i].name, name, sizeof gsa_options[i].name)) return i;
    return -1;
}

#define GSA_OK 0u
static void gsa_trace(const char *what)
{
    static int traced;
    if (traced++ < 48)
        void_log("[gsa] %s(%08X, %08X, %08X)", what, MEM32(g_esp + 4u), MEM32(g_esp + 8u), MEM32(g_esp + 12u));
}
/* InitializeSDK succeeds: the game registers its options only after it does, yet reads them either way. */
static void nv_stub_34(void) { gsa_trace("InitializeSDK"); RET_NV(GSA_OK); }
static void nv_stub_37(void) { gsa_trace("ReleaseSDK"); RET_NV(GSA_OK); }
static void gsa_ascii(const uint16_t *name, char *out)
{
    for (int k = 0; k < GSA_NAME; ++k) out[k] = (char)(name[k] < 128 ? name[k] : '?');
    out[GSA_NAME - 1] = 0;
}

static void gsa_path(char *path, size_t size) { snprintf(path, size, "%s/gsa_options.txt", void_data_dir()); }

static void nv_stub_31(void) /* GFSDK_GSA_SaveConfigFile */
{
    gsa_trace("SaveConfigFile");
    char path[1100], tmp[1110];
    gsa_path(path, sizeof path);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *file = fopen(tmp, "w");
    if (!file) { void_log("[gsa] cannot write %s", tmp); RET_NV(NV_NOT_AVAILABLE); }
    for (int i = 0; i < gsa_count; ++i) {
        char name[GSA_NAME];
        gsa_ascii(gsa_options[i].name, name);
        uint32_t value = gsa_options[i].value;
        if (gsa_options[i].type == 2) {
            uint16_t text[GSA_NAME] = { 0 };
            char ascii[GSA_NAME];
            if (!gsa_read_name(value, text)) continue;
            gsa_ascii(text, ascii);
            fprintf(file, "%s\t2\t%s\n", name, ascii);
        } else {
            if (gsa_options[i].type == 3) value &= 0xFFu;
            fprintf(file, "%s\t%u\t%08X\n", name, gsa_options[i].type, value);
        }
    }
    int failed = ferror(file) | fclose(file);
    if (failed || rename(tmp, path)) { void_log("[gsa] cannot write %s", path); RET_NV(NV_NOT_AVAILABLE); }
    void_log("[gsa] saved %d options", gsa_count);
    RET_NV(GSA_OK);
}

static void nv_stub_32(void) /* GFSDK_GSA_LoadConfigFile */
{
    gsa_trace("LoadConfigFile");
    char path[1100], line[256];
    gsa_path(path, sizeof path);
    FILE *file = fopen(path, "r");
    if (!file) RET_NV(NV_NOT_AVAILABLE);   /* the registered defaults stay */
    int loaded = 0;
    while (fgets(line, sizeof line, file)) {
        line[strcspn(line, "\r\n")] = 0;
        char *type_text = strchr(line, '\t'), *value_text = type_text ? strchr(type_text + 1, '\t') : NULL;
        if (!value_text) continue;
        *type_text++ = 0; *value_text++ = 0;
        uint16_t name[GSA_NAME] = { 0 };
        for (int k = 0; k < GSA_NAME - 1 && line[k]; ++k) name[k] = (uint8_t)line[k];
        int i = gsa_find(name);
        uint32_t type = (uint32_t)strtoul(type_text, NULL, 10);
        if (i < 0 || type != gsa_options[i].type) continue;   /* only options the game registered, as registered */
        if (type == 2) {
            size_t length = strlen(value_text) + 1;
            uint32_t copy = length <= GSA_NAME ? void_galloc((uint32_t)length * 2u) : 0;
            if (!copy) continue;
            for (size_t k = 0; k < length; ++k) MEM16(copy + 2u * (uint32_t)k) = (uint8_t)value_text[k];
            gsa_options[i].value = copy;
        } else {
            gsa_options[i].value = (uint32_t)strtoul(value_text, NULL, 16);
        }
        ++loaded;
    }
    fclose(file);
    void_log("[gsa] loaded %d options", loaded);
    RET_NV(GSA_OK);
}

static void nv_stub_35(void) /* GFSDK_GSA_SetOptionValue(value, const wchar_t *name) */
{
    uint16_t name[GSA_NAME] = { 0 };
    int i = gsa_read_name(MEM32(g_esp + 8u), name) ? gsa_find(name) : -1;
    if (i < 0) RET_NV(NV_NOT_AVAILABLE);
    gsa_options[i].value = MEM32(g_esp + 4u);
    char ascii[GSA_NAME];
    gsa_ascii(name, ascii);
    void_log("[gsa] SetOptionValue(%s) %08X", ascii, gsa_options[i].value);
    RET_NV(GSA_OK);
}
static void nv_stub_36(void) { gsa_trace("CheckForDirtyOptions"); RET_NV(NV_NOT_AVAILABLE); }

static void nv_stub_33(void) /* GFSDK_GSA_RegisterOption(const desc *) */
{
    uint32_t desc = MEM32(g_esp + 4u);
    uint16_t name[GSA_NAME] = { 0 };
    if (desc && void_vm_readable(desc, 8) && gsa_read_name(MEM32(desc), name)) {
        int i = gsa_find(name);
        if (i < 0 && gsa_count < GSA_OPTIONS) { i = gsa_count++; memcpy(gsa_options[i].name, name, sizeof name); }
        if (i >= 0) { gsa_options[i].value = MEM32(desc + 4u); gsa_options[i].type = MEM32(desc + 8u); }
        char ascii[GSA_NAME];
        for (int k = 0; k < GSA_NAME; ++k) ascii[k] = (char)(name[k] < 128 ? name[k] : '?');
        ascii[GSA_NAME - 1] = 0;
        void_log("[gsa] RegisterOption(%s) type %u default %08X", ascii, MEM32(desc + 8u), MEM32(desc + 4u));
        RET_NV(GSA_OK);
    }
    RET_NV(NV_NOT_AVAILABLE);
}

static void nv_stub_30(void) /* GFSDK_GSA_GetOptionValue(value *, const wchar_t *name) */
{
    uint32_t out = MEM32(g_esp + 4u);
    uint16_t name[GSA_NAME] = { 0 };
    int i = gsa_read_name(MEM32(g_esp + 8u), name) ? gsa_find(name) : -1;
    if (out && void_vm_writable(out, 4)) MEM32(out) = i >= 0 ? gsa_options[i].value : 0u;
    static int unknown_logged;
    if (i < 0 && unknown_logged < 32) {
        char ascii[GSA_NAME];
        for (int k = 0; k < GSA_NAME; ++k) ascii[k] = (char)(name[k] < 128 ? name[k] : '?');
        ascii[GSA_NAME - 1] = 0;
        void_log("[gsa] GetOptionValue(%s): not registered, value 0", ascii);
        ++unknown_logged;
    }
    RET_NV(i >= 0 ? GSA_OK : NV_NOT_AVAILABLE);
}

static const void_shim nv_stub_0_shim VOID_SHIM_SECTION = { "GFSDK_SSAO.win32.dll", "?GFSDK_SSAO_CreateContext@@YA?AW4GFSDK_SSAO_Status@@PAUID3D11Device@@PAPAVGFSDK_SSAO_Context@@I@Z", 0, nv_stub_0 };
static const void_shim nv_stub_1_shim VOID_SHIM_SECTION = { "GFSDK_NVDOF_LIB.win32.dll", "?NVSDK_DOF_D3D11_SetBokehParameters@@YA?AW4NVSDK_DOF_Status@@MMMMMMMMMMM@Z", 0, nv_stub_1 };
static const void_shim nv_stub_2_shim VOID_SHIM_SECTION = { "GFSDK_NVDOF_LIB.win32.dll", "?NVSDK_DOF_D3D11_SetParameters@@YA?AW4NVSDK_DOF_Status@@MMMMMMMM@Z", 0, nv_stub_2 };
static const void_shim nv_stub_3_shim VOID_SHIM_SECTION = { "GFSDK_NVDOF_LIB.win32.dll", "?NVSDK_DOF_D3D11_ReleaseSwapChain@@YA?AW4NVSDK_DOF_Status@@XZ", 0, nv_stub_3 };
static const void_shim nv_stub_4_shim VOID_SHIM_SECTION = { "GFSDK_NVDOF_LIB.win32.dll", "?NVSDK_DOF_D3D11_Initialize@@YA?AW4NVSDK_DOF_Status@@PAUID3D11Device@@_N1@Z", 0, nv_stub_4 };
static const void_shim nv_stub_5_shim VOID_SHIM_SECTION = { "GFSDK_NVDOF_LIB.win32.dll", "?NVSDK_DOF_D3D11_SetBokehShape@@YA?AW4NVSDK_DOF_Status@@W4NVSDK_DOF_BokehShape@@@Z", 0, nv_stub_5 };
static const void_shim nv_stub_6_shim VOID_SHIM_SECTION = { "GFSDK_NVDOF_LIB.win32.dll", "?NVSDK_DOF_D3D11_RenderDOF@@YA?AW4NVSDK_DOF_Status@@PAUID3D11DeviceContext@@PAUID3D11ShaderResourceView@@1PAUID3D11RenderTargetView@@HH@Z", 0, nv_stub_6 };
static const void_shim nv_stub_7_shim VOID_SHIM_SECTION = { "GFSDK_ShadowLib.win32.dll", "?NV_ShadowLib_GetVersion@@YA?AW4NV_ShadowLib_Status@@PAM@Z", 0, nv_stub_7 };
static const void_shim nv_stub_8_shim VOID_SHIM_SECTION = { "GFSDK_ShadowLib.win32.dll", "?NV_ShadowLib_AddBuffer@@YA?AW4NV_ShadowLib_Status@@QIAUNV_ShadowLib_Ctx@@PAUNV_ShadowLib_BufferDesc@@PAPAI@Z", 0, nv_stub_8 };
static const void_shim nv_stub_9_shim VOID_SHIM_SECTION = { "GFSDK_ShadowLib.win32.dll", "?NV_ShadowLib_RemoveBuffer@@YA?AW4NV_ShadowLib_Status@@QIAUNV_ShadowLib_Ctx@@PAPAI@Z", 0, nv_stub_9 };
static const void_shim nv_stub_10_shim VOID_SHIM_SECTION = { "GFSDK_ShadowLib.win32.dll", "?NV_ShadowLib_ClearBuffer@@YA?AW4NV_ShadowLib_Status@@QIAUNV_ShadowLib_Ctx@@PAI@Z", 0, nv_stub_10 };
static const void_shim nv_stub_11_shim VOID_SHIM_SECTION = { "GFSDK_ShadowLib.win32.dll", "?NV_ShadowLib_FinalizeBuffer@@YA?AW4NV_ShadowLib_Status@@QIAUNV_ShadowLib_Ctx@@PAIPAPAUID3D11ShaderResourceView@@@Z", 0, nv_stub_11 };
static const void_shim nv_stub_12_shim VOID_SHIM_SECTION = { "GFSDK_ShadowLib.win32.dll", "?NV_ShadowLib_DevModeClearMapRegion@@YA?AW4NV_ShadowLib_Status@@QIAUNV_ShadowLib_Ctx@@PAUID3D11RenderTargetView@@Ugfsdk_float2@@2@Z", 0, nv_stub_12 };
static const void_shim nv_stub_13_shim VOID_SHIM_SECTION = { "GFSDK_ShadowLib.win32.dll", "?NV_ShadowLib_RenderBufferUsingExternalMap@@YA?AW4NV_ShadowLib_Status@@QIAUNV_ShadowLib_Ctx@@PAUNV_ShadowLib_ExternalMapDesc@@PAUID3D11ShaderResourceView@@PAIPAUNV_ShadowLib_BufferRenderParams@@@Z", 0, nv_stub_13 };
static const void_shim nv_stub_14_shim VOID_SHIM_SECTION = { "GFSDK_ShadowLib.win32.dll", "?NV_ShadowLib_OpenDX@@YA?AW4NV_ShadowLib_Status@@MQIAUNV_ShadowLib_Ctx@@QIAUID3D11Device@@QIAUID3D11DeviceContext@@PAUgfsdk_new_delete_t@@@Z", 0, nv_stub_14 };
static const void_shim nv_stub_15_shim VOID_SHIM_SECTION = { "GFSDK_ShadowLib.win32.dll", "?NV_ShadowLib_CloseDX@@YA?AW4NV_ShadowLib_Status@@QIAUNV_ShadowLib_Ctx@@@Z", 0, nv_stub_15 };
static const void_shim nv_stub_16_shim VOID_SHIM_SECTION = { "GFSDK_ShadowLib.win32.dll", "?NV_ShadowLib_DevModeDisplayExternalMapFrustum@@YA?AW4NV_ShadowLib_Status@@QIAUNV_ShadowLib_Ctx@@PAIPAUID3D11RenderTargetView@@PAUNV_ShadowLib_ExternalMapDesc@@I@Z", 0, nv_stub_16 };
static const void_shim nv_stub_17_shim VOID_SHIM_SECTION = { "GFSDK_ShadowLib.win32.dll", "?NV_ShadowLib_DevModeDisplayExternalMap@@YA?AW4NV_ShadowLib_Status@@QIAUNV_ShadowLib_Ctx@@PAIPAUID3D11RenderTargetView@@PAUNV_ShadowLib_ExternalMapDesc@@PAUID3D11ShaderResourceView@@IIIM@Z", 0, nv_stub_17 };
static const void_shim nv_stub_18_shim VOID_SHIM_SECTION = { "GFSDK_ShadowLib.win32.dll", "?NV_ShadowLib_DevModeDisplayBuffer@@YA?AW4NV_ShadowLib_Status@@QIAUNV_ShadowLib_Ctx@@PAIPAUID3D11RenderTargetView@@Ugfsdk_float2@@@Z", 0, nv_stub_18 };
static const void_shim nv_stub_19_shim VOID_SHIM_SECTION = { "GFSDK_ShadowLib.win32.dll", "?NV_ShadowLib_ModulateBuffer@@YA?AW4NV_ShadowLib_Status@@QIAUNV_ShadowLib_Ctx@@PAIPAUID3D11RenderTargetView@@Ugfsdk_float3@@@Z", 0, nv_stub_19 };
static const void_shim nv_stub_20_shim VOID_SHIM_SECTION = { "GFSDK_PSM.win32.dll", "NV_PSM_CreateVertexShader", 0, nv_stub_20 };
static const void_shim nv_stub_21_shim VOID_SHIM_SECTION = { "GFSDK_PSM.win32.dll", "NV_PSM_Init", 0, nv_stub_21 };
static const void_shim nv_stub_22_shim VOID_SHIM_SECTION = { "GFSDK_PSM.win32.dll", "NV_PSM_Uninit", 0, nv_stub_22 };
static const void_shim nv_stub_23_shim VOID_SHIM_SECTION = { "GFSDK_PSM.win32.dll", "NV_PSM_GetParticleShadowMapDesc", 0, nv_stub_23 };
static const void_shim nv_stub_24_shim VOID_SHIM_SECTION = { "GFSDK_PSM.win32.dll", "NV_PSM_ReleaseParticleShadowMap", 0, nv_stub_24 };
static const void_shim nv_stub_25_shim VOID_SHIM_SECTION = { "GFSDK_PSM.win32.dll", "NV_PSM_CreateParticleShadowMap", 0, nv_stub_25 };
static const void_shim nv_stub_26_shim VOID_SHIM_SECTION = { "GFSDK_PSM.win32.dll", "NV_PSM_PSSetPSMShaderResource", 0, nv_stub_26 };
static const void_shim nv_stub_27_shim VOID_SHIM_SECTION = { "GFSDK_PSM.win32.dll", "NV_PSM_OMSetPSMRenderTarget", 0, nv_stub_27 };
static const void_shim nv_stub_28_shim VOID_SHIM_SECTION = { "GFSDK_PSM.win32.dll", "NV_PSM_DrawIndexed", 0, nv_stub_28 };
static const void_shim nv_stub_29_shim VOID_SHIM_SECTION = { "GFSDK_PSM.win32.dll", "NV_PSM_ClearParticleShadowMap", 0, nv_stub_29 };
static const void_shim nv_stub_30_shim VOID_SHIM_SECTION = { "GFSDK_GSA.win32.dll", "GFSDK_GSA_GetOptionValue", 0, nv_stub_30 };
static const void_shim nv_stub_31_shim VOID_SHIM_SECTION = { "GFSDK_GSA.win32.dll", "GFSDK_GSA_SaveConfigFile", 0, nv_stub_31 };
static const void_shim nv_stub_32_shim VOID_SHIM_SECTION = { "GFSDK_GSA.win32.dll", "GFSDK_GSA_LoadConfigFile", 0, nv_stub_32 };
static const void_shim nv_stub_33_shim VOID_SHIM_SECTION = { "GFSDK_GSA.win32.dll", "GFSDK_GSA_RegisterOption", 0, nv_stub_33 };
static const void_shim nv_stub_34_shim VOID_SHIM_SECTION = { "GFSDK_GSA.win32.dll", "GFSDK_GSA_InitializeSDK", 0, nv_stub_34 };
static const void_shim nv_stub_35_shim VOID_SHIM_SECTION = { "GFSDK_GSA.win32.dll", "GFSDK_GSA_SetOptionValue", 0, nv_stub_35 };
static const void_shim nv_stub_36_shim VOID_SHIM_SECTION = { "GFSDK_GSA.win32.dll", "GFSDK_GSA_CheckForDirtyOptions", 0, nv_stub_36 };
static const void_shim nv_stub_37_shim VOID_SHIM_SECTION = { "GFSDK_GSA.win32.dll", "GFSDK_GSA_ReleaseSDK", 0, nv_stub_37 };

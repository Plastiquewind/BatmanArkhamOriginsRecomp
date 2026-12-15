/* NVIDIA texture compression library (nvtt) that the game imports. Member functions are __thiscall: `this` is in
 * ecx and the callee pops its pushed arguments, so each stub pops the dwords its signature takes. Every call
 * reports "not available": process and estimateSize return false/0, setters do nothing, constructors and
 * destructors return. No texture is compressed by this path. */
#include "host.h"

#define NVTT_RET(eax_value, argc) do { g_eax = (uint32_t)(eax_value); g_esp += 4u + 4u * (uint32_t)(argc); return; } while (0)
#define NVTT_THIS_EAX() (g_ecx)

static void nvtt_stub_0(void) { NVTT_RET(0, 1); }   /* setFormat */
static void nvtt_stub_1(void) { NVTT_RET(0, 1); }   /* setWrapMode */
static void nvtt_stub_2(void) { NVTT_RET(0, 2); }   /* setGamma */
static void nvtt_stub_3(void) { NVTT_RET(0, 2); }   /* setMipmapGeneration */
static void nvtt_stub_4(void) { NVTT_RET(0, 4); }   /* setTextureLayout */
static void nvtt_stub_5(void) { NVTT_RET(0, 0); }   /* 1InputOptions */
static void nvtt_stub_6(void) { NVTT_RET(0, 3); }   /* process: three references */
static void nvtt_stub_7(void) { NVTT_RET(0, 0); }   /* 1OutputOptions */
static void nvtt_stub_8(void) { NVTT_RET(0, 0); }   /* 1Compressor */
static void nvtt_stub_9(void) { NVTT_RET(0, 0); }   /* 0Compressor */
static void nvtt_stub_10(void) { NVTT_RET(0, 0); }   /* 0OutputOptions */
static void nvtt_stub_11(void) { NVTT_RET(0, 0); }   /* 0CompressionOptions */
static void nvtt_stub_12(void) { NVTT_RET(0, 0); }   /* 0InputOptions */
static void nvtt_stub_13(void) { NVTT_RET(0, 1); }   /* setErrorHandler */
static void nvtt_stub_14(void) { NVTT_RET(0, 1); }   /* setOutputHandler */
static void nvtt_stub_15(void) { NVTT_RET(0, 1); }   /* setOutputHeader */
static void nvtt_stub_16(void) { NVTT_RET(0, 2); }   /* estimateSize: two references */
static void nvtt_stub_17(void) { NVTT_RET(0, 1); }   /* enableCudaAcceleration */
static void nvtt_stub_18(void) { NVTT_RET(0, 4); }   /* setColorWeights */
static void nvtt_stub_19(void) { NVTT_RET(0, 1); }   /* setNormalMap */
static void nvtt_stub_20(void) { NVTT_RET(0, 1); }   /* setQuality */
static void nvtt_stub_21(void) { NVTT_RET(0, 0); }   /* 1CompressionOptions */
static void nvtt_stub_22(void) { NVTT_RET(0, 1); }   /* setFormat */
static void nvtt_stub_23(void) { NVTT_RET(0, 6); }   /* setMipmapData */

static const void_shim nvtt_stub_0_shim VOID_SHIM_SECTION = { "nvtt.dll", "?setFormat@InputOptions@nvtt@@QAEXW4InputFormat@2@@Z", 0, nvtt_stub_0 };
static const void_shim nvtt_stub_1_shim VOID_SHIM_SECTION = { "nvtt.dll", "?setWrapMode@InputOptions@nvtt@@QAEXW4WrapMode@2@@Z", 0, nvtt_stub_1 };
static const void_shim nvtt_stub_2_shim VOID_SHIM_SECTION = { "nvtt.dll", "?setGamma@InputOptions@nvtt@@QAEXMM@Z", 0, nvtt_stub_2 };
static const void_shim nvtt_stub_3_shim VOID_SHIM_SECTION = { "nvtt.dll", "?setMipmapGeneration@InputOptions@nvtt@@QAEX_NH@Z", 0, nvtt_stub_3 };
static const void_shim nvtt_stub_4_shim VOID_SHIM_SECTION = { "nvtt.dll", "?setTextureLayout@InputOptions@nvtt@@QAEXW4TextureType@2@HHH@Z", 0, nvtt_stub_4 };
static const void_shim nvtt_stub_5_shim VOID_SHIM_SECTION = { "nvtt.dll", "??1InputOptions@nvtt@@QAE@XZ", 0, nvtt_stub_5 };
static const void_shim nvtt_stub_6_shim VOID_SHIM_SECTION = { "nvtt.dll", "?process@Compressor@nvtt@@QBE_NABUInputOptions@2@ABUCompressionOptions@2@ABUOutputOptions@2@@Z", 0, nvtt_stub_6 };
static const void_shim nvtt_stub_7_shim VOID_SHIM_SECTION = { "nvtt.dll", "??1OutputOptions@nvtt@@QAE@XZ", 0, nvtt_stub_7 };
static const void_shim nvtt_stub_8_shim VOID_SHIM_SECTION = { "nvtt.dll", "??1Compressor@nvtt@@QAE@XZ", 0, nvtt_stub_8 };
static const void_shim nvtt_stub_9_shim VOID_SHIM_SECTION = { "nvtt.dll", "??0Compressor@nvtt@@QAE@XZ", 0, nvtt_stub_9 };
static const void_shim nvtt_stub_10_shim VOID_SHIM_SECTION = { "nvtt.dll", "??0OutputOptions@nvtt@@QAE@XZ", 0, nvtt_stub_10 };
static const void_shim nvtt_stub_11_shim VOID_SHIM_SECTION = { "nvtt.dll", "??0CompressionOptions@nvtt@@QAE@XZ", 0, nvtt_stub_11 };
static const void_shim nvtt_stub_12_shim VOID_SHIM_SECTION = { "nvtt.dll", "??0InputOptions@nvtt@@QAE@XZ", 0, nvtt_stub_12 };
static const void_shim nvtt_stub_13_shim VOID_SHIM_SECTION = { "nvtt.dll", "?setErrorHandler@OutputOptions@nvtt@@QAEXPAUErrorHandler@2@@Z", 0, nvtt_stub_13 };
static const void_shim nvtt_stub_14_shim VOID_SHIM_SECTION = { "nvtt.dll", "?setOutputHandler@OutputOptions@nvtt@@QAEXPAUOutputHandler@2@@Z", 0, nvtt_stub_14 };
static const void_shim nvtt_stub_15_shim VOID_SHIM_SECTION = { "nvtt.dll", "?setOutputHeader@OutputOptions@nvtt@@QAEX_N@Z", 0, nvtt_stub_15 };
static const void_shim nvtt_stub_16_shim VOID_SHIM_SECTION = { "nvtt.dll", "?estimateSize@Compressor@nvtt@@QBEHABUInputOptions@2@ABUCompressionOptions@2@@Z", 0, nvtt_stub_16 };
static const void_shim nvtt_stub_17_shim VOID_SHIM_SECTION = { "nvtt.dll", "?enableCudaAcceleration@Compressor@nvtt@@QAEX_N@Z", 0, nvtt_stub_17 };
static const void_shim nvtt_stub_18_shim VOID_SHIM_SECTION = { "nvtt.dll", "?setColorWeights@CompressionOptions@nvtt@@QAEXMMMM@Z", 0, nvtt_stub_18 };
static const void_shim nvtt_stub_19_shim VOID_SHIM_SECTION = { "nvtt.dll", "?setNormalMap@InputOptions@nvtt@@QAEX_N@Z", 0, nvtt_stub_19 };
static const void_shim nvtt_stub_20_shim VOID_SHIM_SECTION = { "nvtt.dll", "?setQuality@CompressionOptions@nvtt@@QAEXW4Quality@2@@Z", 0, nvtt_stub_20 };
static const void_shim nvtt_stub_21_shim VOID_SHIM_SECTION = { "nvtt.dll", "??1CompressionOptions@nvtt@@QAE@XZ", 0, nvtt_stub_21 };
static const void_shim nvtt_stub_22_shim VOID_SHIM_SECTION = { "nvtt.dll", "?setFormat@CompressionOptions@nvtt@@QAEXW4Format@2@@Z", 0, nvtt_stub_22 };
static const void_shim nvtt_stub_23_shim VOID_SHIM_SECTION = { "nvtt.dll", "?setMipmapData@InputOptions@nvtt@@QAE_NPBXHHHHH@Z", 0, nvtt_stub_23 };

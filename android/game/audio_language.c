/* The language of the game's sound. sub_00C57640 (thiscall, one argument FString *out, ret 4) gives the audio
 * system its language code: the game's language when the audio device lists it as supported, else "INT". The code
 * then names both the Wwise folder below CookedPCConsole (sub_00C53090: FRA French(France), ITA Italian, DEU
 * German, ESN Spanish(Spain), ESM Spanish(Mexico), POR Portuguese(Brazil), any other English(US)) and the localized
 * sound banks and stream file in it (<id>_LOC_<code>.bnk, .wad). Steam installs those only for the languages it
 * downloaded, and a player who copies an English installation has English(US) with *_LOC_INT files alone. With
 * another language chosen in the launcher, Wwise then asks for banks that are not there, and the music and the
 * cutscenes' sound are silent while the effects play (GitHub issue 5).
 *
 * The wrap keeps the text in the chosen language and gives the sound "INT" when the installation has no localized
 * bank for the chosen code: it rewrites the returned string in place (every code is three letters, so "INT" fits
 * the buffer the game allocated). Two of its four callers share the body's translation unit, so it is listed in
 * build.json's same_unit_wraps as well. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "host.h"

extern void __real_sub_00C57640(void);
void __wrap_sub_00C57640(void);
static void ak_rewrite(uint32_t data);

static const char *ak_folder(const char *code)
{
    static const char *const folders[][2] = {
        {"FRA", "French(France)"}, {"ITA", "Italian"},         {"DEU", "German"},
        {"ESN", "Spanish(Spain)"}, {"ESM", "Spanish(Mexico)"}, {"POR", "Portuguese(Brazil)"},
    };
    for (size_t i = 0; i < sizeof folders / sizeof folders[0]; i++)
        if (!strcasecmp(code, folders[i][0])) return folders[i][1];
    return "English(US)";
}

static uint32_t ak_call(const char *name, int count, const uint32_t *args)
{
    const void_shim *shim = void_shim_find("kernel32.dll", name, 0);
    return shim ? void_call_guest(void_thunk(shim->fn, name), count, args, 1) : 0xFFFFFFFFu;
}

/* 1 when the installation has a localized bank for the code, asked through FindFirstFileW so a ZIP installation
 * answers too; 1 as well when the question cannot be asked, so the game's own choice stands. */
static int ak_banks_present(const char *code)
{
    char pattern[256];
    snprintf(pattern, sizeof pattern, "%s\\SinglePlayer\\BMGame\\CookedPCConsole\\%s\\*_LOC_%s.bnk", PORT_GAME_ROOT,
             ak_folder(code), code);
    uint32_t cap = (uint32_t)strlen(pattern) + 1, path = void_galloc(cap * 2u), data = void_galloc(592u);
    if (!path || !data) {
        if (path) void_gfree(path);
        if (data) void_gfree(data);
        return 1;
    }
    void_utf8_to_gw(pattern, path, cap);
    uint32_t args[2] = {path, data};
    uint32_t find = ak_call("FindFirstFileW", 2, args);
    if (find != 0xFFFFFFFFu) ak_call("FindClose", 1, &find);
    void_gfree(data);
    void_gfree(path);
    return find != 0xFFFFFFFFu;
}

void __wrap_sub_00C57640(void)
{
    uint32_t out = MEM32(g_esp + 4u);
    __real_sub_00C57640();
    /* The callers use eax (the returned FString *); the shim calls below run guest calls that change it. */
    const uint32_t eax = g_eax, ecx = g_ecx, edx = g_edx;
    uint32_t data = MEM32(out), length = MEM32(out + 4u);   /* TCHAR *, characters with the terminator */
    if (data && length == 4u) ak_rewrite(data);
    g_eax = eax;
    g_ecx = ecx;
    g_edx = edx;
}

static void ak_rewrite(uint32_t data)
{
    char *code = void_wstr_utf8(data);
    if (code && strcasecmp(code, "INT")) {
        static char checked[4];
        static int present = 1;
        if (strcasecmp(code, checked)) {
            snprintf(checked, sizeof checked, "%s", code);
            present = ak_banks_present(code);
            if (!present)
                void_log("[audio] no %s\\*_LOC_%s.bnk in CookedPCConsole: sound in INT", ak_folder(code), code);
        }
        if (!present) {
            MEM16(data) = 'I';
            MEM16(data + 2u) = 'N';
            MEM16(data + 4u) = 'T';
            MEM16(data + 6u) = 0;
        }
    }
    free(code);
}

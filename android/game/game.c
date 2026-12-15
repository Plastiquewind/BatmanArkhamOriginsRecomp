/* game.c of this port: the definitions port_game.h declares. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "port_game.h"
#include "origins_objects.h"

_Static_assert(OB_STATE_GAMEPLAY == PORT_STATE_GAMEPLAY && OB_STATE_MENU == PORT_STATE_MENU &&
               OB_STATE_PAUSED == PORT_STATE_PAUSED && OB_STATE_MINIGAME == PORT_STATE_MINIGAME &&
               OB_STATE_UNKNOWN == PORT_STATE_UNKNOWN,
               "ob_gameplay_state reports PORT_STATE_* bits");

/* System DLLs the game imports that the host answers without a file (besides the host's own list in pe.c). */
const char *const port_game_pseudo_dlls[] = { "" };
const size_t port_game_pseudo_dll_count = 0;

/* Imports of one DLL answered by another, e.g. {"msvcr80.dll", "msvcr90.dll"}. */
const port_dll_alias port_game_dll_aliases[] = { {"", ""} };
const size_t port_game_dll_alias_count = 0;

/* Registry values the game reads, e.g. its installation directory: {"HKLM\\Software\\Vendor\\Game",
 * "InstallDir", 1 (REG_SZ), 0, PORT_GAME_ROOT}; and every key that exists, parents included. */
const port_reg_value port_game_registry[] = { {"", "", 0, 0, ""} };
const size_t port_game_registry_count = 0;
const char *const port_game_registry_keys[] = { "" };
const size_t port_game_registry_key_count = 0;

/* "key=" lines of the installation's UTF-16 text files to serve changed, e.g. PC-only prompts. */
const port_text port_game_texts[] = {
#include "texts.inc"
};
const size_t port_game_text_count = sizeof port_game_texts / sizeof port_game_texts[0];

/* The game thread, once a frame: the player's situation from the game's objects (origins_objects.c), for the
 * touch pad, and the diagnosis probe (userdata/objprobe.txt). */
void port_game_frame(void)
{
    ob_probe_tick();
    ob_gameplay_tick();
}

/* PORT_STATE_* bits from the game's objects; the touch pad hides in the front end and the pause menu. */
int port_game_state(void) { return ob_gameplay_state(); }

/* 1 to make CreateFile of an existing file report it missing (leaf name). The startup movies (Startup.swf, which
 * plays the logo movies bac_logo*.usm) are skipped with the launcher's "skip intro"
 * (PORT_SKIP_INTRO, skipping when absent); a missing movie is one the game passes over. */
int port_game_hidden_file(const char *leaf)
{
    if (strcasecmp(leaf, "Startup.swf")) return 0;
    const char *value = getenv("PORT_SKIP_INTRO");
    return !value || !*value || (strcmp(value, "0") && strcmp(value, "false"));
}

/* The GLES renderer's shader pairs to prelink while a map loads (FNV-1a 64 of the vertex and pixel bytecode,
 * (D3DCOLOR input mask << 8) | alpha-test variant); none until collected from devices (shader_pairs.py). */
const uint64_t d3d_shipped_pairs[][3] = { {0, 0, 0} };
const uint32_t d3d_shipped_pair_count = 0;

/* Button prompts. Scaleform's input entry (00BC49B0) stores each key's "from a gamepad" flag in a global
 * (0x197DB24) that the movies' tick turns into their glyphs ("_root.bUsingDPad", 00BC590A), so a mouse or key
 * event switches every prompt to the keyboard's. Touch in menus is mouse input (TouchPad), so the flag is set
 * again after each event: the event is still handled as a mouse's, but the prompts always stay the pad's.
 * Linked with --wrap=sub_00BC49B0 (android/game/build.json). */
#include "host.h"

#define GFX_USING_GAMEPAD 0x0197DB24u
extern void __real_sub_00BC49B0(void);

void __wrap_sub_00BC49B0(void)
{
    __real_sub_00BC49B0();
    MEM32(GFX_USING_GAMEPAD) = 1;
}

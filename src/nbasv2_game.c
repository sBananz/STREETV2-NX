/**
 * NBA Street Vol. 2 (NBASV2NX) - game hooks the shared host code asks for.
 *
 * The Vulkan backend (src/vk/vkr_backend.c) and the dispatcher
 * (src/recomp_manual.c) came from SSX3NX, where they read the game's state:
 * whether a race is running, the riders' positions for the shadow pass, the
 * widened camera's aspect, the 16:9 menu mode. NBA Street Vol. 2's game state
 * is not found yet, so those answers are the neutral ones (not in game, no
 * players to shadow); the widescreen ones are real since the twenty-first
 * boot (the camera wrapper in nbasv2_overrides.c, sub_0019FB90).
 */
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* No per-frame performance journal yet (SSX3NX: src/perf.c). */
void nbasv2_PerfFlip(void) {}

/* Shape of the output (width / height): RECOMP_ASPECT, which main.c sets
 * from RECOMP_WIDESCREEN (16:9 by default); 4:3 when it is empty. The camera
 * wrapper widens the game's projection by aspect / (4:3), the renderer's
 * target is that much wider (vkr.c vkr_set_aspect). */
static volatile float s_aspect = -1.0f;

float nbasv2_Aspect(void)
{
    if (s_aspect < 0.0f) {
        const char *e = getenv("RECOMP_ASPECT");
        double a = e ? atof(e) : 0;
        s_aspect = a > 4.0 / 3.0 + 0.01 ? (float)a : 4.0f / 3.0f;
    }
    return s_aspect;
}

void nbasv2_SetAspect(float a)
{
    s_aspect = a > 4.0f / 3.0f + 0.01f ? a : 4.0f / 3.0f;
}

/* Widescreen everywhere -- menus, the match, replays: the widened camera
 * applies to every 3D view, so nothing switches between 4:3 and 16:9. */
int nbasv2_WidescreenNow(void)
{
    return nbasv2_Aspect() > 4.0f / 3.0f + 0.01f;
}

/* 2D in widescreen (RECOMP_WIDESCREEN_2D; main.c defaults it to stretch):
 *   center -- HUD, menus and text keep their 4:3 shape in the
 *     middle of the frame, lined up with the 3D (the camera wrapper keeps the
 *     game's own screen projection 4:3); passes across the whole screen
 *     (backgrounds, fades, the composite of the 640x576 surfaces) still reach
 *     the edges.
 *   stretch (default) -- every 2D pass drawn across the full 16:9 width (one uniform
 *     horizontal scale: nothing pillarboxed, but 2D a third wider). */
int nbasv2_StretchMenus(void)
{
    static int mode = -1;
    if (mode < 0) {
        const char *e = getenv("RECOMP_WIDESCREEN_2D");
        mode = e && (e[0] == 's' || e[0] == 'S' || e[0] == '1');
    }
    return mode && nbasv2_WidescreenNow();
}

/* Game state (SSX3NX: the app-state vtable). Unknown: "not in game". */
int nbasv2_InGame(void) { return 0; }
int nbasv2_InGameMenuUp(void) { return 0; }
volatile int g_nbasv2_at_briefing;

/* Player positions for the renderer's shadow-map focus. None known. */
int nbasv2_RiderPos(int i, float out[3])
{
    (void)i;
    (void)out;
    return 0;
}

/* Bring-up hook in the indirect-call lookup: a host function to answer a
 * guest address no generated function covers. None. */
void *nbasv2_lookup_trace(uint32_t va)
{
    (void)va;
    return NULL;
}

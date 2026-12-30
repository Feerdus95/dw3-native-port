/* Digital Card Battle's rows (platform/dcb_attacks.c): one that nothing asked about before a fight is on in it all the same, and the
   menu changes none until it ends. Run by tools/run_tests.py. */
#include <assert.h>
#include <stdio.h>
#include <SDL3/SDL.h>
static bool there(const char *path, SDL_PathInfo *info) { /* the players' files, and no mod of a model */
    int fid;

    if (info != NULL) SDL_zerop(info);
    return SDL_strstr(path, "custom") != NULL || (SDL_sscanf(SDL_strrchr(path, '/') + 1, "%d", &fid) == 1 && fid >= 7130);
}
#define SDL_GetPathInfo there
#include "../platform/dcb_attacks.c"

static int s_fight;
int gte_in_battle(void) { return s_fight; }
const char *data_dir(void) { return "data"; }
void native_files_changed(void) {}
long native_read_raw(int fid, unsigned char **out) { return 0; }
void native_vram_roll(int x, int y, int w, int h, int dx, int dy) {}

int main(void) {
    int k;

    native_dcb_refresh(); /* a frame outside, and the fight starts */
    s_fight = 1;
    for (k = 0; k < NATIVE_DCB_COUNT; k++) {
        assert(native_dcb_form(NATIVE_DCB[k].id) == k && native_dcb_model(NATIVE_DCB[k].model));
    }
    g_seraphimon_attacks = 0;
    native_dcb_refresh();
    assert(native_dcb_on(NATIVE_DCB_SERAPHIMON));
    s_fight = 0;
    assert(!native_dcb_on(NATIVE_DCB_SERAPHIMON) && native_dcb_on(NATIVE_DCB_ROSEMON));
    native_dcb_refresh();
    s_fight = 1;
    assert(!native_dcb_on(NATIVE_DCB_SERAPHIMON) && native_dcb_form(NATIVE_SERAPHIMON) == -1 && native_dcb_on(NATIVE_DCB_ROSEMON));
    puts("dcb_attacks OK");
    return 0;
}

/* data/mods/battles.bin (platform/battles.c): a file as the battle builder's page writes it, its pointers of another exe, lands in this one's
   tables; a wrong one changes nothing. Run by tools/run_tests.py */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include "../platform/battles.c"

Enemy FIELDSTG_enemies[ENEMIES];
Encounter FIELDSTG_encounters[ENCOUNTERS];
static char s_root[512];
const char *data_dir(void) { return s_root; }
int g_log;
void native_log(const char *fmt, ...) { (void)fmt; }
static int s_said;
void mod_say(const char *fmt, ...) { (void)fmt, s_said++; }
int mod_verdict(int ok, const char *fmt, ...) { (void)fmt; return ok == 0; }

static int load(const File *f, size_t size, int tell) {
    char p[800];

    SDL_snprintf(p, sizeof p, "%s/mods/battles.bin", s_root);
    assert(SDL_SaveFile(p, f, size));
    return native_battles_load(tell);
}

int main(void) {
    static File f, g;
    char p[800];
    int i, k;

    SDL_snprintf(s_root, sizeof s_root, "%sbattles_data", SDL_GetBasePath()), SDL_snprintf(p, sizeof p, "%s/mods", s_root);
    assert(SDL_CreateDirectory(p));
    SDL_strlcat(p, "/battles.bin", sizeof p), SDL_RemovePath(p);
    assert(native_battles_load(0) == 0 && s_said == 0 && FIELDSTG_encounters[3].enemies[0] == NULL); /* none: the game's own */
    for (i = 1; i < ENEMIES; i++) {
        f.rows[i] = (Enemy){i % 400 + 1, 10, (int16_t)(100 + i), 50, 16};
    }
    for (i = 0; i < ENCOUNTERS; i++) {
        for (k = 0; k < 3; k++) {
            f.at[i][k] = 0x7CBB98 + 12 * (uint32_t)(i == 0 ? 0 : i + k);
        }
    }
    assert(load(&f, sizeof f, 1) == 0 && FIELDSTG_enemies[5].hp == 0); /* only told */
    assert(load(&f, sizeof f, 0) == 0);
    assert(FIELDSTG_enemies[522].hp == 622 && FIELDSTG_encounters[0].enemies[2] == FIELDSTG_enemies && FIELDSTG_encounters[334].enemies[2] == &FIELDSTG_enemies[336]);
    g = f, g.rows[7].hp = 9;
    assert(s_said == 0 && load(&g, sizeof g - 1, 1) == 1 && s_said == 1); /* cut short */
    g.at[9][1] += 4, load(&g, sizeof g, 0);
    g.at[9][1] = 0x7CBB98 + 12 * ENEMIES, load(&g, sizeof g, 0);
    g.at[9][1] = 0x7CBB98 - 12, load(&g, sizeof g, 0);
    g.at[9][1] = f.at[9][1], g.rows[7].fighter = SPECIES, load(&g, sizeof g, 0);
    g.rows[7].fighter = 7, g.rows[7].hp = 0, load(&g, sizeof g, 0);
    assert(s_said == 6 && FIELDSTG_enemies[7].hp == 107);
    SDL_RemovePath(p);
    puts("ok");
    return 0;
}

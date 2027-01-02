/* data/mods/battles.bin: every battle's enemies (who, level, HP, MP, strength), from the battle builder's page, over the game's own tables.
   The file: the enemies' rows; each encounter's three pointers to them as v3.0.1's 32-bit exe had them; the same as its 64-bit one had them;
   and 8 bytes that only its .fill used. Encounter 0 is of nobody, three times the first row: its pointer says where the rows began, so the
   others are read as which row, in any exe. Read before the randomizer, which then draws over it */
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "mod_say.h"

enum { ENEMIES = 523, ENCOUNTERS = 335, SPECIES = 512 }; /* the European tables' lengths; the ids stay under SPECIES */
/* game_state.h's BattleEnemy and field_mode.h's Encounter */
typedef struct {
    int32_t fighter;
    int16_t level, hp, mp, strength;
} Enemy;
typedef struct {
    Enemy *enemies[3];
    uint8_t rest[14];
} Encounter;
typedef struct {
    Enemy rows[ENEMIES];
    uint32_t at[ENCOUNTERS][3];
    uint8_t rest[ENCOUNTERS * 24 + 8];
} File;
_Static_assert(sizeof(Enemy) == 12 && sizeof(File) == 18344, "the file's layout");

extern Enemy FIELDSTG_enemies[];
extern Encounter FIELDSTG_encounters[];

/* ponytail: that a fighter has a row in the battle table isn't checked; the page only offers those that do */
static const char *wrong(const File *f, size_t size) {
    int i, k;

    if (size != sizeof *f) {
        return "it isn't a battles.bin of the battle builder";
    }
    for (i = 0; i < ENEMIES; i++) {
        const Enemy *e = &f->rows[i];

        if (e->fighter < 0 || e->fighter >= SPECIES || (i == 0 && e->fighter != 0) || (e->fighter != 0 && (e->level < 1 || e->hp < 1 || e->mp < 0 || e->strength < 0))) {
            return "an enemy of it can't be";
        }
    }
    for (i = 0; i < ENCOUNTERS; i++) {
        for (k = 0; k < 3; k++) {
            uint32_t d = f->at[i][k] - f->at[0][0];

            if (d % sizeof(Enemy) != 0 || d / sizeof(Enemy) >= ENEMIES || (i == 0 && d != 0)) {
                return "a battle of it names an enemy that isn't there";
            }
        }
    }
    return NULL;
}

/* TELL: only say what it makes of it (--check-mods). 1 when it is rejected: it is left out whole */
int native_battles_load(int tell) {
    char path[1100];
    const char *why;
    size_t size;
    File *f;
    int i, k, bad = 0;

    SDL_snprintf(path, sizeof path, "%s/mods/battles.bin", data_dir());
    f = SDL_GetPathInfo(path, NULL) ? SDL_LoadFile(path, &size) : NULL;
    if (f == NULL) {
        return 0;
    }
    why = wrong(f, size);
    if (why != NULL) {
        mod_say("%s", why);
    } else if (!tell) {
        memcpy(FIELDSTG_enemies, f->rows, sizeof f->rows);
        for (i = 0; i < ENCOUNTERS; i++) {
            for (k = 0; k < 3; k++) {
                FIELDSTG_encounters[i].enemies[k] = &FIELDSTG_enemies[(f->at[i][k] - f->at[0][0]) / sizeof(Enemy)];
            }
        }
        native_log("battles: the enemies of data/mods/battles.bin\n");
    }
    if (tell) {
        bad = mod_verdict(why == NULL, "battles.bin");
    }
    SDL_free(f);
    return bad;
}

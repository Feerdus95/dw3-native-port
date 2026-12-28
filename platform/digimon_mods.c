/* Digimon mods (native.h): data/mods/digimon/<name>/digimon.json, one more Digimon a partner can digivolve into each, read once at start.
   The fields (JSON, json.h: numbers, strings, booleans and arrays; unlisted fields are ignored with a warning):
     schema_version  1 (and what a manifest without one is); a bigger one belongs to a newer port and is refused
     author, version texts for whoever shares it, not read
     uid          its identity, kept by the saves: 3 to 63 of A-Z a-z 0-9 . _ / - (lower case is the same); without it (and without a kept id)
                  it is made from author and name, with a warning, so renaming either makes it another Digimon in the saves
     id           472 to 475, only for the mods from before uid: their number in the saves, kept as their identity; any other is ignored
     fid          its model, the file data/mods/<fid>.bin (a mod without it is left out)
     name         its name, ASCII (the folder's name without it)
     like         a model whose partner record gives it cameras and a face (259, ExVeemon's)
     subs         [skeleton, motions, effects] in its file
     template     the DIGIMON_DATA entry it starts from (40, MetalGarurumon's): the growth tables of that Digimon
     hp_permille, mp_permille, stats [str, def, spirit, wisdom, speed], resists [fire, water, ice, wind, thunder, machine, dark],
     status [5], learn [6 levels], known [5 levels], needs [DIGIMON_DATA entry, level, entry, level] (1-based, as the growth lists)
     techs        six of {name, help {en, fr, it, de, es}, from, mp, power, element_power, element, script}
     signatures   how many of its last skills are signatures (1)
     tired, portrait_dz, face [part, frames, ...]   see NativeMod
     pair         {ids [a, b], element, element_power, shift, scripts [3], motions [3]}: the two partners (ids) that fuse into it, the fusion's finale
     effects      [[effect id, fid], ...]: models of its techniques
     enabled      false (or 0) leaves it out: it takes no slot and clashes with nobody (true, or 1, when it is missing)

   Three steps, none of them trusting the file. The JSON is read (json.c); each manifest is checked on its own (mod_check: a mistake that
   would make the game read what isn't there, or a number its field can't hold, rejects the mod and says why; what is only unusual is
   a warning and the mod loads); then the mods that clash with one another are all rejected (settle): one identity is one Digimon, one pair
   is one Tag menu fusion, one effect id is one model. Only then are the mods that are left made (native.h's NativeMod), up to
   NATIVE_MODS_MAX, each given its places in the game's tables in the order of their folders' names (the same folders give the same places
   on every machine; the saves go by identity, so other folders only move the places).

   The pieces: digimon_mods_fields.c (a field read), digimon_mods_check.c (a manifest checked), digimon_mods_lookup.c (what the game asks
   at run time), digimon_mods_fusion.c (the fusion). Here: the folders loaded and settled */
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "bytes.h"
#include "../include/native.h"
#include "digimon_mods_int.h"

NativeMod *g_mod_list; /* the loaded ones, in their folders' order: mod k is g_mod_list[k] */
int g_mod_n;
int g_mod_legacy[4];         /* the mod of id 472 + i, or -1 */
int *g_mod_dyn, g_mod_dyn_n;     /* the mod of id NATIVE_ID_DYN_FIRST + r */

/* memory the game can't do without: a failure ends it, logged */
static void *must(void *p, const char *what) {
    if (p == NULL) {
        LOG("out of memory for %s", what);
        exit(1);
    }
    return p;
}

/* --- the mods together --- */

static Entry *s_entries;
static int s_entry_n;
static NativeModReport *s_report; /* up to NATIVE_MOD_REPORTS rows */
static int s_report_n, s_dropped;

static int pair_of(const NativeMod *a, const NativeMod *b) {
    return a->pair[0] != 0 && b->pair[0] != 0 && ((a->pair[0] == b->pair[0] && a->pair[1] == b->pair[1]) || (a->pair[0] == b->pair[1] && a->pair[1] == b->pair[0]));
}

static int effect_of(const NativeMod *a, const NativeMod *b) {
    for (int i = 0; i < a->fx_n; i++) {
        for (int j = 0; j < b->fx_n; j++) {
            if (a->fx[i][0] == b->fx[j][0]) {
                return a->fx[i][0];
            }
        }
    }
    return 0;
}

/* Candidates that want what another wants are all rejected (no one gets it by the order of the folders), each told with whom it clashes */
static void settle(void) {
    for (int i = 0; i < s_entry_n; i++) {
        Entry *a = &s_entries[i];

        for (int kind = 0; a->mod != NULL && kind < 3; kind++) {
            const char *with[3];
            int n = 0, value = 0;
            char line[160];

            for (int j = 0; j < s_entry_n; j++) {
                const NativeMod *b = s_entries[j].mod;
                int hit = b == NULL || j == i ? 0 : kind == 0 ? a->mod->identity == b->identity : kind == 1 ? pair_of(a->mod, b) : effect_of(a->mod, b);

                if (hit) {
                    value = kind == 2 ? effect_of(a->mod, b) : value;
                    if (n < 3) {
                        with[n] = s_entries[j].folder;
                    }
                    n++;
                }
            }
            if (n == 0) {
                continue;
            }
            if (kind == 0 && a->mod->id == 0) { /* a new mod's: its uid, or another uid of the same hash */
                SDL_snprintf(line, sizeof line, "its identity (uid '%s', %08X) is also that of", a->mod->uid, a->mod->identity);
            } else {
                SDL_snprintf(line, sizeof line, kind == 0 ? "id %d is also asked for by" : kind == 1 ? "its fusion (%d and %d) is also made by" : "effect id %d is also used by",
                             kind == 1 ? a->mod->pair[0] : kind == 0 ? a->mod->id : value, a->mod->pair[1]);
            }
            for (int k = 0; k < n && k < 3; k++) {
                SDL_snprintf(line + SDL_strlen(line), sizeof line - SDL_strlen(line), "%s '%s'", k ? "," : "", with[k]);
            }
            if (n > 3) {
                SDL_snprintf(line + SDL_strlen(line), sizeof line - SDL_strlen(line), " and %d more", n - 3);
            }
            SDL_snprintf(a->reason + SDL_strlen(a->reason), sizeof a->reason - SDL_strlen(a->reason), "%s%s", a->reason[0] ? "; " : "", line);
        }
    }
    for (int i = 0; i < s_entry_n; i++) { /* all at once: whoever clashed lost, however the others did */
        Entry *a = &s_entries[i];

        if (a->mod != NULL && a->reason[0] != 0) {
            a->status = NATIVE_MOD_REJECTED;
        }
    }
    for (int i = 0; i < s_entry_n; i++) { /* the ones left that share what harms no one, only worth a word */
        for (int j = i + 1; j < s_entry_n; j++) {
            Entry *a = &s_entries[i], *b = &s_entries[j];

            if (a->status != NATIVE_MOD_LOADED || b->status != NATIVE_MOD_LOADED || a->reason[0] || b->reason[0]) {
                continue;
            }
            if (a->fid == b->fid || SDL_strcmp(a->name, b->name) == 0) {
                const char *same = a->fid == b->fid ? "model file" : "name";

                mod_warn(&(Check){a, NULL, 0, ""}, "the %s is also that of '%s'", same, b->folder);
                mod_warn(&(Check){b, NULL, 0, ""}, "the %s is also that of '%s'", same, a->folder);
            }
        }
    }
}

static int by_name(const void *a, const void *b) {
    return SDL_strcmp(*(char *const *)a, *(char *const *)b);
}

static void clear(void) {
    for (int i = 0; i < s_entry_n; i++) {
        SDL_free(s_entries[i].folder);
        SDL_free(s_entries[i].mod);
    }
    SDL_free(s_entries);
    s_entries = NULL, s_entry_n = 0, s_report_n = 0, s_dropped = 0;
    for (int k = 0; k < g_mod_n; k++) {
        free(g_mod_list[k].fin); /* native_read_raw's */
    }
    SDL_free(g_mod_list), SDL_free(g_mod_dyn), SDL_free(s_report);
    g_mod_list = NULL, g_mod_dyn = NULL, s_report = NULL, g_mod_n = 0, g_mod_dyn_n = 0;
    for (int i = 0; i < 4; i++) {
        g_mod_legacy[i] = -1;
    }
}

/* How many mods the fighters' file has room for: a key holds its partner record's index in a byte (model_file.c's model_insert_record), and
   BladeGarurumon's record (471) comes first, so 255 - the partner records it has (the game's 55: 200 mods). Without a file to read no
   bound but NATIVE_MODS_MAX (bladegaru.c can't make one either) */
#define FIGHTER_RECORD 196 /* a partner's record, as model_file.h's MODEL_RECORD */
static int fighter_room(void) {
    uint8_t *f = NULL;
    long n = native_read_raw(NATIVE_FIGHTERS_FILE, &f);
    int fit = NATIVE_MODS_MAX;

    if (n >= 16 && rd32(f + 8) <= rd32(f + 12)) {
        fit = (rd32(f + 12) - rd32(f + 8)) / FIGHTER_RECORD > 255 ? 0 : 255 - (int)((rd32(f + 12) - rd32(f + 8)) / FIGHTER_RECORD);
    }
    free(f); /* calloc'd by native_read_raw: not SDL's heap */
    return fit;
}

/* every folder of data/mods/digimon, once */
void native_mods_load(void) {
    char dir[1100], path[1200];
    char **names;
    int n = 0, room = 0, fit;

    clear();
    SDL_snprintf(dir, sizeof dir, "%s/mods/digimon", data_dir());
    names = SDL_GlobDirectory(dir, "*", 0, &n);
    if (names != NULL) {
        SDL_qsort(names, n, sizeof *names, by_name);
    }
    for (int i = 0; names != NULL && i < n; i++) {
        SDL_PathInfo info;
        Entry *e;
        Json *root;
        JsonInfo ji;

        SDL_snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        if (SDL_strlen(names[i]) > 200 || !SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_DIRECTORY) {
            continue;
        }
        if (s_entry_n == room) {
            Entry *more = SDL_realloc(s_entries, (room = room ? room * 2 : 16) * sizeof *s_entries);

            if (more == NULL) {
                LOG("digimon mods: out of memory, the folders from %s on are left out", names[i]);
                break;
            }
            s_entries = more;
        }
        e = &s_entries[s_entry_n];
        SDL_memset(e, 0, sizeof *e);
        e->folder = SDL_strdup(names[i]);
        e->mod = SDL_calloc(1, sizeof *e->mod);
        if (e->folder == NULL || e->mod == NULL) {
            SDL_free(e->folder), SDL_free(e->mod);
            LOG("digimon mods: out of memory, the folders from %s on are left out", names[i]);
            break;
        }
        s_entry_n++;
        SDL_snprintf(path, sizeof path, "%s/%s/digimon.json", dir, names[i]);
        if (!SDL_GetPathInfo(path, &info)) {
            e->status = NATIVE_MOD_SKIPPED;
            SDL_strlcpy(e->reason, "no digimon.json in it", sizeof e->reason);
        } else if ((root = json_load(path, JSON_LIMITS_MANIFEST, &ji)) == NULL) {
            e->status = NATIVE_MOD_REJECTED;
            SDL_snprintf(e->reason, sizeof e->reason, "digimon.json: %s", ji.msg);
            if (ji.line > 0) {
                SDL_snprintf(e->reason + SDL_strlen(e->reason), sizeof e->reason - SDL_strlen(e->reason), " (line %d, column %d)", ji.line, ji.col);
            }
        } else {
            mod_check(e, root, e->mod);
            if (ji.commas > 0 && e->status != NATIVE_MOD_REJECTED) {
                mod_warn(&(Check){e, e->mod, 0, ""}, "%d trailing comma%s", ji.commas, ji.commas > 1 ? "s" : "");
            }
            json_free(root);
        }
        if (e->status != NATIVE_MOD_LOADED) { /* only an enabled, valid manifest is a candidate */
            SDL_free(e->mod);
            e->mod = NULL;
        }
    }
    SDL_free(names);
    settle();
    fit = fighter_room();
    for (int i = 0, n = 0; i < s_entry_n; i++) { /* the ones left, up to the port's room and the fighters' file's */
        Entry *e = &s_entries[i];

        if (e->status == NATIVE_MOD_LOADED && e->reason[0] == 0 && n++ >= SDL_min(fit, NATIVE_MODS_MAX)) {
            e->status = NATIVE_MOD_REJECTED;
            if (fit < NATIVE_MODS_MAX) {
                SDL_snprintf(e->reason, sizeof e->reason, "no room in the fighters file: a partner record's index is a byte, so %d Digimon mods fit in it "
                             "(the ones past it, in the folders' order, are left out)", fit);
            } else {
                SDL_snprintf(e->reason, sizeof e->reason, "more than %d Digimon mods: the ones past it are left out", NATIVE_MODS_MAX);
            }
        }
        g_mod_n += e->status == NATIVE_MOD_LOADED && e->reason[0] == 0;
    }
    g_mod_list = must(SDL_calloc(g_mod_n + 1, sizeof *g_mod_list), "the Digimon mods");
    g_mod_dyn = must(SDL_calloc(g_mod_n + 1, sizeof *g_mod_dyn), "the Digimon mods");
    s_report = must(SDL_calloc(SDL_min(s_entry_n, NATIVE_MOD_REPORTS) + 1, sizeof *s_report), "the Digimon mods' report");
    for (int i = 0, k = 0; i < s_entry_n; i++) {
        Entry *e = &s_entries[i];

        if (e->status == NATIVE_MOD_LOADED && e->reason[0] == 0) { /* its places in the tables: mod k, in the folders' order */
            NativeMod *m = &g_mod_list[k];

            *m = *e->mod;
            m->slot = NATIVE_MOD_DATA + k, m->name_id = NATIVE_MOD_NAME + k, m->tech = NATIVE_MOD_TECH + 7 * k;
            if (m->id != 0) { /* a kept id is its game id too */
                g_mod_legacy[m->id - NATIVE_MOD_FIRST_ID] = k;
            } else {
                m->id = NATIVE_ID_DYN_FIRST + g_mod_dyn_n;
                g_mod_dyn[g_mod_dyn_n++] = k;
            }
            e->id = m->id;
            SDL_strlcpy(m->folder, e->folder, sizeof m->folder);
            SDL_free(e->mod), e->mod = NULL;
            k++;
            LOG("digimon mod %s: %s (id %d, model %d, identity %08X)", e->folder, e->name, e->id, e->fid, e->identity);
        } else if (e->status == NATIVE_MOD_DISABLED) {
            SDL_strlcpy(e->reason, "turned off (enabled is false)", sizeof e->reason);
            LOG("digimon mod %s: left out, %s", e->folder, e->reason);
        } else if (e->status != NATIVE_MOD_SKIPPED) {
            e->status = NATIVE_MOD_REJECTED;
            LOG("digimon mod %s: rejected, %s", e->folder, e->reason);
        }
        if (e->warn[0] && e->status != NATIVE_MOD_SKIPPED) {
            LOG("digimon mod %s: warning, %s", e->folder, e->warn);
        }
        if (i < NATIVE_MOD_REPORTS) {
            NativeModReport *r = &s_report[s_report_n++];

            SDL_strlcpy(r->folder, e->folder, sizeof r->folder), SDL_strlcpy(r->name, e->name, sizeof r->name);
            r->id = e->id, r->fid = e->fid, r->status = e->status, r->identity = e->identity;
            SDL_strlcpy(r->uid, e->uid, sizeof r->uid);
            SDL_strlcpy(r->reason, e->status == NATIVE_MOD_LOADED ? "" : e->reason, sizeof r->reason), SDL_strlcpy(r->warnings, e->warn, sizeof r->warnings);
        } else {
            s_dropped++;
        }
    }
}

/* the report of the last load: its rows in the folders' order, and how many more folders there were than rows */
const NativeModReport *native_mods_report(int *count, int *dropped) {
    *count = s_report_n, *dropped = s_dropped;
    return s_report;
}

/* A built-in mod (dnaforms.c) after the folders': its places, as theirs, and a game id. Returns its DIGIMON_DATA entry */
int native_mods_append(const NativeMod *m) {
    NativeMod *w;
    int k = g_mod_n;

    g_mod_list = must(SDL_realloc(g_mod_list, (k + 2) * sizeof *g_mod_list), "the Digimon mods");
    g_mod_dyn = must(SDL_realloc(g_mod_dyn, (g_mod_dyn_n + 2) * sizeof *g_mod_dyn), "the Digimon mods");
    w = &g_mod_list[k];
    *w = *m;
    w->slot = NATIVE_MOD_DATA + k, w->tech = NATIVE_MOD_TECH + 7 * k; /* its name is one of the game's: name_id is M's */
    w->id = NATIVE_ID_DYN_FIRST + g_mod_dyn_n;
    g_mod_dyn[g_mod_dyn_n++] = k;
    g_mod_n++;
    return w->slot;
}

/* Room the game's code keeps out of its overlays (whose variables go back to their start with each load): BYTES of it, zeroed */
void *native_room(int which, int bytes) {
    static void *buf[NATIVE_ROOMS];
    static int size[NATIVE_ROOMS];

    if (bytes > size[which]) {
        buf[which] = must(SDL_realloc(buf[which], bytes), "the game's lists");
        size[which] = bytes;
    }
    SDL_memset(buf[which], 0, size[which]);
    return buf[which];
}

void *native_zalloc(int count, int size) {
    return must(SDL_calloc(count > 0 ? count : 1, size), "the game's tables");
}

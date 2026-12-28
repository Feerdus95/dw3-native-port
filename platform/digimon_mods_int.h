/* What the pieces of the Digimon mods' loader share (digimon_mods*.c) */
#ifndef DIGIMON_MODS_INT_H
#define DIGIMON_MODS_INT_H
#include <SDL3/SDL.h>
#include <stdint.h>
#include "json.h"
#include "../include/native.h"

/* digimon_mods.c: the loaded mods */
extern NativeMod *g_mod_list;
extern int g_mod_n;
extern int g_mod_legacy[4];
extern int *g_mod_dyn, g_mod_dyn_n;

/* What is known of a folder while it goes through the steps (all of them, whatever the report has room for) */
typedef struct Entry {
    char *folder;
    char name[24];
    int status, id, fid;
    unsigned identity;
    char uid[64];
    char reason[192], warn[192];
    NativeMod *mod; /* the made mod, while it is a candidate */
} Entry;

typedef struct Check {
    Entry *e;
    NativeMod *m;
    int enabled;
    char ctx[24]; /* "techs[2]." in front of a key, for the messages */
} Check;

#define BAD(c) ((c)->e->reason[0] != 0)

/* digimon_mods_fields.c */
void mod_reject(Check *c, const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(2);
void mod_warn(Check *c, const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(2);
int mod_whole(Check *c, Json *o, const char *key, long lo, long hi, long def, int required, int *out);

enum { EXACT, ABOUT, UP_TO }; /* a list's length: this many; this many or the rest filled in (warned); this many at most */

int mod_list(Check *c, Json *o, const char *key, int *out, int n, long lo, long hi, int length);
void mod_text(Check *c, Json *o, const char *key, char *out, int size, int required);
int mod_flag(Check *c, Json *o, const char *key, int def);
void mod_unknown_keys(Check *c, Json *o, const char *const *known, int n);
/* digimon_mods_check.c */
void mod_check(Entry *e, Json *root, NativeMod *m);

/* digimon_mods_fusion.c */
enum { MOD_SCRIPT_OK, MOD_SCRIPT_NONE, MOD_SCRIPT_BAD };
int native_mod_script_at(const uint8_t *f, size_t size, int k, uint32_t *from, uint32_t *to, int *count, const char **why);

#endif

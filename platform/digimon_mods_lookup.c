/* What the game asks of the loaded Digimon mods at run time: by place, id, identity, technique and effect */
#include "platform.h"
#include "digimon_mods_int.h"

/* The technique of the game's a mod's ID was copied from (its 'from'), else ID: what a technique does besides hitting, the
   game picks by its id */
int native_wargreymon_tech(void) {
    return NATIVE_MOD_TECH + 7 * native_mods_count(); /* past the mods': never in a save, WarGreymon's level gives them */
}

int native_tech_base(int id) {
    if (id >= native_wargreymon_tech() && id < native_wargreymon_tech() + NATIVE_WARGREYMON_TECHS) {
        return 88; /* Terra Force */
    }
    for (int k = 0; id >= NATIVE_MOD_TECH && k < native_mods_count(); k++) {
        const NativeMod *m = native_mod_at(k);

        if (id >= m->tech && id < m->tech + 6) {
            return m->techs[id - m->tech].from;
        }
    }
    return id;
}

const NativeMod *native_mod_at(int k) {
    return k >= 0 && k < g_mod_n ? &g_mod_list[k] : NULL;
}

const NativeMod *native_mod_by_id(int id) {
    if (id >= NATIVE_MOD_FIRST_ID && id <= NATIVE_MOD_LEGACY_LAST) {
        return native_mod_at(g_mod_legacy[id - NATIVE_MOD_FIRST_ID]);
    }
    return id >= NATIVE_ID_DYN_FIRST && id - NATIVE_ID_DYN_FIRST < g_mod_dyn_n ? &g_mod_list[g_mod_dyn[id - NATIVE_ID_DYN_FIRST]] : NULL;
}

int native_mods_count(void) {
    return g_mod_n;
}

int native_extra_forms(void) {
    return 1 + g_mod_n;
}

int native_form_id(int i) {
    return i == 0 ? NATIVE_BLADEGARURUMON : i > 0 && i <= g_mod_n ? g_mod_list[i - 1].id : 0;
}

int native_form_index(int id) {
    const NativeMod *m = native_mod_by_id(id);

    return id == NATIVE_BLADEGARURUMON ? 0 : m != NULL ? 1 + (int)(m - g_mod_list) : -1;
}

int native_form_slot(int id) {
    const NativeMod *m = native_mod_by_id(id);

    return id == NATIVE_BLADEGARURUMON ? NATIVE_BLADEGARURUMON_DATA : m != NULL ? m->slot : -1;
}

unsigned native_form_identity(int id) {
    const NativeMod *m = native_mod_by_id(id);

    return id == NATIVE_BLADEGARURUMON ? NATIVE_BLADEGARURUMON : m != NULL ? m->identity : 0;
}

static const NativeMod *by_identity(unsigned identity) {
    for (int k = 0; identity != 0 && k < g_mod_n; k++) {
        if (g_mod_list[k].identity == identity) {
            return &g_mod_list[k];
        }
    }
    return NULL;
}

int native_form_game_id(unsigned identity) {
    const NativeMod *m = by_identity(identity);

    return identity == NATIVE_BLADEGARURUMON ? NATIVE_BLADEGARURUMON : m != NULL ? m->id : 0;
}

const char *native_form_name(unsigned identity) {
    const NativeMod *m = by_identity(identity);

    return identity == NATIVE_BLADEGARURUMON ? "BladeGarurumon" : m != NULL ? m->name : NULL;
}

const NativeMod *native_mod_for_effect(int id, int *fid) {
    for (int k = 0; k < g_mod_n; k++) {
        for (int i = 0; i < g_mod_list[k].fx_n; i++) {
            if (g_mod_list[k].fx[i][0] == id) {
                *fid = g_mod_list[k].fx[i][1];
                return &g_mod_list[k];
            }
        }
    }
    return NULL;
}

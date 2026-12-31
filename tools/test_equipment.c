/* The equipment mods' loader (platform/equipment.c): what an entry may say, the folders' order, and what is left out whole. The game's
   records are stand-ins here; the real ones and their effects: tools/test_limits.c. Run by tools/run_tests.py. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "../include/native.h"

static char s_root[512];
const char *data_dir(void) { return s_root; }
int g_log;
void native_log(const char *fmt, ...) {}
const char *rando_text(int file, int index) { return "x"; }

static NativeEquip s_items[4]; /* 1 a weapon, 2 armour, 3 an accessory */
static int s_started;
void native_equipment_start(void) { s_started++; }
int native_equip_get(int id, NativeEquip *e) {
    if (id < 1 || id > 3) return 0;
    *e = s_items[id];
    return 1;
}
void native_equip_set(int id, const NativeEquip *e) { s_items[id] = *e; }

static void put(const char *folder, const char *text) {
    char p[800];

    SDL_snprintf(p, sizeof p, "%s/mods/equipment/%s", s_root, folder);
    assert(SDL_CreateDirectory(p));
    SDL_strlcat(p, "/equipment.json", sizeof p);
    assert(SDL_SaveFile(p, text, strlen(text)));
}

int main(void) {
    SDL_snprintf(s_root, sizeof s_root, "%sdata", SDL_GetBasePath());
    for (int i = 1; i < 4; i++) {
        s_items[i].kind = i - 1;
        s_items[i].v[NEQ_PRICE] = 100;
    }
    put("a", "{\"schema_version\": 1, \"items\": ["
             "{\"id\": 1, \"name\": \"Sword\", \"attack\": 40, \"effect\": \"poison\", \"chance\": 64, \"power\": 32, \"partners\": [\"Agumon\", \"Kotemon\"],"
             " \"bonus\": {\"speed\": 5, \"dark\": -3}},"
             "{\"id\": 2, \"defense\": 30, \"evasion\": 12},"
             "{\"id\": 3, \"effect\": \"element\", \"element\": \"ice\", \"power\": 16}]}");
    put("b", "{\"items\": ["
             "{\"id\": 1, \"attack\": 50},"                       /* only that; the rest stays a's */
             "{\"id\": 2, \"attack\": 9, \"defense\": 99},"     /* the eight below are left out, whole */
             "{\"id\": 1, \"attack\": 60, \"effect\": \"sleepy\"},"
             "{\"id\": 1, \"attack\": 1000},"
             "{\"id\": 1, \"bonus\": {\"speed\": 1, \"dark\": 1, \"ice\": 1}},"
             "{\"id\": 1, \"bonus\": {\"poison\": 1}},"
             "{\"id\": 3, \"bonus\": {\"speed\": 1}},"
             "{\"id\": 4, \"attack\": 1},"
             "7]}");
    put("c", "{\"enabled\": false, \"items\": [{\"id\": 1, \"attack\": 1}]}");
    put("d", "{\"items\": [");
    put("e", "{\"schema_version\": 2, \"items\": [{\"id\": 1, \"attack\": 1}]}");
    assert(native_equipment_load(1) == 8 + 2);
    assert(s_started == 1);
    assert(s_items[1].v[NEQ_ATTACK] == 50 && s_items[1].v[NEQ_EFFECT] == NWE_POISON && s_items[1].v[NEQ_CHANCE] == 64 && s_items[1].v[NEQ_POWER] == 32);
    assert(s_items[1].v[NEQ_PARTNERS] == (1 << 3 | 1) && s_items[1].v[NEQ_PRICE] == 100);
    assert(s_items[1].v[NEQ_STAT1] == 5 && s_items[1].v[NEQ_AMOUNT1] == 5 && s_items[1].v[NEQ_STAT2] == 14 && s_items[1].v[NEQ_AMOUNT2] == -3);
    assert(s_items[2].v[NEQ_DEFENSE] == 30 && s_items[2].v[NEQ_EVASION] == 12 && s_items[2].v[NEQ_ATTACK] == 0);
    assert(s_items[3].v[NEQ_EFFECT] == NAE_ELEMENT && s_items[3].v[NEQ_ELEMENT] == 4 && s_items[3].v[NEQ_POWER] == 16 && s_items[3].v[NEQ_STAT1] == 0);
    puts("equipment OK");
    return 0;
}

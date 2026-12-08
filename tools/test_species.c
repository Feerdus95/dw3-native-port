/* The species mod (platform/ui_digimon.c): data/mods/species/<folder>/species.json read in the order of the folders, a later one's entry
   replacing an earlier one's, what isn't a known name left out and counted by --check-mods, a disabled or broken folder left out whole,
   and the shipped mod (assets/mods/species/00-base) loading with nothing left out. Run by tools/run_tests.py. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"

static char s_root[512];
const char *data_dir(void) { return s_root; }
int g_log;
void native_log(const char *fmt, ...) {}
const void *native_packs_text(int language) { return NULL; }
void native_ui_text(const unsigned char *raw, char *out, int cap) {}

static void put(const char *folder, const char *text) {
    char p[800];

    SDL_snprintf(p, sizeof p, "%s/mods/species/%s", s_root, folder);
    assert(SDL_CreateDirectory(p));
    SDL_strlcat(p, "/species.json", sizeof p);
    assert(SDL_SaveFile(p, text, strlen(text)));
}

static void tags(int id, int attribute, int element, int weak) {
    int a, e, w;

    native_species(id, &a, &e, &w);
    if (a != attribute || e != element || w != weak) {
        fprintf(stderr, "nameId %d: %d %d 0x%X, wanted %d %d 0x%X\n", id, a, e, w, attribute, element, weak);
        abort();
    }
}

int main(void) {
    size_t size;
    char *shipped = SDL_LoadFile(NATIVE_DIR "/assets/mods/species/00-base/species.json", &size);

    assert(shipped != NULL);
    SDL_snprintf(s_root, sizeof s_root, "%sdata", SDL_GetBasePath());
    put("00-base", shipped);
    put("a", "{\"schema_version\": 1, \"species\": ["
             "{\"nameId\": 251, \"name\": \"One\", \"attribute\": \"Vaccine\", \"element\": \"Viento\", \"weak\": [\"Oscuridad\"]},"
             "{\"nameId\": 252, \"name\": \"Two\", \"attribute\": \"Virus\", \"element\": \"Veneno\"},"
             "{\"nameId\": 253, \"attribute\": null, \"element\": \"M\xC3\xA1quina\"},"
             "{\"nameId\": 254, \"attribute\": \"Data\"}]}");
    put("b", "{\"species\": [{\"nameId\": 251, \"attribute\": \"Free\", \"element\": \"Fuego\"}]}");
    put("c", "{\"enabled\": false, \"species\": [{\"nameId\": 253, \"attribute\": \"Data\", \"element\": \"Luz\"}]}");
    put("d", "{\"species\": [");
    assert(native_species_check() == 2); /* Two's Veneno and d's JSON */
    tags(251, 4, 1, 0);                    /* b's, whole */
    tags(252, 0, 0, 0);                    /* left out */
    tags(253, 0, 6, 0);                    /* the element without an attribute; c is off */
    tags(254, 2, 0, 0);
    tags(4, 1, 1, 0x004);                  /* the shipped mod's Agumon: Vaccine, Fire, weak to Ice */
    tags(0, 0, 0, 0);
    tags(256, 0, 0, 0);
    puts("species OK");
    return 0;
}

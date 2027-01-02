/* --check-mods: the files of data/mods that go over the disc's (NNNN.bin), and what lies there that nothing reads */
#include <stdio.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "mod_say.h"

#define DISC_FILES 2382

int native_loose_check(void) {
    static const char *const KNOWN[] = {"digimon", "models", "effects", "scripts", "sounds", "species", "equipment", "sprites", "stages", "fightstages", "characters.json", "battles.bin"};
    char dir[1100], path[1200], *end;
    char **names;
    int n = 0, i, k, bad = 0, own = 0, over = 0;

    SDL_snprintf(dir, sizeof dir, "%s/mods", data_dir());
    names = SDL_GlobDirectory(dir, "*", 0, &n);
    for (i = 0; names != NULL && i < n; i++) {
        SDL_PathInfo info;
        long fid = SDL_strtol(names[i], &end, 10);

        for (k = 0; k < (int)SDL_arraysize(KNOWN) && SDL_strcasecmp(names[i], KNOWN[k]) != 0; k++) {
        }
        SDL_snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        if (SDL_strpbrk(names[i], "/\\") != NULL || k < (int)SDL_arraysize(KNOWN) || !SDL_GetPathInfo(path, &info)) {
            continue;
        }
        if (info.type != SDL_PATHTYPE_FILE || end == names[i] || SDL_strcasecmp(end, ".bin") != 0) {
            mod_say("nothing of the game reads this name");
            mod_verdict(-2, "%s", names[i]);
        } else if (end - names[i] < 4) {
            mod_say("a file's number has 4 digits: %04ld.bin", fid);
            bad += mod_verdict(0, "%s", names[i]);
        } else if (info.size == 0) {
            mod_say("it is empty, and the disc's is read");
            bad += mod_verdict(0, "%s", names[i]);
        } else {
            over += fid < DISC_FILES, own += fid >= DISC_FILES;
        }
    }
    SDL_free(names);
    if (over + own > 0) {
        mod_verdict(1, "NNNN.bin: %d in place of the disc's files, %d new ones", over, own);
    }
    return bad;
}

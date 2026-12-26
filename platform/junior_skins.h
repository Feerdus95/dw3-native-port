/* Junior's skins, the PNGs of data/mods/sprites/junior, by name: the game (sprite_skins.c) and the launcher list them alike */
#ifndef JUNIOR_SKINS_H
#define JUNIOR_SKINS_H
#include <SDL3/SDL.h>

static int SDLCALL junior_skin_order(const void *a, const void *b) {
    return SDL_strcasecmp(*(char *const *)a, *(char *const *)b);
}

/* The Nth (from 1) file's name into name, "" when there is none; how many there are */
static inline int junior_skin(const char *data, int n, char *name, size_t size) {
    char dir[1200];
    char **list;
    int count = 0;

    SDL_snprintf(dir, sizeof dir, "%s/mods/sprites/junior", data);
    list = SDL_GlobDirectory(dir, "*.png", SDL_GLOB_CASEINSENSITIVE, &count);
    name[0] = 0;
    if (list != NULL && n >= 1 && n <= count) {
        SDL_qsort(list, count, sizeof *list, junior_skin_order);
        SDL_strlcpy(name, list[n - 1], size);
    }
    SDL_free(list);
    return count;
}

#endif

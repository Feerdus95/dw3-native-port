/* The UI documents' pictures (ui_doc_int.h): the theme's PNG and .uit files, the disc's, and the frame tables cut out of them. */
#include <SDL3/SDL.h>
#include <string.h>
#include "ui_doc_int.h"

UiTex *ui_tex_new(int w, int h) {
    UiTex *t = SDL_calloc(1, sizeof *t);

    if (t == NULL) return NULL;
    t->px = SDL_calloc((size_t)w * h, 4);
    if (t->px == NULL) {
        SDL_free(t);
        return NULL;
    }
    t->w = w, t->h = h, t->gen = 1, t->dy0 = h, t->dy1 = 0;
    return t;
}

/* A .uit: a picture as the PSX's TIM keeps one, its colours and then a byte a pixel, which goes to the card as it is.
   "UIT1", u16 width, u16 height, u16 colours (1 to 256), u16 0; the colours, RGBA 8888 with straight alpha; width x height indices.
   Little-endian. An index past the colours is a clear pixel. The UI Studio writes them (uiedit/uit.cpp) */
static UiTex *tex_uit(const char *path) {
    size_t n = 0;
    uint8_t *d = SDL_LoadFile(path, &n);
    UiTex *t = NULL;
    size_t size;
    int w, h, colours, i;

    if (d == NULL) return NULL;
    if (n < 12 || SDL_memcmp(d, "UIT1", 4) != 0) {
        SDL_SetError("not a .uit picture");
        return SDL_free(d), NULL;
    }
    w = d[4] | d[5] << 8, h = d[6] | d[7] << 8, colours = d[8] | d[9] << 8, size = (size_t)w * h;
    if (w < 1 || h < 1 || w > 4096 || h > 4096 || colours < 1 || colours > 256 || n != 12 + (size_t)colours * 4 + size) {
        SDL_SetError("a broken .uit picture: %dx%d, %d colours, %u bytes", w, h, colours, (unsigned)n);
        return SDL_free(d), NULL;
    }
    if ((t = SDL_calloc(1, sizeof *t)) != NULL && (t->pal = SDL_calloc(1, 256 * 4 + size)) != NULL) {
        for (i = 0; i < colours; i++) {
            const uint8_t *c = d + 12 + i * 4;
            unsigned a = c[3];

            t->pal[i] = (c[0] * a + 127) / 255 | ((c[1] * a + 127) / 255) << 8 | ((c[2] * a + 127) / 255) << 16 | a << 24;
        }
        t->ix = (uint8_t *)(t->pal + 256);
        SDL_memcpy(t->ix, d + 12 + colours * 4, size);
        t->w = w, t->h = h, t->gen = 1, t->dy0 = h, t->dy1 = 0, t->nearest = 1;
    } else {
        SDL_free(t), t = NULL;
    }
    SDL_free(d);
    return t;
}

/* An image of the theme's, loaded once whatever uses it */
UiTex *doc_image(Ctx *c, const char *rel, const char *k) {
    char path[1400];
    SDL_Surface *s, *r;
    UiTex *tx;
    int i;

    if (strncmp(rel, "disc:", 5) != 0 && (rel[0] == '/' || rel[0] == '\\' || strchr(rel, ':') != NULL || strstr(rel, "..") != NULL)) {
        ERR(c, "%s: %s: %s: '%s': paths are relative to the theme, without '..'", c->file, c->path, k, rel);
        return NULL;
    }
    for (i = 0; i < c->t->ntex; i++) {
        if (strcmp(c->t->tex_path[i], rel) == 0) return c->t->tex[i];
    }
    if (c->t->ntex >= UI_MAX_TEX) {
        ERR(c, "%s: more than %d images", c->file, UI_MAX_TEX);
        return NULL;
    }
    if (strncmp(rel, "disc:", 5) == 0) {
        int w, h;
        uint8_t *px = ui_disc_image(rel + 5, &w, &h);

        if (px == NULL || (tx = ui_tex_new(w, h)) == NULL) {
            SDL_free(px);
            ERR(c, "%s: %s: %s: '%s': no such picture in the game's data (data/files next to the program)", c->file, c->path, k, rel);
            return NULL;
        }
        memcpy(tx->px, px, (size_t)w * h * 4), SDL_free(px);
        tx->nearest = 1;
        c->t->tex[c->t->ntex] = tx;
        c->t->tex_path[c->t->ntex++] = SDL_strdup(rel);
        return tx;
    }
    SDL_snprintf(path, sizeof path, "%s/%s", c->t->dir, rel);
    if (strlen(rel) > 4 && strcmp(rel + strlen(rel) - 4, ".uit") == 0) {
        tx = tex_uit(path);
        if (tx == NULL && strncmp(rel, "portraits/", 10) == 0) { /* the Digimon's, which a theme without its own shares with classic-edit, beside it */
            SDL_snprintf(path, sizeof path, "%s/../classic-edit/%s", c->t->dir, rel);
            tx = tex_uit(path);
        }
        if (tx == NULL) {
            ERR(c, "%s: %s: %s: can't read '%s' (%s)", c->file, c->path, k, rel, SDL_GetError());
            return NULL;
        }
        c->t->tex[c->t->ntex] = tx;
        c->t->tex_path[c->t->ntex++] = SDL_strdup(rel);
        return tx;
    }
    s = SDL_LoadPNG(path);
    /* local/: pictures a theme's user makes and the port doesn't ship; missing, they are blank */
    if (s == NULL && strncmp(rel, "local/", 6) == 0) s = SDL_CreateSurface(1, 1, SDL_PIXELFORMAT_RGBA32);
    if (s == NULL) {
        ERR(c, "%s: %s: %s: can't read '%s' (%s)", c->file, c->path, k, rel, SDL_GetError());
        return NULL;
    }
    if (s->w > 4096 || s->h > 4096) {
        ERR(c, "%s: %s: %s: '%s' is %dx%d, over 4096", c->file, c->path, k, rel, s->w, s->h);
        SDL_DestroySurface(s);
        return NULL;
    }
    tx = ui_tex_new(s->w, s->h);
    r = tx ? SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32) : NULL;
    SDL_DestroySurface(s);
    if (r == NULL) return NULL;
    SDL_PremultiplyAlpha(r->w, r->h, r->format, r->pixels, r->pitch, SDL_PIXELFORMAT_RGBA32, tx->px, r->w * 4, false);
    SDL_DestroySurface(r);
    c->t->tex[c->t->ntex] = tx;
    c->t->tex_path[c->t->ntex++] = SDL_strdup(rel);
    return tx;
}

float (*doc_frames_pool(Ctx *c, int n))[4] {
    float(*f)[4] = SDL_calloc((size_t)n, sizeof *f);

    UiTheme *t = c->t;

    if (f != NULL && t->nfpool < UI_MAX_FPOOL) t->fpool[t->nfpool++] = f; /* the theme frees them */
    else if (f != NULL) SDL_free(f), f = NULL;
    return f;
}

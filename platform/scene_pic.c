/* The pictures of the port's own the 3D models are textured with (scene.h): RGBA, with every size down to a small one made here, so that a
   model far away takes its texels from one as big as it is seen. Both renderers upload them as they are */
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "scene.h"

#define LEAST 32 /* the smallest level's side: past it the parts of a model's texture would run into each other */

static int side(int v, int level) {
    return SDL_max(1, v >> level);
}

uint8_t *scene_pic_level(const ScenePic *p, int map, int level) {
    size_t at = 0;
    int i;

    for (i = 0; i < level; i++) {
        at += (size_t)side(p->w, i) * side(p->h, i) * 4;
    }
    return p->px[map] + at;
}

/* The levels' texels that come from X0, Y0 to X1, Y1 of the first. Of a colour's, each weighs by its alpha, and a clear texel takes the
   colour of the level under it, so that no edge is darkened by what isn't there */
static void levels(ScenePic *p, int map, int x0, int y0, int x1, int y1) {
    int l, x, y, c, k;

    for (l = 1; l < p->levels; l++) {
        const uint8_t *a = scene_pic_level(p, map, l - 1);
        uint8_t *o = scene_pic_level(p, map, l);
        int aw = side(p->w, l - 1), ah = side(p->h, l - 1), w = side(p->w, l), h = side(p->h, l);

        for (y = y0 >> l; y <= (y1 - 1) >> l && y < h; y++) {
            for (x = x0 >> l; x <= (x1 - 1) >> l && x < w; x++) {
                int sum[4] = {0, 0, 0, 0}, all = 0, xs[2] = {x * 2, SDL_min(x * 2 + 1, aw - 1)}, ys[2] = {y * 2, SDL_min(y * 2 + 1, ah - 1)};

                for (k = 0; k < 4; k++) {
                    const uint8_t *t = &a[((size_t)ys[k >> 1] * aw + xs[k & 1]) * 4];
                    int weight = map == SP_COLOR ? t[3] : 255;

                    for (c = 0; c < 3; c++) {
                        sum[c] += t[c] * weight;
                    }
                    sum[3] += t[3], all += weight;
                }
                for (c = 0; c < 3; c++) {
                    o[((size_t)y * w + x) * 4 + c] = (uint8_t)(all ? (sum[c] + all / 2) / all : 0);
                }
                o[((size_t)y * w + x) * 4 + 3] = (uint8_t)((sum[3] + 2) / 4);
            }
        }
    }
    for (l = p->levels - 2; map == SP_COLOR && l >= 0; l--) {
        const uint8_t *a = scene_pic_level(p, map, l + 1);
        uint8_t *o = scene_pic_level(p, map, l);
        int aw = side(p->w, l + 1), ah = side(p->h, l + 1), w = side(p->w, l), h = side(p->h, l);

        for (y = y0 >> l; y <= (y1 - 1) >> l && y < h; y++) {
            for (x = x0 >> l; x <= (x1 - 1) >> l && x < w; x++) {
                if (o[((size_t)y * w + x) * 4 + 3] == 0) {
                    memcpy(&o[((size_t)y * w + x) * 4], &a[((size_t)SDL_min(y / 2, ah - 1) * aw + SDL_min(x / 2, aw - 1)) * 4], 3);
                }
            }
        }
    }
}

/* A picture of W x H without any map: what it had is let go, but not its place on the card */
void scene_pic_size(ScenePic *p, int w, int h) {
    unsigned tex[SP_MAPS];
    int i;

    memcpy(tex, p->tex, sizeof tex);
    for (i = 0; i < SP_MAPS; i++) {
        free(p->px[i]);
    }
    memset(p, 0, sizeof *p);
    memcpy(p->tex, tex, sizeof tex);
    p->w = w, p->h = h, p->stale = 1;
    for (p->levels = 1; SDL_min(w, h) >> p->levels >= LEAST; p->levels++) {
    }
}

size_t scene_pic_bytes(const ScenePic *p) {
    size_t n = 0;
    int i;

    for (i = 0; i < p->levels; i++) {
        n += (size_t)side(p->w, i) * side(p->h, i) * 4;
    }
    return n;
}

uint8_t *scene_pic_room(ScenePic *p, int map) {
    if (p->px[map] == NULL) {
        p->px[map] = malloc(scene_pic_bytes(p));
    }
    return p->px[map];
}

/* One of its maps, W x H RGBA. 0: no memory */
int scene_pic_set(ScenePic *p, int map, const void *rgba) {
    if (scene_pic_room(p, map) == NULL) {
        return 0;
    }
    memcpy(p->px[map], rgba, (size_t)p->w * p->h * 4);
    levels(p, map, 0, 0, p->w, p->h);
    p->stale = 1;
    return 1;
}

/* A block of it copied over another, in every map: a face's blink. The card is given that alone */
void scene_pic_stamp(ScenePic *p, int sx, int sy, int dx, int dy, int w, int h) {
    int i, y;

    if (w <= 0 || h <= 0 || sx < 0 || sy < 0 || dx < 0 || dy < 0 || SDL_max(sx, dx) + w > p->w || SDL_max(sy, dy) + h > p->h || (sx == dx && sy == dy)) {
        return;
    }
    for (i = 0; i < SP_MAPS; i++) {
        if (p->px[i] == NULL) {
            continue;
        }
        for (y = 0; y < h; y++) {
            int r = dy > sy ? h - 1 - y : y;

            memmove(&p->px[i][((size_t)(dy + r) * p->w + dx) * 4], &p->px[i][((size_t)(sy + r) * p->w + sx) * 4], (size_t)w * 4);
        }
        levels(p, i, dx, dy, dx + w, dy + h);
    }
    if (p->box[2] <= p->box[0]) {
        p->box[0] = dx, p->box[1] = dy, p->box[2] = dx + w, p->box[3] = dy + h;
    } else {
        p->box[0] = SDL_min(p->box[0], dx), p->box[1] = SDL_min(p->box[1], dy);
        p->box[2] = SDL_max(p->box[2], dx + w), p->box[3] = SDL_max(p->box[3], dy + h);
    }
}

/* What of LEVEL the card hasn't: X, Y, W, H; 0: nothing. Once all its levels are up: scene_pic_sent */
int scene_pic_news(const ScenePic *p, int level, int r[4]) {
    int w = side(p->w, level), h = side(p->h, level);

    if (p->stale) {
        r[0] = r[1] = 0, r[2] = w, r[3] = h;
        return 1;
    }
    if (p->box[2] <= p->box[0]) {
        return 0;
    }
    r[0] = SDL_min(p->box[0] >> level, w - 1), r[1] = SDL_min(p->box[1] >> level, h - 1);
    r[2] = SDL_min(((p->box[2] - 1) >> level) + 1, w) - r[0], r[3] = SDL_min(((p->box[3] - 1) >> level) + 1, h) - r[1];
    return 1;
}

void scene_pic_sent(ScenePic *p) {
    p->stale = 0, p->box[0] = p->box[2] = 0;
}

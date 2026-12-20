/* Effects made by recipe (effect_recipes, native.h): a battle's 2D impact effect drawn from a few grey pieces (the PNGs of effects, by the exe,
   or of assets/effects in the tree: a puff, a tongue of flame, a ring, a star, a shard) that the code moves, turns, grows, colours and wears
   away, as effects/recipes.json says, instead of the game's fixed frames. So one recipe is every case of the effect:
     the attacker's stage ("levels": which fighter is what) its size, how many bursts and how far apart they go off;
     a critical hit           a star, a moment standing still, shards thrown out;
     the advantage            brighter colours, a ring more, twice the sparks and a column of flames ("column": its tongues);
     the disadvantage         dull colours, smaller, over sooner, sparks that fall and bounce.
   It lasts what the game's own does ("ticks"), so the attack's script runs as ever.
   A picture is worked out here, 30 a second as the game's effects, at twice the game's screen, and uploaded: the same in every
   renderer. Colours are ramps of 7, dark to bright, and fading is a dither, not a blend: the game's own look. */
#include <math.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "renderer.h"
#include "json.h"
#include "../include/native.h"

#define Z 2 /* the picture's pixels to one of the game's screen, which everything below is counted in */
#define W (400 * Z) /* the picture, its middle at the effect's point: past the screen's 320x240 on every side */
#define H (288 * Z)
#define N 128 /* a piece's side */
#define STEPS 32 /* the pictures of an effect, whatever it lasts */
#define RUNS 8 /* as many as a script plays at once */
#define RECIPES 8
#define EFFECTS 8
#define BURSTS 12
#define LEVELS 1024
#define FIRST_RUN 0xF00 /* a run's number among effects.c's sets */

enum { PUFF, TONGUE = 4, RING = 7, STAR, SHARD, PIECES };
static const char *const FILES[PIECES] = {"puff0", "puff1", "puff2", "puff3", "tongue0", "tongue1", "tongue2", "ring0", "star0", "shard0"};
static const char *const STAGES[] = {"", "rookie", "champion", "ultimate", "mega"};
enum { NORMAL, ADVANTAGE, DISADVANTAGE, SMOKE, RAMPS };
static const char *const RAMP_NAMES[RAMPS] = {"normal", "advantage", "disadvantage", "smoke"};

typedef struct {
    float size, at[BURSTS][2];
    int bursts, tongues, sparks, rings, smoke;
} Stage;

typedef struct {
    int effects, column;
    struct {
        int id, ticks, stage;
        float size;
    } effect[EFFECTS];
    Uint32 ramp[RAMPS][7];
    Stage stage[5]; /* by STAGES, 0 unused */
} Recipe;

typedef struct {
    const Recipe *r;
    int stage, critical, edge, ticks, step; /* step: the picture in img, -1 for none */
    float size;
    Uint32 seed;
    SDL_Surface *img;
    unsigned tex;
} Run;

int g_effect_recipes; /* effect_recipes = 1 (options_list.h) */
static Recipe *s_recipes;
static int s_count;
static Uint8 (*s_piece)[N * N]; /* and a last one, how near its middle each texel is: the hole's shape */
static Uint8 s_level[LEVELS];
static Run s_run[RUNS];
static int s_next;
static unsigned s_last; /* the frame the last one started, for those that come in a row */

static float num(Json *o, const char *key, float lo, float hi, float without) {
    Json *v = json_get(o, key);

    return v != NULL && v->type == 'n' ? SDL_clamp((float)v->num, lo, hi) : without;
}

static int stage_named(Json *v) {
    int i;

    for (i = 1; v != NULL && v->type == 's' && i < 5; i++) {
        if (strcmp(v->str, STAGES[i]) == 0) {
            return i;
        }
    }
    return 0;
}

static int read_recipe(Json *j, Recipe *r) {
    Json *v, *e;
    int i, k;

    v = json_get(j, "effects");
    for (i = 0; i < json_len(v) && r->effects < EFFECTS; i++) {
        e = json_at(v, i);
        r->effect[r->effects].id = (int)num(e, "id", -1, 9999, -1);
        r->effect[r->effects].ticks = (int)num(e, "ticks", STEPS, 600, 60);
        r->effect[r->effects].size = num(e, "size", 0.1f, 3, 1);
        r->effect[r->effects].stage = stage_named(json_get(e, "stage"));
        if (r->effect[r->effects].stage == 0) {
            r->effect[r->effects].stage = 2;
        }
        r->effects++;
    }
    for (i = 0; i < RAMPS; i++) {
        v = json_get(json_get(j, "colors"), RAMP_NAMES[i]);
        if (json_len(v) != 7) {
            LOG("effects: recipes.json: colors.%s needs 7 colours, dark to bright", RAMP_NAMES[i]);
            return 0;
        }
        for (k = 0; k < 7; k++) {
            e = json_at(v, k);
            if (e->type != 's' || strlen(e->str) != 6) {
                LOG("effects: recipes.json: colors.%s: a colour is \"rrggbb\"", RAMP_NAMES[i]);
                return 0;
            }
            r->ramp[i][k] = SDL_Swap32BE((Uint32)SDL_strtoul(e->str, NULL, 16) << 8 | 0xFF); /* R, G, B, A in memory */
        }
    }
    for (i = 1; i < 5; i++) {
        Stage *s = &r->stage[i];
        float spread;

        e = json_get(json_get(j, "stages"), STAGES[i]);
        v = json_get(e, "layout");
        v = v != NULL && v->type == 's' ? json_get(json_get(j, "layouts"), v->str) : NULL;
        if (e == NULL || json_len(v) == 0) {
            LOG("effects: recipes.json: stages.%s or its layout is missing", STAGES[i]);
            return 0;
        }
        spread = num(e, "spread", 0, 3, 1);
        s->size = num(e, "size", 0.1f, 4, 1);
        s->bursts = (int)num(e, "bursts", 1, (float)SDL_min(BURSTS, json_len(v)), 1);
        s->tongues = (int)num(e, "tongues", 0, 24, 0);
        s->sparks = (int)num(e, "sparks", 0, 60, 0);
        s->rings = (int)num(e, "rings", 0, 4, 0);
        s->smoke = (int)num(e, "smoke", 0, 12, 0);
        for (k = 0; k < s->bursts; k++) {
            s->at[k][0] = (float)json_int(json_at(json_at(v, k), 0)) * spread;
            s->at[k][1] = (float)json_int(json_at(json_at(v, k), 1)) * spread;
        }
    }
    r->column = (int)num(j, "column", 0, 16, 0);
    return r->effects > 0;
}

/* The pieces and the recipes, the first time one is asked for with the option on; what is wrong is logged and the game's effects play */
static void load(void) {
    static int s_tried;
    char dir[1024], path[1100];
    JsonInfo ji;
    Json *root, *list;
    Recipe *recipes;
    int i, k, x, y;

    if (s_tried) {
        return;
    }
    s_tried = 1;
    SDL_snprintf(dir, sizeof dir, "%seffects", SDL_GetBasePath());
    if (!SDL_GetPathInfo(dir, NULL)) {
        SDL_snprintf(dir, sizeof dir, "%s../assets/effects", SDL_GetBasePath());
    }
    SDL_snprintf(path, sizeof path, "%s/recipes.json", dir);
    if ((root = json_load(path, JSON_LIMITS_STAGE, &ji)) == NULL) {
        LOG("effects: %s: %s (line %d)", path, ji.msg, ji.line);
        return;
    }
    s_piece = SDL_calloc(PIECES + 1, sizeof *s_piece);
    recipes = SDL_calloc(RECIPES, sizeof *recipes);
    if (s_piece == NULL || recipes == NULL) {
        json_free(root);
        return;
    }
    for (i = 0; i < PIECES; i++) {
        SDL_Surface *png, *img;

        SDL_snprintf(path, sizeof path, "%s/%s.png", dir, FILES[i]);
        png = SDL_LoadPNG(path);
        img = png != NULL ? SDL_ConvertSurface(png, SDL_PIXELFORMAT_RGBA32) : NULL;
        SDL_DestroySurface(png);
        if (img == NULL) {
            LOG("effects: %s: %s", path, SDL_GetError());
            json_free(root);
            return;
        }
        for (y = 0; y < N; y++) { /* of any size */
            for (x = 0; x < N; x++) {
                s_piece[i][y * N + x] = ((Uint8 *)img->pixels)[(size_t)(y * img->h / N) * img->pitch + (size_t)(x * img->w / N) * 4];
            }
        }
        SDL_DestroySurface(img);
    }
    for (y = 0; y < N; y++) {
        for (x = 0; x < N; x++) {
            float dx = ((float)x + 0.5f) * 2 / N - 1, dy = ((float)y + 0.5f) * 2 / N - 1;

            /* torn by another piece's grey, turned: a plain round one shows as a target in the middle */
            s_piece[PIECES][y * N + x] = (Uint8)SDL_min(255.0f, SDL_max(0.0f, 1 - sqrtf(dx * dx + dy * dy)) * (90 + 1.1f * (float)s_piece[PUFF + 2][x * N + N - 1 - y]));
        }
    }
    list = json_get(root, "recipes");
    for (i = 0; i < json_len(list) && s_count < RECIPES; i++) {
        SDL_zero(recipes[s_count]);
        s_count += read_recipe(json_at(list, i), &recipes[s_count]);
    }
    s_recipes = recipes;
    for (i = 1; i < 5; i++) {
        list = json_get(json_get(root, "levels"), STAGES[i]);
        for (k = 0; k < json_len(list); k++) {
            int id = json_int(json_at(list, k));

            if (id > 0 && id < LEVELS) {
                s_level[id] = (Uint8)i;
            }
        }
    }
    json_free(root);
}

static Uint32 s_rng;

static float rnd(void) {
    s_rng ^= s_rng << 13, s_rng ^= s_rng >> 17, s_rng ^= s_rng << 5;
    return (float)(s_rng >> 8) / 16777216.0f;
}

static const Uint8 BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

/* One piece at (cx, cy): SIZE its half side, TALL how much higher than wide, turned by ROT. Its grey, brighter by HEAT, picks the
   ramp's colour; what is darker than CUT isn't drawn, which is how it wears away, and HOLE opens it from the middle; ALPHA is the dither */
static void piece(Uint32 *px, int which, float cx, float cy, float size, float tall, float rot, float heat, float cut, float hole, const Uint32 *ramp, float alpha) {
    const float c = cosf(rot), s = sinf(rot), half = size * Z, scale = N * 65536.0f / (2 * half);
    const float rx = half * (fabsf(c) + tall * fabsf(s)), ry = half * (fabsf(s) + tall * fabsf(c)); /* the turned box's */
    const int x0 = SDL_max(0, (int)(cx * Z - rx)), x1 = SDL_min(W, (int)(cx * Z + rx) + 1), y0 = SDL_max(0, (int)(cy * Z - ry)), y1 = SDL_min(H, (int)(cy * Z + ry) + 1);
    const int dux = (int)(c * scale), dvx = (int)(-s * scale / tall), holed = (int)(SDL_max(hole, 0.0f) * 1.6f * 256), shown = (int)ceilf(alpha * 16 - 0.5f);
    const Uint8 *grey = s_piece[which], *mid = s_piece[PIECES];
    Uint32 color[256]; /* by the grey left, 0 for what isn't drawn */
    int x, y, i;

    if (size < 0.5f || alpha <= 0) {
        return;
    }
    for (i = 0; i < 256; i++) {
        float q = (float)i / 255;

        color[i] = q > cut ? ramp[SDL_clamp((int)((q - cut) / (1 - cut) * heat * 7), 0, 6)] : 0;
    }
    for (y = y0; y < y1; y++) {
        const float dx = (float)x0 + 0.5f - cx * Z, dy = (float)y + 0.5f - cy * Z;
        const Uint8 *dither = BAYER[y & 3];
        Uint32 *to = px + y * W;
        unsigned u = (unsigned)(int)((dx * c + dy * s) * scale + N * 32768.0f), v = (unsigned)(int)((dy * c - dx * s) * scale / tall + N * 32768.0f); /* 16.16 texels */

        for (x = x0; x < x1; x++, u += (unsigned)dux, v += (unsigned)dvx) {
            int at, q;

            if (u >= N << 16 || v >= N << 16 || dither[x & 3] >= shown) {
                continue;
            }
            at = (int)(v >> 16) * N + (int)(u >> 16);
            q = grey[at] - (holed * mid[at] >> 8);
            if (q > 0 && color[q] != 0) {
                to[x] = color[q];
            }
        }
    }
}

static void dot(Uint32 *px, int x, int y, int n, Uint32 color) {
    int i, k;

    for (i = y; i < y + n; i++) {
        for (k = x; k < x + n; k++) {
            if (k >= 0 && k < W && i >= 0 && i < H) {
                px[i * W + k] = color;
            }
        }
    }
}

/* The run's picture number F of STEPS */
static void paint(Run *run, int f) {
    static const float FLASH[8] = {1, 1.25f, 1.15f, 1.1f, 1, 0.9f, 0.7f, 0.4f};
    const Stage *st = &run->r->stage[run->stage];
    const int good = run->edge > 0, bad = run->edge < 0;
    const Uint32 *ramp = run->r->ramp[good ? ADVANTAGE : bad ? DISADVANTAGE : NORMAL], *smoke = run->r->ramp[SMOKE];
    const float k = st->size * run->size * (good ? 1.12f : bad ? 0.82f : 1), spread = run->size * (bad ? 0.8f : 1), cx = W / 2 / Z, cy = H / 2 / Z;
    const float end = STEPS * (bad ? 0.8f : 1), life = bad ? 11 : 13;
    struct {
        float x, y, size, at;
    } b[BURSTS];
    float t = (float)f, u;
    Uint32 *px = run->img->pixels;
    Uint32 white[7];
    int i, n = st->bursts;

    memset(px, 0, W * H * 4);
    s_rng = run->seed;
    if (run->critical) { /* it stands still a moment, then catches up: over when it always was */
        t = f < 8 ? (float)SDL_min(f, 3) : 3 + (float)(f - 7) * (STEPS - 3) / (STEPS - 7);
    }
    for (i = 0; i < n; i++) {
        b[i].x = cx + st->at[i][0] * spread + rnd() * 10 - 5;
        b[i].y = cy + st->at[i][1] * spread + rnd() * 8 - 4;
        b[i].size = 0.8f + 0.2f * rnd();
        b[i].at = (float)i * (end - life - 3) / (float)SDL_max(1, n - 1);
    }
    for (i = 0; i < st->smoke + (bad ? 4 : 0); i++) {
        float turn = rnd() * 6.28f, s = b[i % n].at + 7;

        u = (t - s) / (end - s + 3);
        if (u > 0 && u < 1) {
            piece(px, PUFF + i % 4, b[i % n].x, b[i % n].y - u * 22 * k, (10 + 12 * u) * k, 1, turn, 0.55f, 0.3f + 0.35f * u, 0.5f * u, smoke, 0.62f * (1 - u));
        }
    }
    for (i = 0; good && i < run->r->column; i++) { /* the column, from the ground up behind the bursts */
        float side = (i & 1 ? 1.0f : -1.0f) * (3 + 6 * rnd());

        u = (t - 4 - (float)i * 2.2f) / 12;
        if (u > 0 && u < 1) {
            piece(px, TONGUE + (i + (int)(t / 2)) % 3, cx + side * k, cy + (34 - 84 * u) * k, (21 - 9 * u) * k, 1.5f, side * 0.012f, 0.95f - 0.45f * u, 0.1f + 0.5f * u * u, 0, ramp, 1.35f - 0.7f * u);
        }
    }
    for (i = 0; !bad && i < st->tongues; i++) {
        float s = b[i % n].at + 2 + rnd() * 2, h = rnd(), side = (float)(i / n + i % 2) * 1.2f - 0.6f;

        u = (t - s) / 11;
        if (u > 0 && u < 1) {
            piece(px, TONGUE + (i + (int)(t / 2)) % 3, b[i % n].x + side * 14 * k, b[i % n].y + 4 * k - u * (16 + 16 * h) * k, (13 + 7 * h) * k * (1 - 0.35f * u), 1.45f, side * 0.3f, 0.95f - 0.5f * u, 0.12f + 0.5f * u, 0, ramp, 1.1f - 0.6f * u);
        }
    }
    for (i = 0; i < n; i++) {
        u = (t - b[i].at) / life;
        if (u >= 0 && u < 1) {
            piece(px, PUFF + i % 4, b[i].x, b[i].y - u * 3, 24 * k * b[i].size * (0.42f + 0.58f * SDL_min(1.0f, u * 3.2f)) * (1 + 0.12f * u), 1, (float)i * 1.7f,
                  u < 0.3f ? 0.8f + 1.1f * u : 1.13f - 0.75f * (u - 0.3f), 0.1f + 0.42f * SDL_max(0.0f, u - 0.35f), SDL_max(0.0f, u - 0.28f) * 1.15f, ramp, 1.25f - SDL_max(0.0f, u - 0.5f) * 1.7f);
        }
    }
    for (i = 0; i < st->rings + good; i++) {
        u = (t - 2 - (float)i * 5) / 11;
        if (u > 0 && u < 1) {
            piece(px, RING, cx, cy + 4 * k, (14 + 46 * powf(u, 0.7f)) * k, 0.62f, 0, 1.15f - 0.75f * u, 0.15f + 0.5f * u, 0, ramp, 1.1f - 0.8f * u);
        }
    }
    for (i = 0; i < st->sparks * (good ? 2 : 1); i++) {
        float a = rnd() * 6.28f, v = (1.4f + 2.2f * rnd()) * (0.7f + 0.33f * k), s = 1 + rnd() * end * 0.45f, last = 9 + rnd() * 8, q = t - s, x, y;

        if (q > 0 && q < last) {
            x = cx + cosf(a) * (4 * k + v * q);
            if (bad) { /* they fall and bounce */
                y = cy + 12 * k + 10 - fabsf(sinf(SDL_min(q / 6, 2.4f) * 2.618f)) * 16 * expf(-q / 7) + fabsf(sinf(a)) * 4;
            } else {
                y = cy + sinf(a) * (4 * k + v * q) * 0.8f - 0.35f * q + 0.05f * q * q;
            }
            dot(px, (int)(x * Z), (int)(y * Z), i % 3 == 0 && q < last * 0.6f ? 3 : 2, ramp[q < last * 0.4f ? 5 : q < last * 0.75f ? 3 : 1]);
        }
    }
    if (run->critical) {
        if (f < 8) {
            for (i = 0; i < 7; i++) {
                white[i] = ramp[SDL_min(i + 2, 6)];
            }
            piece(px, STAR, cx, cy, 39 * k * FLASH[f] + 8, 1, 0, 1.6f, 0.08f, 0, white, 1.2f);
            if (f < 2) {
                for (i = 0; i < 7; i++) {
                    white[i] = 0xFFFFFFFF;
                }
                piece(px, PUFF, cx, cy, (7.5f + 3.3f * (float)f) * k, 1, 0, 1, 0.1f, 0, white, 1.2f);
            }
        }
        for (i = 0; i < 7 + (int)(4.7f * k); i++) {
            float a = (float)i * 2.399f + 0.4f, v = (3.2f + 2.6f * rnd()) * (0.65f + 0.3f * k), size = (3.4f + 3 * rnd()) * (0.7f + 0.27f * k), q = (float)f - 6;

            if (q > 0 && q < 17) {
                piece(px, SHARD, cx + cosf(a) * v * q, cy + sinf(a) * v * q * 0.8f + 0.11f * q * q, size * (1 - q / 26), 1.7f, a + q * 0.5f, 1.1f - 0.04f * q, 0.05f, 0, ramp, 1.3f - q / 20);
            }
        }
    }
}

int native_effect_recipe(int effect, int fighter, int critical, int edge, int *ticks) {
    int i, k;

    if (!g_effect_recipes) {
        return -1;
    }
    load();
    for (i = 0; i < s_count; i++) {
        for (k = 0; k < s_recipes[i].effects; k++) {
            Run *run = &s_run[s_next];
            int level = fighter > 0 && fighter < LEVELS ? s_level[fighter] : 0;

            if (s_recipes[i].effect[k].id != effect) {
                continue;
            }
            if (run->img == NULL && (run->img = SDL_CreateSurface(W, H, SDL_PIXELFORMAT_RGBA32)) == NULL) {
                return -1;
            }
            run->r = &s_recipes[i];
            run->stage = level != 0 ? level : s_recipes[i].effect[k].stage;
            run->critical = critical != 0, run->edge = edge;
            run->size = s_recipes[i].effect[k].size * (s_last != 0 && native_frame() - s_last < 40 ? 0.8f : 1); /* hits in a row: smaller, not one blot */
            run->ticks = *ticks = s_recipes[i].effect[k].ticks;
            run->seed = run->seed * 1664525 + 1013904223u + (Uint32)s_next * 7919;
            run->seed += run->seed == 0;
            run->step = -1;
            s_last = native_frame();
            s_next = (s_next + 1) % RUNS;
            return FIRST_RUN + (int)(run - s_run);
        }
    }
    return -1;
}

/* Effects.c's native_effect_draw for a set that is a run: 0 for any other */
int native_recipe_draw(int set, int tick, float x, float y, float xs, int cx1, int cy1, int cx2, int cy2) {
    Run *run = &s_run[set & (RUNS - 1)];
    int step;

    if (set < FIRST_RUN) {
        return 0;
    }
    if (set >= FIRST_RUN + RUNS || run->img == NULL) {
        return 1;
    }
    step = SDL_clamp(tick * STEPS / run->ticks, 0, STEPS - 1);
    if (step != run->step) {
        paint(run, step);
        run->step = step;
        if (!gfx_image_update(run->img, &run->tex)) {
            run->step = -1;
            return 1;
        }
    }
    gfx_image(run->img, &run->tex, x - W / 2 / Z * xs, y - H / 2 / Z, x + W / 2 / Z * xs, y + H / 2 / Z, 0, cx1, cy1, cx2, cy2);
    return 1;
}

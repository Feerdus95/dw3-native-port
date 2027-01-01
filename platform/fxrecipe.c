/* Effects made by recipe (effect_recipes, native.h): a battle's 2D impact effect drawn from a few grey pieces (the PNGs of effects, by the exe,
   or of assets/effects in the tree: a puff, noise for the flames, a ring, a star, a shard) that the code moves, turns, grows, colours and wears
   away, as effects/recipes.json says, instead of the game's fixed frames. So one recipe is every case of the effect:
     the attacker's stage ("levels": which fighter is what) its size, how many bursts and how far apart they go off;
     a critical hit           a moment standing still, shards thrown out, and the hit's star;
     the advantage            brighter colours, twice the sparks and a column of fire ("column": its size, 0 none);
     the disadvantage         dull colours, smaller, over sooner, sparks that fall and bounce.
   It lasts what the game's own does ("ticks"), so the attack's script runs as ever.
   A picture is worked out here, 30 a second as the game's effects, at twice the game's screen, and uploaded: the same in every
   renderer. Colours are ramps of 7, dark to bright; nothing fades, it wears away to pieces, and only the smoke is see-through.
   Every attack's script plays the hit (effect 2) at the same moment and place as the technique's effect, so they are made as one: the hit
   ("kind": "hit", paint_hit) takes the colours of the technique's recipe and is smaller under it, and the fire grows out of it as it opens.
   The strongest ones' pillars are a third kind ("pillar", paint_pillar): the stage is how many and how wide.
   The other elements' have a kind for each effect (fxelements.h), and their colours are one of "palettes", by name.
   So do the states, the help and the launches (fxstates.h). "tinted" ones take the colours of the technique's element, and a recipe with an
   "element" is that element's in place of the effects in "instead": earth, light and nature, which have none in the game. */
#include <math.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "renderer.h"
#include "scene.h"
#include "json.h"
#include "../include/native.h"

#define Z 2 /* the picture's pixels to one of the game's screen, which everything below is counted in */
#define W (400 * Z) /* the picture, its middle at the effect's point: past the screen's 320x240 on every side */
#define H (288 * Z)
#define N 128 /* a piece's side */
#define STEPS 32 /* the pictures of an effect, whatever it lasts */
#define RUNS 8 /* as many as a script plays at once */
#define RECIPES 64
#define INSTEAD 24 /* the effects of the game that a recipe of an element stands in for, at most */
#define TINTS 12 /* TechData.element: 2 fire, 3 water, 4 ice, 5 wind, 6 thunder, 7 machine, 8 dark, and extra_elements' 9 earth, 10 light, 11 nature */
#define EFFECTS 8
#define BURSTS 12
#define LEVELS 1024
#define FIRST_RUN 0xF00 /* a run's number among effects.c's sets */

enum { PUFF, NOISE = 4, RING, STAR, SHARD, PIECES };
static const char *const FILES[PIECES] = {"puff0", "puff1", "puff2", "puff3", "noise0", "ring0", "star0", "shard0"};
static const char *const STAGES[] = {"", "rookie", "champion", "ultimate", "mega"};
enum { NORMAL, ADVANTAGE, DISADVANTAGE, SMOKE, ACCENT, BURNT, RAMPS }; /* ACCENT: the hit's and the elements'; BURNT: the elements' */
static const char *const RAMP_NAMES[RAMPS] = {"normal", "advantage", "disadvantage", "smoke", "accent", "burnt"};
enum { FIRE, HIT, PILLAR, SPLASH, SPIRES, FROST, WHIRLS, BLADES, STRIKES, ORBS, BLASTS, SCRAP, DARK, NEEDLES, BEAMS,
       QUAKE, BOULDERS, RAYS, HALO, VINES, LEAVES, POISON, JOLTS, DAZE, SLEEP, DOOM, DRAIN, CHAINS, DOLL, RUNES, GHOST, HAND, TWINKLE, PIXELS,
       CIRCLE, BOOST, WINGS, LOCK, FLURRY, SWORD, SLASH, CLAWS, CAST, MUZZLE, KINDS }; /* from SPLASH on, fxelements.h; from QUAKE on, fxstates.h */
static const char *const KIND_NAMES[KINDS] = {"fire", "hit", "pillar", "splash", "spires", "frost", "whirls", "blades", "strikes", "orbs", "blasts", "scrap", "dark", "needles", "beams",
    "quake", "boulders", "rays", "halo", "vines", "leaves", "poison", "jolts", "daze", "sleep", "doom", "drain", "chains", "doll", "runes", "ghost", "hand", "twinkle", "pixels",
    "circle", "boost", "wings", "lock", "flurry", "sword", "slash", "claws", "cast", "muzzle"};
static const char *const TINT_NAMES[TINTS] = {"", "", "fire", "water", "ice", "wind", "thunder", "machine", "dark", "earth", "light", "nature"};

/* How much light each gives (attack_lights): none what is only matter */
static const float GLOWS[KINDS] = {[FIRE] = 1, [HIT] = 0.7f, [PILLAR] = 1, [SPIRES] = 0.3f, [FROST] = 0.3f, [STRIKES] = 1, [ORBS] = 1, [BLASTS] = 1, [DARK] = 0.7f, [BEAMS] = 1,
    [RAYS] = 1, [HALO] = 0.9f, [JOLTS] = 0.8f, [RUNES] = 0.7f, [TWINKLE] = 0.5f, [CIRCLE] = 0.7f, [BOOST] = 0.6f, [WINGS] = 0.6f, [SWORD] = 0.5f, [CAST] = 0.8f, [MUZZLE] = 1};

typedef struct {
    float size, at[BURSTS][2];
    int bursts, flames, sparks, rings, smoke;
    int rays, waves, ticks; /* a hit's */
} Stage;

typedef struct {
    int effects, kind;
    float column;
    unsigned last; /* the frame it last started, for those that come in a row */
    struct {
        int id, ticks, stage, look; /* look: which of a kind's (fxstates.h) */
        float size, x, y; /* x, y: where its middle is from the effect's point */
    } effect[EFFECTS];
    int tinted; /* it takes the colours of the technique's element */
    int element, instead[INSTEAD]; /* a recipe for a technique of ELEMENT, 0 for any, in place of those effects (0: no more) */
    Uint32 ramp[RAMPS][7];
    Stage stage[5]; /* by STAGES, 0 unused */
} Recipe;

typedef struct {
    const Recipe *r;
    const Uint32 (*ramp)[7]; /* its colours: the recipe's, or its technique's element's */
    int tinted; /* they aren't its own */
    int look;
    float x, y;
    int stage, critical, edge, ticks, step, under; /* step: the picture in img, -1 for none; under: a hit under a technique's effect */
    float size;
    float ground, above; /* how far under the middle the ground is, and over it a target that flies, in screen pixels (native_effect_ground) */
    int row; /* it came in a row */
    Uint32 seed;
    SDL_Surface *img;
    unsigned tex;
    float glow[6]; /* the picture's light (lamp_picture) */
} Run;

int g_effect_recipes; /* effect_recipes = 1 (options_list.h) */
static Recipe *s_recipes;
static Uint32 (*s_tint)[RAMPS][7]; /* the elements' colours, by TechData.element: s_tint[element] */
static int s_count;
static Uint8 (*s_piece)[N * N]; /* and a last one, how near its middle each texel is: the hole's shape */
static Uint8 s_level[LEVELS];
static Run s_run[RUNS];
static int s_next;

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

static Uint32 blend(Uint32 a, Uint32 b, float u) { /* U of 1 of B in A, channel by channel */
    Uint32 out = 0xFF000000;
    int i;

    for (i = 0; i < 24; i += 8) {
        out |= (Uint32)((float)(a >> i & 255) * (1 - u) + (float)(b >> i & 255) * u) << i;
    }
    return out;
}

/* A palette's ramps. "normal" is all it needs: with the advantage it is that one brighter, against it that one dull, "accent" the brighter one,
   the smoke grey and the burnt nearly black */
static int read_colors(Json *colors, Uint32 (*ramp)[7]) {
    int i, k;

    for (i = 0; i < RAMPS; i++) {
        Json *v = json_get(colors, RAMP_NAMES[i]);

        for (k = 0; k < 7 && v == NULL && i > 0; k++) {
            const Uint32 own = ramp[NORMAL][k], grey = 0x01010101u * (Uint32)(40 + 24 * k);

            ramp[i][k] = 0xFF000000 | (i == DISADVANTAGE ? blend(own, grey, 0.62f) : i == SMOKE ? blend(own, 0x01010101u * (Uint32)(58 + 17 * k), 0.8f) : i == BURNT ? blend(0, own, 0.04f + 0.05f * (float)k) : blend(own, ramp[NORMAL][SDL_min(k + 1, 6)], 0.6f));
        }
        if (v == NULL && i > 0) {
            continue;
        }
        if (json_len(v) != 7) {
            LOG("effects: recipes.json: colors.%s needs 7 colours, dark to bright", RAMP_NAMES[i]);
            return 0;
        }
        for (k = 0; k < 7; k++) {
            Json *e = json_at(v, k);

            if (e->type != 's' || strlen(e->str) != 6) {
                LOG("effects: recipes.json: colors.%s: a colour is \"rrggbb\"", RAMP_NAMES[i]);
                return 0;
            }
            ramp[i][k] = SDL_Swap32BE((Uint32)SDL_strtoul(e->str, NULL, 16) << 8 | 0xFF); /* R, G, B, A in memory */
        }
    }
    return 1;
}

static int read_recipe(Json *j, Json *palettes, Recipe *r) {
    Json *v, *e, *colors = json_get(j, "colors");
    int i, k;

    v = json_get(j, "kind");
    while (v != NULL && (v->type != 's' || strcmp(v->str, KIND_NAMES[r->kind]) != 0)) {
        if (++r->kind == KINDS) {
            LOG("effects: recipes.json: no such kind");
            return 0;
        }
    }
    v = json_get(j, "effects");
    for (i = 0; i < json_len(v) && r->effects < EFFECTS; i++) {
        e = json_at(v, i);
        r->effect[r->effects].id = (int)num(e, "id", -1, 9999, -1);
        r->effect[r->effects].ticks = (int)num(e, "ticks", 4, 600, 60);
        r->effect[r->effects].look = (int)num(e, "look", 0, 9, 0);
        r->effect[r->effects].x = num(e, "x", -400, 400, 0);
        r->effect[r->effects].y = num(e, "y", -400, 400, 0);
        r->effect[r->effects].size = num(e, "size", 0.1f, 3, 1);
        r->effect[r->effects].stage = stage_named(json_get(e, "stage"));
        if (r->effect[r->effects].stage == 0) {
            r->effect[r->effects].stage = 2;
        }
        r->effects++;
    }
    if (colors != NULL && colors->type == 's') {
        colors = json_get(palettes, colors->str);
    }
    v = json_get(j, "tinted");
    r->tinted = v != NULL && v->type == 'b' && v->num != 0;
    v = json_get(j, "element");
    for (i = 2; v != NULL && v->type == 's' && i < TINTS; i++) {
        r->element = strcmp(v->str, TINT_NAMES[i]) == 0 ? i : r->element;
    }
    v = json_get(j, "instead");
    for (i = 0; i < json_len(v) && i < INSTEAD; i++) {
        r->instead[i] = json_int(json_at(v, i));
    }
    if (!read_colors(colors, r->ramp)) {
        return 0;
    }
    for (i = 1; i < 5; i++) {
        Stage *s = &r->stage[i];
        float spread;

        e = json_get(json_get(j, "stages"), STAGES[i]);
        if (r->kind == HIT && e != NULL) {
            s->size = num(e, "size", 0.1f, 4, 1);
            s->ticks = (int)num(e, "ticks", 4, 120, 24);
            s->rays = (int)num(e, "rays", 0, 40, 8);
            s->waves = (int)num(e, "waves", 0, 4, 1);
            s->sparks = (int)num(e, "sparks", 0, 60, 0);
            s->smoke = (int)num(e, "smoke", 0, 12, 0);
            continue;
        }
        if (r->kind >= QUAKE && e == NULL) { /* most of them are the same size and count by stage */
            static const float SIZE[5] = {0, 0.82f, 1, 1.18f, 1.36f};

            s->size = SIZE[i], s->bursts = 2 * i;
            continue;
        }
        if (r->kind >= SPLASH && e != NULL) {
            s->size = num(e, "size", 0.1f, 4, 1);
            s->bursts = (int)num(e, "bursts", 1, 300, 3);
            continue;
        }
        v = json_get(e, "layout");
        v = v != NULL && v->type == 's' ? json_get(json_get(j, "layouts"), v->str) : NULL;
        if (e == NULL || json_len(v) == 0) {
            LOG("effects: recipes.json: stages.%s or its layout is missing", STAGES[i]);
            return 0;
        }
        spread = num(e, "spread", 0, 3, 1);
        s->size = num(e, "size", 0.1f, 4, 1);
        s->bursts = (int)num(e, "bursts", 1, (float)SDL_min(BURSTS, json_len(v)), 1);
        s->flames = (int)num(e, "flames", 0, 24, 0);
        s->sparks = (int)num(e, "sparks", 0, 60, 0);
        s->rings = (int)num(e, "rings", 0, 4, 0);
        s->smoke = (int)num(e, "smoke", 0, 12, 0);
        for (k = 0; k < s->bursts; k++) {
            s->at[k][0] = (float)json_int(json_at(json_at(v, k), 0)) * spread;
            s->at[k][1] = (float)json_int(json_at(json_at(v, k), 1)) * spread;
        }
    }
    r->column = num(j, "column", 0, 3, 0);
    return r->effects > 0;
}

/* The pieces and the recipes; what is wrong is logged and the game's effects play */
static void read_pieces(void) {
    char dir[1024], path[1100];
    JsonInfo ji;
    Json *root, *list;
    Recipe *recipes;
    int i, k, x, y;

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
    s_tint = SDL_calloc(TINTS, sizeof *s_tint);
    if (s_piece == NULL || recipes == NULL || s_tint == NULL) {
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
    for (i = 2; i < TINTS; i++) {
        if (!read_colors(json_get(json_get(root, "palettes"), TINT_NAMES[i]), s_tint[i])) {
            json_free(root);
            return;
        }
    }
    list = json_get(root, "recipes");
    for (i = 0; i < json_len(list) && s_count < RECIPES; i++) {
        SDL_zero(recipes[s_count]);
        s_count += read_recipe(json_at(list, i), json_get(root, "palettes"), &recipes[s_count]);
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

/* Once, the first time one is asked for with the option on */
static void load(void) {
    static int s_tried;

    if (!s_tried) {
        s_tried = 1;
        perf_in("recipes");
        read_pieces();
        perf_out("recipes");
    }
}

/* Each vsync from the start (effects.c), behind the logos with the option on: the nine files are read and the runs' pictures made, one
   thing a vsync, where they were in the frame of a fight's first impacts, a hitch in the first fight of each run of the game. 1 once
   there is nothing left to do */
int native_recipe_warm(void) {
    int i;

    if (!g_effect_recipes) {
        return 1;
    }
    load();
    for (i = 0; s_count > 0 && i < RUNS; i++) {
        if (s_run[i].img == NULL) {
            s_run[i].img = SDL_CreateSurface(W, H, SDL_PIXELFORMAT_RGBA32);
            return 0;
        }
    }
    return 1;
}

static Uint32 s_rng;

static float rnd(void) {
    s_rng ^= s_rng << 13, s_rng ^= s_rng >> 17, s_rng ^= s_rng << 5;
    return (float)(s_rng >> 8) / 16777216.0f;
}

/* One piece at (cx, cy): SIZE its half side, TALL how much higher than wide, turned by ROT. Its grey, brighter by HEAT, picks the
   ramp's colour; what is darker than CUT isn't drawn, which is how it wears away, and HOLE opens it from the middle; ALPHA, 0 to 255 */
static void piece(Uint32 *px, int which, float cx, float cy, float size, float tall, float rot, float heat, float cut, float hole, const Uint32 *ramp, int alpha) {
    const float c = cosf(rot), s = sinf(rot), half = size * Z, scale = N * 65536.0f / (2 * half);
    const float rx = half * (fabsf(c) + tall * fabsf(s)), ry = half * (fabsf(s) + tall * fabsf(c)); /* the turned box's */
    const int x0 = SDL_max(0, (int)(cx * Z - rx)), x1 = SDL_min(W, (int)(cx * Z + rx) + 1), y0 = SDL_max(0, (int)(cy * Z - ry)), y1 = SDL_min(H, (int)(cy * Z + ry) + 1);
    const int dux = (int)(c * scale), dvx = (int)(-s * scale / tall), holed = (int)(SDL_max(hole, 0.0f) * 1.6f * 256);
    const Uint8 *grey = s_piece[which], *mid = s_piece[PIECES];
    Uint32 color[256]; /* by the grey left, 0 for what isn't drawn */
    int x, y, i;

    if (size < 0.5f) {
        return;
    }
    for (i = 0; i < 256; i++) {
        float q = (float)i / 255;

        color[i] = q > cut ? (ramp[SDL_clamp((int)((q - cut) / (1 - cut) * heat * 7), 0, 6)] & 0xFFFFFF) | (Uint32)alpha << 24 : 0;
    }
    for (y = y0; y < y1; y++) {
        const float dx = (float)x0 + 0.5f - cx * Z, dy = (float)y + 0.5f - cy * Z;
        Uint32 *to = px + y * W;
        unsigned u = (unsigned)(int)((dx * c + dy * s) * scale + N * 32768.0f), v = (unsigned)(int)((dy * c - dx * s) * scale / tall + N * 32768.0f); /* 16.16 texels */

        for (x = x0; x < x1; x++, u += (unsigned)dux, v += (unsigned)dvx) {
            int at, q;

            if (u >= N << 16 || v >= N << 16) {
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

/* A flame standing on (cx, base), WIDE its half width and TALL its height there: noise that rises through it (T, the picture), from RUN_U
   of the noise's own so no two are the same, broken the more the higher; WEAR takes it to pieces, 0 whole to 1 gone */
static void flame(Uint32 *px, float cx, float base, float wide, float tall, float t, float run_u, float heat, float wear, const Uint32 *ramp) {
    const Uint8 *noise = s_piece[NOISE];
    const int y0 = SDL_max(0, (int)((base - tall) * Z)), y1 = SDL_min(H, (int)(base * Z) + 1), off = (int)(run_u * N);
    const float texel = 34 / wide / Z, foot = 0.5f * wide / tall; /* the noise's features go with the flame's width */
    int x, y;

    if (wide < 1 || tall < 2 || wear >= 1) {
        return;
    }
    for (y = y0; y < y1; y++) {
        const float h = (base - (float)y / Z) / tall; /* 0 the ground, 1 the top */
        const float v = -h * tall * Z * texel * 0.62f - t * 5.5f;
        const float sway = ((float)noise[(((int)(v * 0.5f) & (N - 1)) * N) + off % N] / 255 - 0.5f) * wide * 1.1f * h;
        const float half = wide * (1 - 0.62f * h + 0.45f * expf(-h * 14)), rough = 0.75f + 1.5f * h + wear, lose = 0.75f * h + SDL_max(0.0f, h - 0.6f) * 3 + wear * (0.75f + 1.5f * h);
        const int x0 = SDL_max(0, (int)((cx + sway - half) * Z)), x1 = SDL_min(W, (int)((cx + sway + half) * Z) + 1);
        const int v1 = ((int)v & (N - 1)) * N, v2 = ((int)(v * 2.1f) + 40 & (N - 1)) * N;
        Uint32 *to = px + y * W;

        for (x = x0; x < x1; x++) {
            const float dx = ((float)x + 0.5f) / Z - cx - sway, a = fabsf(dx) / half;
            const int u = (int)(dx * Z * texel + 64) + off;
            const float n = (0.64f * (float)noise[v1 + (u & (N - 1))] + 0.36f * (float)noise[v2 + (u * 2 & (N - 1))]) / 255 - 0.5f;
            float q = 1.3f * (1 - a * a) + n * rough - lose;

            if (h < foot) { /* a round foot, on the ground seen from above */
                q -= SDL_max(0.0f, foot * (a * a + 0.25f + n) - h) * 14 / foot;
            }
            if (q > 0.16f) {
                to[x] = ramp[SDL_clamp((int)((q - 0.1f) * heat * (1 + 1.1f * wear) * 7), 0, 6)]; /* what is left stays alight */
            }
        }
    }
}

/* A ring of low flames on the ground round (cx, base), UP of 1 grown: its far half, then (NEAR) the one over what stands in it */
static void low_flames(Uint32 *px, float cx, float base, float big, float up, float t, float phase, float u, int near, const Uint32 *ramp) {
    int i;

    for (i = near ? 7 : 0; i < (near ? 15 : 7); i++) {
        const float s = (float)i / 7 - 1, side = (i & 1 ? 1 : -1) * sqrtf(1 - s * s), h = (float)(i * 4 % 15) / 15;

        flame(px, cx + (side * (9 + 10 * up) + 5 * sinf(phase * 40 + (float)i * 2.4f)) * big, base + (2 + 6 * s) * big, (5 + 4 * h) * big, (12 + 28 * h * h) * big * up, t, phase + h,
              0.72f, SDL_max(0.0f, u - 0.4f) * (1.1f + 0.5f * h), ramp);
    }
}

/* A pillar of fire from (cx, base) up, HALF wide to each side and REACH tall: past the picture's top it has no end; WEAR thins and breaks it.
   Two strands turn round it, behind it and before it */
static void pillar(Uint32 *px, float cx, float base, float half, float reach, float t, float phase, float heat, float wear, const Uint32 *ramp) {
    const Uint8 *noise = s_piece[NOISE];
    const int y0 = SDL_max(0, (int)((base - reach) * Z)), y1 = SDL_min(H, (int)(base * Z) + 1), off = (int)(phase * N);
    const float texel = 44 / half / Z;
    int x, y, i;

    if (half < 1 || wear >= 1) {
        return;
    }
    for (y = y0; y < y1; y++) {
        const float h = base - (float)y / Z, v = -h * Z * texel * 0.4f - t * 9;
        const Uint8 *n1 = noise + ((int)v & (N - 1)) * N, *n2 = noise + ((int)(v * 2.1f) + 40 & (N - 1)) * N;
        const float sway = ((float)noise[(((int)(v * 0.4f) & (N - 1)) * N) + off % N] / 255 - 0.5f) * half * 0.5f;
        const float wide = half * (1 - 0.45f * wear + 0.4f * expf(-h / half * 1.6f)) * 1.1f, tip = SDL_max(0.0f, 1 - (reach - h) / (half * 2.5f)), mid = (cx + sway) * Z;
        const float amp = 1.9f + wear, whole = 1.12f - amp * 0.5f - tip * 1.2f - wear * 1.3f, hot = heat * (1 + wear) * 7, foot = h < half * 0.5f ? 14 / half : 0;
        const int x0 = SDL_max(0, (int)(mid - wide * Z)), x1 = SDL_min(W, (int)(mid + wide * Z) + 1);
        Uint32 *to = px + y * W;
        float at[2], thick[2], front[2];

        for (i = 0; i < 2; i++) {
            const float bend = (float)noise[(((int)(h * 0.45f - t * 1.5f) + i * 61) & (N - 1)) * N + (off + 40) % N] / 255; /* tongues, not a rope */
            const float a = h * (0.06f + 0.012f * (float)i) * 14 / half + t * 0.55f + (float)i * 2.6f + phase * 6.28f + bend * 2.4f;
            const float left = (float)noise[(((int)(h * 0.7f - t * 2) + i * 50) & (N - 1)) * N + off % N] / 255 - 0.4f - wear * 0.6f - tip * 0.5f;

            front[i] = cosf(a);
            thick[i] = h < half * 0.4f || left <= 0 ? 0 : SDL_min(1.0f, left * 5) * (0.4f + 0.6f * fabsf(front[i])) * half * 0.17f; /* 0: a gap of it */
            at[i] = mid + sinf(a) * wide * (0.95f + 0.4f * bend) * Z;
            for (x = SDL_max(0, (int)(at[i] - thick[i] * Z)); thick[i] >= 0.3f && front[i] <= 0 && x < SDL_min(W, (int)(at[i] + thick[i] * Z) + 1); x++) {
                to[x] = ramp[2];
            }
        }
        for (x = x0; x < x1; x++) {
            const float dx = (float)x + 0.5f - mid, a = fabsf(dx) / (wide * Z);
            const int u = (int)(dx * texel + 64) + off;
            const float n = (float)(164 * n1[u & (N - 1)] + 92 * n2[u * 2 & (N - 1)]) * (1.0f / (256 * 255));
            float q = whole - 1.12f * a * a * a + n * amp;

            if (foot > 0) { /* round, on the ground seen from above */
                q -= SDL_max(0.0f, half * 0.5f * (a * a + n - 0.25f) - h) * foot;
            }
            if (q > 0.16f) {
                const int c = (int)((q - 0.1f) * hot);

                to[x] = ramp[c > 6 ? 6 : c];
            }
        }
        for (i = 0; i < 2; i++) {
            for (x = SDL_max(0, (int)(at[i] - thick[i] * Z)); thick[i] >= 0.3f && front[i] > 0 && x < SDL_min(W, (int)(at[i] + thick[i] * Z) + 1); x++) {
                to[x] = ramp[thick[i] > half * 0.08f ? 5 : 3];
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
    const Stage *st = &run->r->stage[run->stage];
    const int good = run->edge > 0, bad = run->edge < 0;
    const Uint32 *ramp = run->r->ramp[good ? ADVANTAGE : bad ? DISADVANTAGE : NORMAL], *smoke = run->r->ramp[SMOKE];
    const float k = st->size * run->size * (good ? 1.12f : bad ? 0.82f : 1), spread = run->size * (bad ? 0.8f : 1), cx = W / 2 / Z, cy = H / 2 / Z;
    const float end = STEPS * (bad ? 0.8f : 1), life = bad ? 11 : 13;
    struct {
        float x, y, size, at;
    } b[BURSTS];
    float t = (float)f, u, wear;
    Uint32 *px = run->img->pixels;
    int i, n = st->bursts;

    memset(px, 0, W * H * 4);
    s_rng = run->seed;
    if (run->critical) { /* it stands still a moment, then catches up: over when it always was */
        t = f < 6 ? (float)SDL_min(f, 3) : 3 + (float)(f - 5) * (STEPS - 3) / (STEPS - 5);
    }
    for (i = 0; i < n; i++) { /* no two attacks alike: the sides and the order change, the first one stays near the middle */
        const int at = i == 0 ? 0 : 1 + (i - 1 + (int)(run->seed >> 18 & 7)) % (n - 1);

        b[i].x = cx + st->at[at][0] * (run->seed & 0x10000 ? -spread : spread) + rnd() * 16 - 8;
        b[i].y = cy + st->at[at][1] * (run->seed & 0x20000 ? -spread : spread) + rnd() * 12 - 6;
        b[i].size = 0.8f + 0.2f * rnd();
        b[i].at = 4 + (float)i * (end - life - 6) / (float)SDL_max(1, n - 1);
    }
    for (i = 0; i < st->smoke + (bad ? 4 : 0); i++) {
        float turn = rnd() * 6.28f, s = b[i % n].at + 7;

        u = (t - s) / (end - s + 3);
        if (u > 0 && u < 1) {
            piece(px, PUFF + i % 4, b[i % n].x, b[i % n].y - u * 22 * k, (10 + 12 * u) * k, 1, turn, 0.6f, 0.22f + 0.6f * u, 0.5f * u, smoke, 112);
        }
    }
    u = (t - 3) / (end - 7);
    if (good && run->r->column > 0 && u > 0 && u < 1) { /* the column, from the ground up behind the bursts */
        const float big = k * run->r->column, up = 1 - powf(1 - SDL_min(1.0f, u * 3.4f), 3), phase = (float)(run->seed >> 24) / 256;
        const float base = cy + SDL_clamp(run->ground, 24.0f, H / 2 / Z - 12.0f * big);
        const float tall = SDL_min(base, base - cy + SDL_max(62 * big, run->above + 50 * big)); /* to a target that flies */

        wear = SDL_max(0.0f, u - 0.55f) * 2.2f;
        low_flames(px, cx, base, big, up, t, phase, u, 0, ramp);
        flame(px, cx - 10 * big, base + 3 * big, 13 * big, tall * 0.62f * up, t, phase + 0.37f, 0.66f, 0.08f + wear, ramp);
        flame(px, cx + 11 * big, base + 4 * big, 12 * big, tall * 0.5f * up, t, phase + 0.71f, 0.66f, 0.08f + wear, ramp);
        flame(px, cx, base + 6 * big, 19 * big, tall * up, t, phase, 0.7f, wear, ramp);
        low_flames(px, cx, base, big, up, t, phase, u, 1, ramp);
    }
    for (i = 0; !bad && i < st->flames; i++) {
        float s = b[i % n].at + 2 + rnd() * 2, h = rnd(), side = (float)(i / n + i % 2) * 1.2f - 0.6f, phase = rnd();

        u = (t - s) / 12;
        if (u > 0 && u < 1) {
            flame(px, b[i % n].x + side * 14 * k, b[i % n].y + (12 - 14 * u) * k, (7 + 3 * h) * k, (30 + 16 * h) * k * SDL_min(1.0f, 0.4f + u * 2), t, phase, 0.9f, SDL_max(0.0f, u - 0.35f) * 1.1f, ramp);
        }
    }
    for (i = 0; i < n; i++) {
        u = (t - b[i].at) / life;
        if (u >= 0 && u < 1) {
            piece(px, PUFF + i % 4, b[i].x, b[i].y - u * 3, 24 * k * b[i].size * (0.42f + 0.58f * SDL_min(1.0f, u * 3.2f)) * (1 + 0.12f * u), 1, (float)i * 1.7f,
                  u < 0.3f ? 0.8f + 1.1f * u : 1.13f - 0.75f * (u - 0.3f), 0.1f + 0.75f * SDL_max(0.0f, u - 0.35f), SDL_max(0.0f, u - 0.28f) * 1.3f, ramp, 255);
        }
    }
    for (i = 0; i < st->rings; i++) {
        u = (t - 7 - (float)i * 5) / 11; /* as the hit's own opens */
        if (u > 0 && u < 1) {
            piece(px, RING, cx, cy + 4 * k, (14 + 46 * powf(u, 0.7f)) * k, 0.62f, 0, 0.8f - 0.2f * u, 0.12f + 0.75f * u, 0, ramp, 255);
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
        for (i = 0; i < 7 + (int)(4.7f * k); i++) {
            float a = (float)i * 2.399f + 0.4f, v = (3.2f + 2.6f * rnd()) * (0.65f + 0.3f * k), size = (3.4f + 3 * rnd()) * (0.7f + 0.27f * k), q = (float)f - 6;

            if (q > 0 && q < 17) {
                piece(px, SHARD, cx + cosf(a) * v * q, cy + sinf(a) * v * q * 0.8f + 0.11f * q * q, size * (1 - q / 26), 1.7f, a + q * 0.5f, 1.1f - 0.04f * q, 0.05f, 0, ramp, 255);
            }
        }
    }
}

/* The pillars' picture number F: the first on the target, the rest to its sides one after the other ("layout": how far aside and how much
   further back, "bursts" how many), from the ground to past the top of the screen; white only as each one breaks out */
static void paint_pillar(Run *run, int f) {
    const Stage *st = &run->r->stage[run->stage];
    const int good = run->edge > 0, bad = run->edge < 0, n = bad ? (st->bursts + 1) / 2 : st->bursts;
    const Uint32 *ramp = run->r->ramp[good ? ADVANTAGE : bad ? DISADVANTAGE : NORMAL], *smoke = run->r->ramp[SMOKE];
    const float k = st->size * run->size * (good ? 1.15f : bad ? 0.75f : 1) * (run->critical ? 1.15f : 1), cx = W / 2 / Z, cy = H / 2 / Z;
    const float end = STEPS * (bad ? 0.8f : 1), flip = run->seed & 0x10000 ? -1 : 1, aside = run->row ? ((run->seed & 0x20000) ? 30.0f : -30.0f) : 0;
    float t = (float)f, base;
    Uint32 *px = run->img->pixels;
    int i;

    memset(px, 0, W * H * 4);
    s_rng = run->seed;
    if (run->critical) {
        t = f < 7 ? (float)SDL_min(f, 4) : 4 + (float)(f - 6) * (STEPS - 4) / (STEPS - 6);
    }
    base = cy + SDL_clamp(run->ground, 24.0f, H / 2 / Z - 10.0f * k);
    for (i = n - 1; i >= 0; i--) { /* the first over the others */
        const float s = 1 + (float)i * (end * 0.45f) / (float)SDL_max(n - 1, 1), q = t - s, u = q / (end - s - (float)(n - 1 - i) * 1.2f), phase = rnd(), size = i == 0 ? k : 0.78f * k;
        const float x = cx + aside + (st->at[i][0] + rnd() * 12 - 6) * flip, y = base + st->at[i][1] + 2 * k;
        const float wear = SDL_max(0.0f, u - 0.72f) * 3.2f, up = SDL_min(1.0f, q / 4);

        if (q <= 0 || u >= 1) {
            continue;
        }
        low_flames(px, x, y, size * (good ? 0.95f : 0.7f), up, t, phase, u, 0, ramp);
        pillar(px, x, y + 3 * size, 15 * size * (0.55f + 0.45f * SDL_min(1.0f, q / 5)), (float)H / Z * 1.25f * up, t, phase, q < 5 ? 1.5f - 0.18f * q : 0.6f, wear, ramp);
        low_flames(px, x, y, size * (good ? 0.95f : 0.7f), up, t, phase, u, 1, ramp);
    }
    for (i = 0; i < st->smoke; i++) {
        const float turn = rnd() * 6.28f, x = cx + aside + (rnd() * 2 - 1) * 34 * k, u = (t - end * 0.5f - rnd() * 5) / (end * 0.5f);

        if (u > 0 && u < 1) {
            piece(px, PUFF + i % 4, x, base - (14 + 40 * u) * k, (9 + 11 * u) * k, 1, turn, 0.6f, 0.22f + 0.6f * u, 0.5f * u, smoke, 112);
        }
    }
    for (i = 0; i < st->sparks * (good ? 2 : 1); i++) { /* carried up with it */
        const float x = cx + aside + (rnd() * 2 - 1) * 30 * k, v = 3 + 4 * rnd(), s = 2 + rnd() * end * 0.6f, last = 10 + rnd() * 8, q = t - s, way = rnd() * 6.28f;

        if (q > 0 && q < last) {
            dot(px, (int)((x + 5 * sinf(q * 0.5f + way)) * Z), (int)((base - (bad ? 0.5f : 1) * v * q) * Z), i % 3 == 0 ? 3 : 2, ramp[q < last * 0.5f ? 5 : 3]);
        }
    }
    if (run->critical) {
        for (i = 0; i < 8 + (int)(4 * k); i++) {
            const float a = (float)i * 2.399f + 0.4f, v = (3.4f + 2.8f * rnd()) * (0.6f + 0.4f * k), size = (3.6f + 3 * rnd()) * k, q = (float)f - 7;

            if (q > 2 && q < 18) {
                piece(px, SHARD, cx + aside + cosf(a) * v * q, cy + sinf(a) * v * q * 0.8f + 0.1f * q * q, size * (1 - q / 26), 1.7f, a + q * 0.5f, 1.1f - 0.04f * q, 0.05f, 0, ramp, 255);
            }
        }
    }
}

/* A spike along ANG from R0 to R1 of (cx, cy), WIDE its half width near its root */
static void spike(Uint32 *px, float cx, float cy, float ang, float r0, float r1, float wide, float heat, const Uint32 *ramp) {
    const float c = cosf(ang), s = sinf(ang), len = (r1 - r0) * Z, w = wide * Z;
    const float ax = (cx + c * r0) * Z, ay = (cy + s * r0) * Z, bx = (cx + c * r1) * Z, by = (cy + s * r1) * Z;
    const int x0 = SDL_max(0, (int)(SDL_min(ax, bx) - w)), x1 = SDL_min(W, (int)(SDL_max(ax, bx) + w) + 1);
    const int y0 = SDL_max(0, (int)(SDL_min(ay, by) - w)), y1 = SDL_min(H, (int)(SDL_max(ay, by) + w) + 1);
    int x, y;

    if (len < Z || wide < 0.2f) {
        return;
    }
    for (y = y0; y < y1; y++) {
        for (x = x0; x < x1; x++) {
            const float dx = (float)x + 0.5f - ax, dy = (float)y + 0.5f - ay, u = (dx * c + dy * s) / len, v = fabsf(dy * c - dx * s);
            float half;

            if (u < 0 || u > 1) {
                continue;
            }
            half = SDL_max(w * (u < 0.22f ? u / 0.22f : (1 - u) / 0.78f), u < 0.9f ? 0.5f : 0);
            if (v <= half) {
                px[y * W + x] = ramp[SDL_clamp((int)(((1 - v / (half + 0.5f)) * heat + 0.25f * (1 - u)) * 7), 1, 6)];
            }
        }
    }
}

/* A wave at R of (cx, cy), of torn teeth about TALL long: the noise round it says how long each is, how far out, and where it is broken;
   WEAR leaves fewer */
static void wave(Uint32 *px, float cx, float cy, float r, float tall, float wear, float turn, float heat, const Uint32 *ramp) {
    const Uint8 *noise = s_piece[NOISE];
    const int n = SDL_clamp((int)(r * 0.62f), 16, 44), row = (int)(turn * 37) & (N - 1);
    int i;

    for (i = 0; i < n; i++) {
        const float a = ((float)i + 1.1f * ((float)noise[((row + 9) & (N - 1)) * N + (i * 37 & (N - 1))] / 127.5f - 1)) * 6.2832f / (float)n + turn;
        const float seg = (float)noise[row * N + i * N / n] / 255, fine = (float)noise[((row + 31) & (N - 1)) * N + (i * 53 & (N - 1))] / 255;
        const float l = SDL_min((seg - 0.3f - wear * 0.75f) * 2.4f * (0.1f + 1.9f * fine * fine), 1.25f), root = r * (0.93f + 0.16f * seg) - tall * 0.35f * l;

        if (l > 0.06f) {
            spike(px, cx, cy, a, root, root + tall * l, SDL_max(1.0f, r * 4.6f / (float)n * (1 - 0.75f * wear)), heat, ramp);
        }
    }
}

/* The hit's picture number F: a white core, rays with the original's cross of long ones, a torn wave, sparks. The advantage comes in twice
   (a second flash and wave, in its colours), the disadvantage is dull and its sparks fall and bounce */
static void paint_hit(Run *run, int f) {
    static const float CROSS[4] = {0.56f, 2.58f, 3.70f, 5.72f};
    const Stage *st = &run->r->stage[run->stage];
    const int good = run->edge > 0, bad = run->edge < 0, crit = run->critical;
    const Uint32(*own)[7] = run->ramp;
    const Uint32 *ramp = own[bad ? DISADVANTAGE : good && run->tinted ? ADVANTAGE : NORMAL];
    const Uint32 *accent = run->tinted || bad ? ramp : own[good ? ADVANTAGE : ACCENT];
    const float k = SDL_max(st->size * run->size * (run->under ? 0.82f : 1) * (good ? 1.18f : bad ? 0.88f : 1) * (crit ? 1.2f : 1), 0.5f);
    const float cx = W / 2 / Z, cy = H / 2 / Z;
    const int rays = (bad ? st->rays / 2 : st->rays + (good ? 3 : 0) + (crit ? 4 : 0)), waves = st->waves + (crit != 0) + good;
    Uint32 *px = run->img->pixels;
    float t = (float)f, turn, u, e;
    int i;

    memset(px, 0, W * H * 4);
    s_rng = run->seed;
    if (crit) { /* it grows, and stands still a moment */
        t = f < 9 ? SDL_min((float)f * 1.6f, 6.0f) : 6 + (float)(f - 8) * 25 / 23;
    }
    turn = rnd() * 6.28f;
    for (i = 0; !run->under && i < st->smoke + (bad ? 3 : 0); i++) {
        float a = turn + (float)i * 6.28f / (float)(st->smoke + (bad ? 3 : 0));

        u = (t - (bad ? 3 : 7)) / 24;
        if (u > 0 && u < 1) {
            piece(px, PUFF + i % 4, cx + cosf(a) * (24 + 30 * u) * k, cy + sinf(a) * (20 + 22 * u) * k - 8 * u, (9 + 9 * u) * k, 1, a, 0.6f, 0.25f + 0.6f * u, 0.5f * u, run->r->ramp[SMOKE], 112);
        }
    }
    for (i = 0; i < waves; i++) {
        const int second = good && i == waves - 1; /* late and as wide as the first */
        const float less = second ? 0 : (float)i;

        u = (t - 1 - (second ? 8 : (float)i * 4)) / (bad ? 14 : 21);
        if (u > 0 && u < 1) {
            e = 1 - powf(1 - u, 2.4f);
            wave(px, cx, cy, (10 + 58 * e) * k * (1 - 0.3f * less), (27 - 6 * u) * k * (1 - 0.25f * less), u * 0.8f, turn + (float)i * 0.9f, 1.25f - 0.75f * u, second || i & 1 ? accent : ramp);
        }
    }
    for (i = 0; i < rays + 4; i++) {
        const int cross = i >= rays; /* over the others */
        const float a = cross ? CROSS[i - rays] + 0.16f * rnd() - 0.08f : turn + ((float)i + 0.6f * rnd() - 0.3f) * 6.2832f / (float)SDL_max(rays, 1);
        const float l = cross ? 1.2f + 0.2f * rnd() : 0.42f + 0.36f * rnd();

        u = t / (cross ? 17 : 12 + 6 * rnd());
        if (u < 1) {
            float out;

            u = 0.22f + 0.78f * u;
            e = 1 - powf(1 - u, 3);
            out = SDL_max(0.0f, u - 0.3f) / 0.7f;
            spike(px, cx, cy, a, (62 * l * out * out * 0.95f + 1.5f) * k, 72 * l * e * k, (cross ? 4.0f : 5.6f) * k * (1 - 0.7f * u), 1.15f - 0.7f * u, cross ? accent : ramp);
        }
    }
    for (i = 0; i < 1 + good; i++) { /* the core, and the advantage's second */
        const float s = i == 0 ? t : t - 8, size = k * (i == 0 ? 1 : 0.8f) * (s < 2 ? 0.65f + 0.175f * s : 1 - 0.8f * (s / 9) * (s / 9));

        if (s >= 0 && s < 9) {
            if (!bad) {
                piece(px, STAR, cx, cy, (crit ? 64 : 44) * size, 1, crit ? 0 : 0.35f, 1.7f, 0.08f, 0, i == 0 ? ramp : accent, 255);
            }
            if (crit) {
                piece(px, STAR, cx, cy, 34 * size, 1, 0.785f, 1.7f, 0.08f, 0, accent, 255);
            }
            piece(px, PUFF + 1, cx, cy, (bad ? 20 : 17) * size, 1, turn, bad ? 1.3f : 2.2f, 0.15f, 0, i == 0 ? ramp : accent, 255);
        }
    }
    for (i = 0; i < st->sparks * (crit ? 3 : 2) / 2; i++) {
        const float a = rnd() * 6.28f, v = (2.6f + 3.4f * rnd()) * (0.55f + 0.4f * k), last = 10 + rnd() * 12, q = t - 1 - rnd() * 2;

        if (q > 0 && q < last) {
            const float r = 6 * k + v * last * 0.45f * (1 - powf(1 - q / last, 2.2f)), x = cx + cosf(a) * r;

            if (bad) {
                dot(px, (int)(x * Z), (int)((cy + 14 * k + 8 - fabsf(sinf(q * 0.45f)) * 14 * expf(-q / 8) + fabsf(sinf(a)) * 5) * Z), q < last * 0.5f ? 3 : 2, ramp[q < last * 0.5f ? 5 : 3]);
            } else {
                spike(px, x, cy + sinf(a) * r * 0.92f + 0.03f * q * q, a, 0, (5 + 4 * k) * (1 - q / last) + 1, 0.9f * (0.6f + 0.4f * k), 1.3f - 0.6f * q / last, i % 3 ? ramp : accent);
            }
        }
    }
    for (i = 0; crit && i < 8 + (int)(4 * k); i++) {
        const float a = (float)i * 2.399f + turn, v = (3.4f + 2.8f * rnd()) * (0.5f + 0.45f * k), size = (3.2f + 2.6f * rnd()) * k, q = t - 7;

        if (q > 0 && q < 19) {
            piece(px, SHARD, cx + cosf(a) * v * q, cy + sinf(a) * v * q * 0.85f + 0.09f * q * q, size * (1 - q / 24), 1.8f, a + q * 0.45f, 1.5f - 0.04f * q, 0.05f, 0, i & 1 ? accent : ramp, 255);
        }
    }
}

#include "fxelements.h"

/* The recipe of EFFECT and, in *AT, which of its effects it is; NULL: none. A technique of ELEMENT may have its own in its place */
static Recipe *find(int effect, int element, int *at) {
    int i, k;

    for (i = 0; i < s_count && element > 0 && effect > 0; i++) {
        for (k = 0; s_recipes[i].element == element && k < INSTEAD; k++) {
            if (s_recipes[i].instead[k] == effect) {
                *at = 0;
                return &s_recipes[i];
            }
        }
    }
    for (i = 0; i < s_count && effect >= 0; i++) {
        for (k = 0; k < s_recipes[i].effects; k++) {
            if (s_recipes[i].effect[k].id == effect) {
                *at = k;
                return &s_recipes[i];
            }
        }
    }
    return NULL;
}

int native_effect_recipe(int effect, int with, int element, int fighter, int critical, int edge, int *ticks) {
    Run *run = &s_run[s_next];
    Recipe *r, *beside;
    int k, other, row, level;

    if (!g_effect_recipes) {
        return -1;
    }
    load();
    level = fighter > 0 && fighter < LEVELS ? s_level[fighter] : 0;
    element = element > 1 && element < TINTS ? element : 0;
    if ((r = find(effect, element, &k)) == NULL || (run->img == NULL && (run->img = SDL_CreateSurface(W, H, SDL_PIXELFORMAT_RGBA32)) == NULL)) {
        return -1;
    }
    row = r->kind < POISON && r->last != 0 && native_frame() - r->last < 40; /* hits in a row: smaller, not one blot */
    r->last = native_frame();
    run->r = r;
    run->stage = level != 0 ? level : r->effect[k].stage;
    run->critical = critical != 0, run->edge = edge;
    run->size = r->effect[k].size * (row ? 0.8f : 1);
    run->ticks = r->kind == HIT ? r->stage[run->stage].ticks * (row ? 2 : 3) / 3 : r->effect[k].ticks; /* and shorter: the next is 20 ticks away */
    run->ground = 43 * r->stage[run->stage].size, run->above = 0, run->row = row;
    run->under = r->kind == HIT && with > 0 && with != effect;
    beside = run->under ? find(with, element, &other) : NULL;
    run->tinted = beside != NULL || (element != 0 && (r->tinted || r->kind == HIT));
    run->ramp = (const Uint32(*)[7])(beside != NULL ? beside->ramp : run->tinted ? s_tint[element] : r->ramp);
    run->look = r->effect[k].look, run->x = r->effect[k].x, run->y = r->effect[k].y;
    run->seed = run->seed * 1664525 + 1013904223u + (Uint32)s_next * 7919;
    run->seed ^= native_frame() * 2654435761u; /* not the same ones each time the game is opened */
    run->seed += run->seed == 0;
    run->step = -1;
    memset(run->glow, 0, sizeof run->glow);
    *ticks = run->ticks;
    s_next = (s_next + 1) % RUNS;
    return FIRST_RUN + (int)(run - s_run);
}

void native_effect_ground(int set, int below, int above) {
    if (set >= FIRST_RUN && set < FIRST_RUN + RUNS) {
        s_run[set & (RUNS - 1)].ground = (float)below, s_run[set & (RUNS - 1)].above = (float)SDL_max(above, 0);
    }
}

/* The game's own models of an attack that isn't its user's alone, by effect model: the wave of a plain attack from afar (39) and the ball of the
   magic (201 to 226), which are always turquoise and pink. With the option on they are of ELEMENT (TechData.element), brighter with the
   advantage and dull against it, and as large as FIGHTER's stage: *SCALE, 0x1000 the file's size. Returns the tint, 0 none */
int native_effect_tint(int model, int element, int fighter, int edge, int *scale) {
    static const int SCALE[5] = {0x1000, 0xE00, 0x1000, 0x1300, 0x1600};

    if (!g_effect_recipes || (model != 39 && (model < 201 || model > 226))) {
        return 0;
    }
    load();
    *scale = SCALE[fighter > 0 && fighter < LEVELS ? s_level[fighter] : 0];
    return s_count > 0 && element > 1 && element < TINTS ? element * 4 + (edge > 0 ? ADVANTAGE : edge < 0 ? DISADVANTAGE : NORMAL) : 0;
}

/* N colours of such a model's texture, as VRAM has them, in TINT's: how bright one is says which; the see-through and the bit that blends stay */
void native_effect_tint_colors(int tint, unsigned short *colors, int n) {
    const Uint32 *ramp = s_tint != NULL && tint >= 8 && tint < TINTS * 4 ? s_tint[tint / 4][tint % 4] : NULL;
    int i;

    for (i = 0; ramp != NULL && i < n; i++) {
        const int r = colors[i] & 31, g = colors[i] >> 5 & 31, b = colors[i] >> 10 & 31;
        const float at = (float)SDL_max(r, SDL_max(g, b)) * 0.55f / 31 * 6 + (float)(r + g + b) * 0.45f / 93 * 6;
        const int k = SDL_min((int)at, 5);
        const Uint32 c = blend(ramp[k], ramp[k + 1], at - (float)k);
        const float dim = SDL_min(at / 1.5f, 1.0f); /* the ramp's darkest isn't black, and the texture's edges are */

        if ((colors[i] & 0x7FFF) != 0) {
            const int v = (int)((float)(c & 255) * dim) >> 3 | (int)((float)(c >> 8 & 255) * dim) >> 3 << 5 | (int)((float)(c >> 16 & 255) * dim) >> 3 << 10;

            colors[i] = (unsigned short)((colors[i] & 0x8000) | (v != 0 ? v : 1));
        }
    }
}

/* Effects.c's native_effect_glow for a run: the picture's shown last */
int native_recipe_glow(int set, float out[6]) {
    const Run *run = &s_run[set & (RUNS - 1)];
    int i;

    if (set < FIRST_RUN || set >= FIRST_RUN + RUNS || run->r == NULL || run->glow[5] <= 0) {
        return 0;
    }
    for (i = 0; i < 3; i++) {
        out[i] = run->glow[i] * GLOWS[run->r->kind];
    }
    out[3] = run->x + (run->glow[3] - 0.5f) * W / Z, out[4] = run->y + (run->glow[4] - 0.5f) * H / Z, out[5] = run->glow[5] * H / Z;
    return 1;
}

/* Effects.c's native_effect_draw for a set that is a run: 0 for any other */
int native_recipe_draw(int set, int tick, float x, float y, float xs, int cx1, int cy1, int cx2, int cy2) {
    static unsigned s_painted[2]; /* the frame, and how many pictures in it */
    Run *run = &s_run[set & (RUNS - 1)];
    int step;

    if (set < FIRST_RUN) {
        return 0;
    }
    if (set >= FIRST_RUN + RUNS || run->img == NULL) {
        return 1;
    }
    step = SDL_clamp((tick & ~1) * STEPS / run->ticks, 0, STEPS - 1); /* 30 pictures a second */
    if (s_painted[0] != native_frame()) {
        s_painted[0] = native_frame(), s_painted[1] = 0;
    }
    if (step != run->step && (run->step < 0 || s_painted[1] < 2)) { /* two in a frame: hits in a row would all fall in the same one */
        s_painted[1]++;
        (run->r->kind == HIT ? paint_hit : run->r->kind == PILLAR ? paint_pillar : run->r->kind == FIRE ? paint : paint_element)(run, step);
        run->step = step;
        if (g_attack_lights && GLOWS[run->r->kind] > 0) {
            lamp_picture(run->img, run->glow);
        }
        if (!gfx_image_update(run->img, &run->tex)) {
            run->step = -1;
            return 1;
        }
    }
    x += run->x * xs, y += run->y;
    gfx_image(run->img, &run->tex, x - W / 2 / Z * xs, y - H / 2 / Z, x + W / 2 / Z * xs, y + H / 2 / Z, 0, cx1, cy1, cx2, cy2);
    return 1;
}

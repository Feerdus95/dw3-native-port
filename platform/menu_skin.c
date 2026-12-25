#include "menu_skin.h"
#include "platform.h"
#include "ui_game.h"
#include "ui_int.h"
#include <stdlib.h>
#include <string.h>

/* The game's panel colours (the Digilog's COLOR_*) */
#define FILL 0x00, 0x00, 0x21
#define BORDER 0x6B, 0x6B, 0xD6
#define RULE 0x32, 0x32, 0x8B
#define CHOSEN 0x14, 0x3B, 0x65
#define MARK 0x34, 0xC5, 0xF4
#define CUT 3

static int redrawn(void);

static void color(SDL_Renderer *r, Uint8 red, Uint8 green, Uint8 blue) {
    SDL_SetRenderDrawColor(r, red, green, blue, 255);
}

/* The panel's shape, filled up to its cut corner's diagonal and no further, offset by d */
static void shape(SDL_Renderer *r, const SDL_FRect *box, float d, SDL_FColor c) {
    float x = box->x + d, y = box->y + d, x1 = x + box->w, y1 = y + box->h;
    SDL_Vertex v[5] = {{{x, y}, c, {0, 0}}, {{x1, y}, c, {0, 0}}, {{x1, y1}, c, {0, 0}},
                       {{x + CUT + 0.5f, y1}, c, {0, 0}}, {{x, y1 - CUT - 0.5f}, c, {0, 0}}};
    int idx[9] = {0, 1, 2, 0, 2, 3, 0, 3, 4};

    SDL_RenderGeometry(r, NULL, v, 5, idx, 9);
}

void skin_panel(SDL_Renderer *r, const SDL_FRect *box) {
    float right = box->x + box->w - 1, bottom = box->y + box->h - 1;

    if (redrawn()) { /* a cyan edge, a dark one inside it, navy */
        color(r, 0x00, 0xC5, 0xFF);
        SDL_RenderFillRect(r, box);
        color(r, 0x00, 0x00, 0x29);
        SDL_RenderFillRect(r, &(SDL_FRect){box->x + 1, box->y + 1, box->w - 2, box->h - 2});
        color(r, 0x0C, 0x0C, 0x58);
        SDL_RenderFillRect(r, &(SDL_FRect){box->x + 2, box->y + 2, box->w - 4, box->h - 4});
        return;
    }

    shape(r, box, 0, (SDL_FColor){0x00 / 255.0f, 0x00 / 255.0f, 0x21 / 255.0f, 1}); /* FILL */
    color(r, BORDER);
    SDL_RenderLine(r, box->x, box->y, right, box->y);
    SDL_RenderLine(r, right, box->y, right, bottom);
    SDL_RenderLine(r, right, bottom, box->x + CUT, bottom);
    SDL_RenderLine(r, box->x + CUT, bottom, box->x, bottom - CUT);
    SDL_RenderLine(r, box->x, bottom - CUT, box->x, box->y);
}

void skin_panel_shadow(SDL_Renderer *r, const SDL_FRect *box) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    shape(r, box, 2, (SDL_FColor){0, 0, 8 / 255.0f, 1}); /* the field menu's: 2 px, opaque */
    skin_panel(r, box);
}

/* The classic-edit interface's look (its tokens.json), else the game's own */
static int redrawn(void) {
    return SDL_strcmp(g_ui_theme, "classic-edit") == 0;
}

void skin_rule(SDL_Renderer *r, float x0, float x1, float y) {
    if (redrawn()) {
        color(r, 0x2A, 0x3C, 0xB8);
    } else {
        color(r, RULE);
    }
    SDL_RenderFillRect(r, &(SDL_FRect){x0, y, x1 - x0, 1});
}

void skin_vrule(SDL_Renderer *r, float x, float y0, float y1) {
    if (redrawn()) {
        color(r, 0x2A, 0x3C, 0xB8);
    } else {
        color(r, RULE);
    }
    SDL_RenderFillRect(r, &(SDL_FRect){x, y0, 1, y1 - y0});
}

void skin_row(SDL_Renderer *r, const SDL_FRect *bar) {
    SDL_FRect mark = {bar->x, bar->y, 2, bar->h};

    if (redrawn()) { /* a blue bar going darker down, with a cyan rim */
        int i;

        for (i = 0; i < (int)bar->h; i++) {
            float t = i / bar->h;

            color(r, (Uint8)(0x20 - 0x20 * t), (Uint8)(0x30 - 0x28 * t), (Uint8)(0xD0 - 0x24 * t));
            SDL_RenderFillRect(r, &(SDL_FRect){bar->x, bar->y + i, bar->w, 1});
        }
        color(r, 0x00, 0xC5, 0xFF);
        SDL_RenderRect(r, bar);
        return;
    }
    color(r, CHOSEN);
    SDL_RenderFillRect(r, bar);
    color(r, MARK);
    SDL_RenderFillRect(r, &mark);
}

void skin_thumb(SDL_Renderer *r, const SDL_FRect *thumb) {
    color(r, 255, 255, 255);
    SDL_RenderFillRect(r, thumb);
}

void skin_ink(SDL_Renderer *r, int which) {
    switch (which) {
    case INK_DIM: color(r, 0x8A, 0x8A, 0xB8); break;
    case INK_HEAD:
        if (redrawn()) {
            color(r, 0xFF, 0xB0, 0x2E);
        } else {
            color(r, 0x8C, 0x8C, 0xF0);
        }
        break;
    case INK_VALUE: color(r, 0x91, 0xDB, 0xB6); break; /* the Digilog's "done" green */
    case INK_NOTE: color(r, 0x34, 0xC5, 0xF4); break;
    case INK_OFF: color(r, 0x70, 0x70, 0x80); break;
    case INK_CHANGED: color(r, 0xFF, 0xD8, 0x4A); break;
    case INK_TEXT2: color(r, 0xBD, 0xD8, 0xFF); break;
    default: color(r, 255, 255, 255); break;
    }
}

/* The game's font (FONT_STYLES[3], 9 px lines), drawn from the glyph sheets the game
   loaded into VRAM (loadFont: pages at x 0x140 + 64 * page, y 0; the glyph's 4-bit
   colours through its palette at x 0x140 + clutX, y clutY). A string becomes a white
   texture, tinted by the ink and kept; the debug font stands in until the sheets are there. */
extern uint8_t FONT_GLYPHS_3[]; /* Glyph, 11 bytes: page, u, v, clutX, clutY, w, h, dx, dy, advance */
typedef struct GlyphMap {
    uint16_t code;
    uint8_t index, pad;
} GlyphMap;
extern GlyphMap FONT_GLYPH_MAP[];
extern GlyphMap FONT_ICON_MAP[];
extern uint8_t FONT_ICONS_3[];
extern uint8_t FONT_GLYPHS_1[]; /* FONT_STYLES[1], 14 px lines: the field menu's rows (skin_font) */
extern uint8_t FONT_ICONS_1[];
static int s_big;

void skin_font(int big) {
    s_big = big;
}

#define FONT_X 0x140
#define GLYPH_SIZE 11
#define PAD_TOP 4 /* room over the line for a glyph's dy */
#define LINE_H 20
#define SPACE 4

/* The Shift-JIS code of an ASCII character, as the font maps it: wide letters and digits, the
   punctuation of the first block */
static unsigned sjis(int c) {
    static const struct {
        char c;
        unsigned short code;
    } PUNCT[] = {{' ', 0x8140}, {',', 0x8143}, {'.', 0x8144}, {':', 0x8146}, {'?', 0x8148}, {'!', 0x8149}, {'\'', 0x8166},
                 {'(', 0x8169}, {')', 0x816A}, {'+', 0x817B}, {'-', 0x817C}, {'/', 0x815E}, {'%', 0x8193}, {'<', 0x8183}, {'>', 0x8184}};
    unsigned i;

    if (c >= '0' && c <= '9') {
        return 0x824F + c - '0';
    }
    if (c >= 'A' && c <= 'Z') {
        return 0x8260 + c - 'A';
    }
    if (c >= 'a' && c <= 'z') {
        return 0x8281 + c - 'a';
    }
    for (i = 0; i < SDL_arraysize(PUNCT); i++) {
        if (PUNCT[i].c == c) {
            return PUNCT[i].code;
        }
    }
    return 0;
}

/* The glyph of a character, or NULL (a space or nothing the font has): letters and digits are in the
   glyph map (an index counts its 4 control codes), the punctuation in the icon map (1 control code) */
static const uint8_t *glyph_of(int c) {
    unsigned code = sjis(c);
    int j;

    for (j = 4; code != 0 && FONT_GLYPH_MAP[j].code != 0xFFFF && j < 1000; j++) {
        if (FONT_GLYPH_MAP[j].code == code) {
            const uint8_t *gl = (s_big ? FONT_GLYPHS_1 : FONT_GLYPHS_3) + (FONT_GLYPH_MAP[j].index - 4) * GLYPH_SIZE;

            return gl[0] == 0xFF ? NULL : gl;
        }
    }
    for (j = 1; code != 0 && FONT_ICON_MAP[j].code != 0xFFFF && j < 1000; j++) {
        if (FONT_ICON_MAP[j].code == code) {
            const uint8_t *gl = (s_big ? FONT_ICONS_1 : FONT_ICONS_3) + (FONT_ICON_MAP[j].index - 1) * GLYPH_SIZE;

            return gl[0] == 0xFF ? NULL : gl;
        }
    }
    return NULL;
}

/* The font's file (FILE_FONT, EU), read from the disc into a copy of its own: the menu does not wait
   for the game's loadFont, which runs after the language selector. Same layout as the game's VRAM. */
#define FILE_FONT 0x287
#define RLEN_MAGIC 0x4E454C52
static uint16_t *s_sheet; /* VRAM_W x 512 halfwords */

static uint32_t word(const uint8_t *p) {
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static void load_sheet(void) {
    static int tried;
    uint8_t *file, *buf;
    const uint8_t *archive;
    long size;
    int i;

    if (tried) {
        return;
    }
    tried = 1;
    size = native_read_raw(FILE_FONT, &file);
    buf = SDL_malloc(0x20000);
    s_sheet = SDL_calloc(VRAM_W * 512, sizeof *s_sheet);
    if (file == NULL || buf == NULL || s_sheet == NULL) {
        SDL_free(s_sheet);
        s_sheet = NULL;
        size = 0;
    }
    archive = size > 8 ? file + word(file) : NULL; /* the file is a table of one entry, the archive */
    if (archive != NULL && word(file) > (uint32_t)size - 8) {
        archive = NULL;
    }
    for (i = 0; archive != NULL && word(archive + i * 4) != 0 && word(archive + i * 4) < (uint32_t)(file + size - archive) && i < 16; i++) { /* the table ends with a 0 */
        const uint8_t *tim = archive + word(archive + i * 4), *blk;
        int x, y, w, h, r;

        if (word(tim) == RLEN_MAGIC) { /* run-length packed */
            const uint8_t *src = tim + 8;
            uint8_t *dst = buf;

            while (*src != 0 && dst < buf + 0x1FF00) {
                int n = *src & 0x7F;

                if (*src++ & 0x80) {
                    memset(dst, *src++, n);
                    dst += n;
                } else {
                    memcpy(dst, src, n);
                    dst += n;
                    src += n;
                }
            }
            tim = buf;
        }
        blk = tim + 8;
        if (word(tim + 4) & 8) { /* a CLUT first */
            blk += word(blk);
        }
        x = FONT_X + i * 64;
        y = 0;
        w = blk[8] | blk[9] << 8;
        h = blk[10] | blk[11] << 8;
        blk += 12;
        for (r = 0; r < h && y + r < 512; r++) {
            for (int c = 0; c < w && x + c < VRAM_W; c++) {
                s_sheet[(y + r) * VRAM_W + x + c] = blk[(r * w + c) * 2] | blk[(r * w + c) * 2 + 1] << 8;
            }
        }
    }
    free(file); /* native_read_raw's calloc */
    SDL_free(buf);
}

static int nibble(const uint8_t *gl, int x, int y) {
    int u = (gl[1] + x) & 255, v = (gl[2] + y) & 255; /* texture coordinates wrap at 256 */

    return s_sheet[v * VRAM_W + FONT_X + gl[0] * 64 + u / 4] >> (u % 4 * 4) & 15;
}

/* Whether the sheets are read: an 'A' with some ink */
static int font_ready(void) {
    const uint8_t *gl;
    int x, y;

    load_sheet();
    gl = glyph_of('A');
    if (gl == NULL || s_sheet == NULL || gl[5] == 0 || gl[6] == 0) {
        return 0;
    }
    for (y = 0; y < gl[6]; y++) {
        for (x = 0; x < gl[5]; x++) {
            if (nibble(gl, x, y) != 0) {
                return 1;
            }
        }
    }
    return 0;
}

/* Signs the font has no glyph for in this style, drawn as bitmaps (the font's capitals are 7 high) */
static const struct {
    char c;
    uint8_t w, rows[7]; /* bit 0 is the left column */
} SIGNS[] = {
    {'>', 5, {0x01, 0x02, 0x04, 0x08, 0x04, 0x02, 0x01}},
    {'<', 5, {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08}},
    {'%', 7, {0x23, 0x33, 0x10, 0x18, 0x0C, 0x66, 0x62}},
};

static int sign_of(int c) {
    int i;

    for (i = 0; i < (int)SDL_arraysize(SIGNS); i++) {
        if (SIGNS[i].c == c) {
            return i;
        }
    }
    return -1;
}

static int advance(int c) {
    const uint8_t *gl = glyph_of(c);
    int i;

    if (gl == NULL && (i = sign_of(c)) >= 0) {
        return SIGNS[i].w + 1 + (c == '%'); /* a % stands off its number */
    }
    return gl != NULL ? gl[9] + (int8_t)gl[7] : SPACE; /* as measureText: advance + dx */
}

float skin_text_width(const char *s) {
    float w = 0;

    if (!font_ready()) {
        return 8.0f * SDL_strlen(s);
    }
    for (; *s; s++) {
        w += advance((unsigned char)*s);
    }
    return w;
}

static SDL_Texture *line_texture(SDL_Renderer *r, const char *s, int width) {
    SDL_Surface *surf = SDL_CreateSurface(width, LINE_H, SDL_PIXELFORMAT_ABGR8888);
    SDL_Texture *t = NULL;
    int pen = 0;

    if (surf == NULL) {
        return NULL;
    }
    SDL_ClearSurface(surf, 0, 0, 0, 0);
    for (; *s; s++) {
        const uint8_t *gl = glyph_of((unsigned char)*s);
        int x, y;

        if (gl == NULL) {
            int i = sign_of((unsigned char)*s), row, col;
            const uint8_t *ref = glyph_of('5'); /* a digit's top and shading, row by row */

            if (i >= 0 && s[0] == '%') {
                pen++;
            }
            if (i >= 0 && ref != NULL) {
                for (row = 0; row < 7 && row < ref[6]; row++) {
                    uint32_t shade = 0;
                    int py = PAD_TOP + (int8_t)ref[8] + row;

                    for (col = 0; col < ref[5]; col++) {
                        int n = nibble(ref, col, row);
                        unsigned c = n != 0 ? s_sheet[ref[4] * VRAM_W + FONT_X + ref[3] + n] : 0;
                        unsigned l = SDL_max(SDL_max(c & 31, c >> 5 & 31), c >> 10 & 31) << 3;

                        if (c != 0 && l >= (shade & 255)) {
                            shade = l | l << 8 | l << 16 | 0xFF000000u;
                        }
                    }
                    for (col = 0; col < SIGNS[i].w; col++) {
                        if (SIGNS[i].rows[row] >> col & 1 && pen + col < width && py >= 0 && py < LINE_H) {
                            ((uint32_t *)((uint8_t *)surf->pixels + py * surf->pitch))[pen + col] = shade;
                        }
                    }
                }
            }
            pen += i >= 0 ? SIGNS[i].w + 1 : SPACE;
            continue;
        }
        for (y = 0; y < gl[6]; y++) {
            for (x = 0; x < gl[5]; x++) {
                int i = nibble(gl, x, y), px = pen + (int8_t)gl[7] + x, py = PAD_TOP + (int8_t)gl[8] + y;
                unsigned c;

                if (i == 0 || px < 0 || px >= width || py < 0 || py >= LINE_H) {
                    continue;
                }
                c = s_sheet[gl[4] * VRAM_W + FONT_X + gl[3] + i];
                if (c != 0) { /* the palette's brightness only: the ink tints it, whichever palette row the font has */
                    unsigned l = SDL_max(SDL_max(c & 31, c >> 5 & 31), c >> 10 & 31) << 3;

                    ((uint32_t *)((uint8_t *)surf->pixels + py * surf->pitch))[px] = l | l << 8 | l << 16 | 0xFF000000u;
                }
            }
        }
        pen += gl[9] + (int8_t)gl[7];
    }
    t = SDL_CreateTextureFromSurface(r, surf);
    SDL_DestroySurface(surf);
    if (t != NULL) {
        SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST);
    }
    return t;
}

void skin_text(SDL_Renderer *r, float x, float y, const char *s) {
    enum { SLOTS = 96 };
    static struct {
        char s[48];
        SDL_Texture *t;
        int w, big;
    } cache[SLOTS];
    static int used;
    Uint8 red, green, blue, alpha;
    int i, w;

    if (SDL_strlen(s) >= sizeof cache[0].s || !font_ready()) {
        SDL_RenderDebugText(r, x, y, s);
        return;
    }
    for (i = 0; i < used && (SDL_strcmp(cache[i].s, s) != 0 || cache[i].big != s_big); i++) {
    }
    if (i == used) {
        if (used == SLOTS) { /* full: start over */
            for (i = 0; i < SLOTS; i++) {
                SDL_DestroyTexture(cache[i].t);
            }
            used = 0;
        }
        w = (int)skin_text_width(s) + 2;
        SDL_strlcpy(cache[used].s, s, sizeof cache[used].s);
        cache[used].w = w;
        cache[used].big = s_big;
        cache[used].t = line_texture(r, s, w);
        i = used++;
    }
    if (cache[i].t == NULL) {
        SDL_RenderDebugText(r, x, y, s);
        return;
    }
    SDL_GetRenderDrawColor(r, &red, &green, &blue, &alpha);
    SDL_SetTextureColorMod(cache[i].t, red, green, blue);
    SDL_RenderTexture(r, cache[i].t, NULL, &(SDL_FRect){x, y - PAD_TOP, (float)cache[i].w, LINE_H});
}

/* UTF-8 in the game's font at a scale, from the disc's copy (ui_disc.c): the accents of its five languages with it.
   y: the line's top; a line is SKIN_LINE * scale high. Kept as textures. */
static unsigned next_cp(const char **s) {
    const unsigned char *p = (const unsigned char *)*s;
    unsigned c = *p++;
    int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;

    c &= more ? 0x3F >> more : 0xFF;
    while (more-- && (*p & 0xC0) == 0x80) {
        c = c << 6 | (*p++ & 0x3F);
    }
    *s = (const char *)p;
    return c;
}

static int glyph_of_cp(unsigned cp, UiDiscGlyph *g) {
    if (cp == 0xC9 || cp == 0xC0) { /* É and À are drawn as small letters in the game's font */
        cp = cp == 0xC9 ? 'E' : 'A';
    }
    return cp != ' ' && ui_disc_glyph(1, 0, cp, g);
}

/* the pixels the line takes at scale 1; into px (stride wide, SKIN_LINE + PAD_TOP high) unless NULL */
static int put_line(const char *s, uint32_t *px, int stride) {
    static UiDiscGlyph g;
    int pen = 0, x, y;

    while (*s) {
        unsigned cp = next_cp(&s);

        if (!glyph_of_cp(cp, &g)) {
            pen += SPACE;
            continue;
        }
        for (y = 0; px != NULL && y < g.h; y++) {
            for (x = 0; x < g.w; x++) {
                uint32_t c = g.px[y * UI_DISC_CELL + x], a = c >> 24;
                int tx = pen + g.dx + x, ty = PAD_TOP + g.dy + y;

                if (a != 0 && tx >= 0 && tx < stride && ty >= 0 && ty < SKIN_LINE + 2 * PAD_TOP) { /* the brightness only: the ink tints it */
                    uint32_t l = SDL_max(SDL_max(c & 255, c >> 8 & 255), c >> 16 & 255);

                    px[ty * stride + tx] = l | l << 8 | l << 16 | a << 24;
                }
            }
        }
        pen += g.advance;
    }
    return pen;
}

float skin_utf8_width(float scale, const char *s) {
    if (!ui_disc_font_ok()) {
        return 8.0f * SDL_strlen(s);
    }
    return put_line(s, NULL, 0) * scale;
}

void skin_utf8(SDL_Renderer *r, float x, float y, float scale, float clip, const char *s) {
    enum { SLOTS = 128 };
    static struct {
        char s[128];
        SDL_Renderer *r;
        SDL_Texture *t;
        int w;
    } cache[SLOTS];
    static int used;
    Uint8 red, green, blue, alpha;
    int i, w;

    if (s[0] == 0) {
        return;
    }
    if (SDL_strlen(s) >= sizeof cache[0].s || !ui_disc_font_ok()) {
        SDL_RenderDebugText(r, x, y, s);
        return;
    }
    for (i = 0; i < used && (cache[i].r != r || SDL_strcmp(cache[i].s, s) != 0); i++) {
    }
    if (i == used) {
        SDL_Surface *surf;

        if (used == SLOTS) { /* full: start over */
            for (i = 0; i < SLOTS; i++) {
                SDL_DestroyTexture(cache[i].t);
            }
            used = 0;
        }
        w = put_line(s, NULL, 0) + 4;
        surf = SDL_CreateSurface(w, SKIN_LINE + 2 * PAD_TOP, SDL_PIXELFORMAT_ABGR8888);
        if (surf == NULL) {
            return;
        }
        SDL_ClearSurface(surf, 0, 0, 0, 0);
        put_line(s, surf->pixels, surf->pitch / 4);
        SDL_strlcpy(cache[used].s, s, sizeof cache[used].s);
        cache[used].r = r;
        cache[used].w = w;
        cache[used].t = SDL_CreateTextureFromSurface(r, surf);
        SDL_DestroySurface(surf);
        if (cache[used].t != NULL) {
            SDL_SetTextureScaleMode(cache[used].t, SDL_SCALEMODE_NEAREST);
        }
        i = used++;
    }
    if (cache[i].t != NULL) {
        float cw = clip > 0 ? SDL_min((float)cache[i].w, clip / scale) : cache[i].w;
        SDL_FRect src = {0, 0, cw, SKIN_LINE + 2 * PAD_TOP}, dst = {x, y - PAD_TOP * scale, cw * scale, src.h * scale};

        SDL_GetRenderDrawColor(r, &red, &green, &blue, &alpha);
        SDL_SetTextureColorMod(cache[i].t, red, green, blue);
        SDL_RenderTexture(r, cache[i].t, &src, &dst);
    }
}

int skin_wrap(SDL_Renderer *r, float x, float y, float scale, float width, float step, int most, const char *s) {
    char line[128] = "", word[96], next[128];
    int lines = 0, n;

    while (*s) {
        for (n = 0; s[n] != 0 && s[n] != ' '; n++) {
        }
        SDL_snprintf(word, SDL_min((size_t)n + 1, sizeof word), "%s", s);
        s += n;
        s += *s == ' ';
        SDL_snprintf(next, sizeof next, "%s%s%s", line, line[0] ? " " : "", word);
        if (line[0] != 0 && skin_utf8_width(scale, next) > width) {
            if (r != NULL && lines < most) {
                skin_utf8(r, x, y + lines * step, scale, 0, line);
            }
            lines++;
            SDL_strlcpy(line, word, sizeof line);
        } else {
            SDL_strlcpy(line, next, sizeof line);
        }
    }
    if (line[0] != 0) {
        if (r != NULL && lines < most) {
            skin_utf8(r, x, y + lines * step, scale, 0, line);
        }
        lines++;
    }
    return lines;
}

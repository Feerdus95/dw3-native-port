/* The original interface's graphics read from the player's own disc (data/files, data/SLES_039.36), so a theme can use them
   without shipping any: images "disc:battle/<frame>[-<last>][@<clut row>]", "disc:menu/<frame>", "disc:report/<frame>", "disc:status/..." (ui_status.c; docs/ui-field-menu.md) (with
   "-<last>" or "@<row>-<last row>" a strip), "disc:cursor" ("disc:cursor/ball": its ball alone), and the game's
   bitmap fonts "disc:font/1..3". PAL file numbers (the port's disc). */
#include <SDL3/SDL.h>
#include <string.h>
#include "ui_int.h"
#include "bytes.h"
#include "ui_cards.h"
#include "card_back.h"

#define VW 1024
#define VH 512
enum { F_MENU_SPRITES = 646, F_FONT = 647, F_BATTLE_MENU = 1109, F_BATTLE_IMAGES = 1110, F_REPORT_SPRITES = 1951, F_REPORT_IMAGES = 1952 };
#define GLYPH_ADDR 0x8004E5A4u /* FONT_GLYPHS_1 (dw3_decomp config/eu/symbols.txt); each style: 230 glyphs, 114 icons */

const char *ui_disc_dir; /* the game's data folder; NULL: data/ or ../data/ next to the program */

static uint16_t *s_vram;
static char s_dir[1024]; /* where the data was found (ui_status.c reads more of its files) */
static uint8_t *s_menu, *s_battle, *s_report, *s_exe;
static size_t s_menu_n, s_battle_n, s_report_n, s_exe_n;
static int s_state; /* 0 not tried, 1 loaded, -1 no disc data */

static uint16_t u16le(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static int16_t s16le(const uint8_t *p) { return (int16_t)u16le(p); }

const uint8_t *ui_disc_entry(const uint8_t *f, size_t n, int i) {
    uint32_t off = (size_t)i * 4 + 4 <= n ? rd32(f + i * 4) : 0;

    return off && off < n ? f + off : NULL;
}

uint32_t *ui_disc_px(int w, int h) {
    return w > 0 && h > 0 && w <= 4096 && h <= 4096 ? (uint32_t *)SDL_calloc((size_t)w * h, 4) : NULL;
}

static uint8_t *slurp(const char *dir, const char *name, size_t *n) {
    char path[1024];

    SDL_snprintf(path, sizeof path, "%s/%s", dir, name);
    return (uint8_t *)SDL_LoadFile(path, n);
}

static void upload(int x, int y, int w, int h, const uint8_t *px, const uint8_t *end) {
    int i, j;

    for (j = 0; j < h; j++) {
        for (i = 0; i < w && px + 2 <= end; i++, px += 2) {
            s_vram[((y + j) & (VH - 1)) * VW + ((x + i) & (VW - 1))] = u16le(px);
        }
    }
}

/* One TIM, as timLoaderLoad: the image at (x, y), its CLUT at (cx, cy) (the default (0, 0)) */
static void tim(const uint8_t *p, const uint8_t *end, int x, int y, int cx, int cy) {
    uint32_t flag;

    if (p + 8 > end) return;
    flag = rd32(p + 4), p += 8;
    if (flag & 8) {
        if (p + 12 > end) return;
        if ((flag & 7) < 2) upload(cx, cy, u16le(p + 8), u16le(p + 10), p + 12, end);
        p += rd32(p);
    }
    if (p + 12 <= end) {
        upload(x, y, u16le(p + 8), u16le(p + 10), p + 12, end);
        card_back_load(s_vram, x, y, u16le(p + 8), u16le(p + 10));
    }
}

/* An archive of TIMs side by side, 0x40 halfwords apart, the RLEN ones unpacked (timLoaderLoadArchive) */
static void tim_archive(const uint8_t *a, const uint8_t *end, int x, int y, int cx, int cy) {
    static uint8_t buf[0x20000];
    int i;

    for (i = 0; a + i * 4 + 4 <= end; i++, x += 0x40) {
        uint32_t off = rd32(a + i * 4);
        const uint8_t *s = a + off;

        if (off == 0 || s + 8 > end) break;
        if (rd32(s) == 0x4E454C52u) {
            uint8_t *d = buf;
            int c;

            for (s += 8; s < end && (c = *s) != 0;) {
                int n = c & 0x7F;

                s++;
                if (d + n > buf + sizeof buf || s + (c & 0x80 ? 1 : n) > end) break;
                if (c & 0x80) memset(d, *s++, n);
                else memcpy(d, s, n), s += n;
                d += n;
            }
            tim(buf, d, x, y, cx, cy);
        } else tim(s, end, x, y, cx, cy);
    }
}

static int load_from(const char *dir) {
    uint8_t *img, *font, *rep;
    size_t img_n, font_n, rep_n;
    char name[32];

#define FILE_N(var, n, id) (SDL_snprintf(name, sizeof name, "files/%04d.bin", id), var = slurp(dir, name, &n))
    if (!FILE_N(s_battle, s_battle_n, F_BATTLE_MENU)) return 0;
    FILE_N(s_menu, s_menu_n, F_MENU_SPRITES);
    FILE_N(font, font_n, F_FONT);
    FILE_N(img, img_n, F_BATTLE_IMAGES);
    FILE_N(s_report, s_report_n, F_REPORT_SPRITES);
    FILE_N(rep, rep_n, F_REPORT_IMAGES);
#undef FILE_N
    s_exe = slurp(dir, "SLES_039.36", &s_exe_n);
    s_vram = (uint16_t *)SDL_calloc(VW * VH, 2);
    if (s_vram && font && font_n > 4) tim_archive(font + rd32(font), font + font_n, 0x140, 0, 0, 0);
    if (s_vram && img && img_n > 8) { /* WFIGHTMN_loadFiles' first step */
        tim_archive(img + rd32(img + 4), img + img_n, 0x200, 0, 0, 0);
        tim(img + rd32(img), img + img_n, 0, 0xF4, 0, 0);
    }
    if (s_vram && rep && rep_n > 4) tim_archive(rep + rd32(rep), rep + rep_n, 0x280, 0, 0, 0); /* STFGTREP_loadFiles */
    SDL_free(font), SDL_free(img), SDL_free(rep);
    return s_vram != NULL;
}

static int ready(void) {
    if (s_state == 0) {
        const char *base = SDL_GetBasePath();
        char dir[1024];
        int ok = ui_disc_dir && load_from(ui_disc_dir);

        if (ok) SDL_strlcpy(s_dir, ui_disc_dir, sizeof s_dir);
        if (!ok) SDL_snprintf(dir, sizeof dir, "%sdata", base ? base : ""), ok = load_from(dir), SDL_strlcpy(s_dir, dir, sizeof s_dir);
        if (!ok) SDL_snprintf(dir, sizeof dir, "%s../data", base ? base : ""), ok = load_from(dir), SDL_strlcpy(s_dir, dir, sizeof s_dir);
        s_state = ok ? 1 : -1;
    }
    return s_state > 0;
}

/* ui_status.c's: the same data folder, and the pieces it composes with (it swaps in a VRAM of its own: the status sprites share
   places with the report's) */
int ui_disc_ready(void) { return ready(); }

uint8_t *ui_disc_file(int id, size_t *n) {
    char name[32];

    SDL_snprintf(name, sizeof name, "files/%04d.bin", id);
    return ready() ? slurp(s_dir, name, n) : NULL;
}

void ui_disc_tims(const uint8_t *a, const uint8_t *end, int x, int y, int cx, int cy) { tim_archive(a, end, x, y, cx, cy); }

uint16_t *ui_disc_swap_vram(uint16_t *v) {
    uint16_t *old = s_vram;

    s_vram = v;
    return old;
}

/* A texel through its CLUT, premultiplied RGBA; abr -1: opaque (the blend modes of the GPU as near as one blend can) */
static uint32_t texel(int tx, int ty, int u, int v, int bpp8, int cx, int cy, int abr) {
    uint16_t w = s_vram[((ty + v) & (VH - 1)) * VW + ((tx + (bpp8 ? u / 2 : u / 4)) & (VW - 1))];
    int index = bpp8 ? (w >> ((u & 1) * 8)) & 255 : (w >> ((u & 3) * 4)) & 15;
    uint16_t c = s_vram[(cy & (VH - 1)) * VW + ((cx + index) & (VW - 1))];
    uint32_t r = (c & 31) * 255 / 31, g = (c >> 5 & 31) * 255 / 31, b = (c >> 10 & 31) * 255 / 31, a = 255;

    if (c == 0) return 0;
    if ((c & 0x8000) && abr == 0) r /= 2, g /= 2, b /= 2, a = 128;
    else if ((c & 0x8000) && abr > 0) a = 0; /* additive in premultiplied alpha */
    return r | g << 8 | b << 16 | a << 24;
}

static void over(uint32_t *d, uint32_t s) {
    uint32_t a = 255 - (s >> 24), r = 0;
    int k;

    if (s == 0) return;
    for (k = 0; k < 32; k += 8) r |= SDL_min(255u, (s >> k & 255) + (*d >> k & 255) * a / 255) << k;
    *d = r;
}

/* A frame of a sprite sheet (spriteDrawerDraw): its parts' box, and with out the picture composed into it at (ox, oy) */
int ui_disc_frame(const uint8_t *sh, const uint8_t *end, int frame, int tpx, int tpy, int row, int box[4], uint32_t *out, int stride, int rows, int ox, int oy, int rev, int altx, int alty) {
    const uint8_t *ids, *parts, *p;
    int i, count, frame_row, abr;

    if (sh + 8 > end) return 0;
    parts = sh + rd32(sh), ids = sh + rd32(sh + 4);
    for (i = 0; ids + i < end && ids[i] != frame && ids[i] != 0xFF; i++) {} /* 0xFF ends the list */
    if (ids + i >= end || ids[i] != frame || sh + (i + 3) * 4 > end) return 0;
    p = sh + rd32(sh + (i + 2) * 4);
    if (p + 6 > end) return 0;
    count = s16le(p), frame_row = s16le(p + 2), abr = s16le(p + 4);
    p += 6;
    if (count <= 0 || p + count * 6 > end) return 0;
    for (i = 0; i < count; i++) {
        const uint8_t *q = p + (rev ? count - 1 - i : i) * 6; /* rev: the first part ends on top (what the sprite drawer's ordering table does) */
        const uint8_t *part = parts + s16le(q) * 14;
        int x = s16le(q + 2), y = s16le(q + 4), u, v, pu, pv, w, h, mode, cx, cy;

        if (part < sh || part + 14 > end) return 0;
        pu = s16le(part), pv = s16le(part + 2), w = s16le(part + 4), h = s16le(part + 6), mode = s16le(part + 12);
        cx = tpx + s16le(part + 8), cy = tpy + s16le(part + 10) + frame_row + row;
        if (mode && altx >= 0) cx = altx + s16le(part + 8), cy = alty + s16le(part + 10) + frame_row + row; /* spriteDrawerSetAltClut: the 8-bit parts' own palette */
        box[0] = SDL_min(box[0], x), box[1] = SDL_min(box[1], y), box[2] = SDL_max(box[2], x + w), box[3] = SDL_max(box[3], y + h);
        if (out == NULL) continue;
        for (v = 0; v < h; v++) {
            for (u = 0; u < w; u++) {
                int tu = (mode ? pu & 0x7F : pu & 0xFF) + u, dx = ox + x + u, dy = oy + y + v;

                if (dx < 0 || dx >= stride || dy < 0 || dy >= rows) continue;
                over(&out[dy * stride + dx], texel(tpx + (mode ? pu / 2 : pu / 4) / 64 * 64, tpy, tu, pv + v, mode, cx, cy, abr));
            }
        }
    }
    return 1;
}

uint8_t *ui_disc_image(const char *spec, int *w, int *h) {
    int first = 0, last, row = 0, rows = 1, r, kind, tpx, f, n, cw, ch, found = 0, box[4] = {32767, 32767, -32768, -32768};
    size_t file_n;
    const uint8_t *file, *sh, *end;
    const char *s;
    uint32_t *px;

    if (!ready()) return NULL;
    if (strncmp(spec, "status/", 7) == 0) return ui_status_image(spec + 7, w, h);
    if (strncmp(spec, "cards/", 6) == 0) return ui_cards_image(spec + 6, w, h); /* ui_cards.h: the card games' */
    if (strncmp(spec, "deck/", 5) == 0) return ui_deck_image(spec + 5, w, h);
    if (strncmp(spec, "shop/", 5) == 0) return ui_shop_image(spec + 5, w, h);
    if (strncmp(spec, "duel/", 5) == 0) return ui_duel_image(spec + 5, w, h);
    if (strcmp(spec, "cursor") == 0 || strcmp(spec, "cursor/ball") == 0) { /* the moving square beside the picked row: 12 frames of 12x12, 16-bit */
        int ball = spec[6] == '/';

        *w = 144, *h = 12;
        px = (uint32_t *)SDL_calloc(144 * 12, 4);
        for (n = 0; px && n < 144 * 12; n++) {
            uint16_t c = s_vram[(0xF4 + n / 144) * VW + n % 144];
            uint32_t r = (c & 31) * 255 / 31, g = (c >> 5 & 31) * 255 / 31, b = (c >> 10 & 31) * 255 / 31;
            int x = n % 12, y = n / 144, lum10 = (int)(3 * r + 5.9 * g + 1.1 * b); /* luminance, times ten */

            if (!c) continue;
            px[n] = r | g << 8 | b << 16 | 0xFF000000u;
            /* the ball: the square's border (0,8,172) and its dark navy inside go (under 60 on its inner rim, which glows in the
               first frame, under 28 elsewhere); the glow's dim ring (under 90) stays at half, premultiplied; no soft edge */
            if (ball && lum10 < ((x == 1 || x == 10 || y == 1 || y == 10) ? 600 : 280)) px[n] = 0;
            else if (ball && lum10 < 900) px[n] = r * 128 / 255 | (g * 128 / 255) << 8 | (b * 128 / 255) << 16 | 0x80000000u;
        }
        return (uint8_t *)px;
    }
    kind = strncmp(spec, "menu/", 5) == 0 ? 0 : strncmp(spec, "battle/", 7) == 0 ? 1 : strncmp(spec, "report/", 7) == 0 ? 2 : -1;
    if (kind < 0) return NULL;
    s = strchr(spec, '/') + 1;
    first = last = SDL_atoi(s);
    if (strchr(s, '-') && (!strchr(s, '@') || strchr(s, '-') < strchr(s, '@'))) last = SDL_atoi(strchr(s, '-') + 1);
    if (strchr(s, '@')) { /* "@row" or "@first-last": a palette animation, one cell per row */
        s = strchr(s, '@') + 1, row = SDL_atoi(s);
        if (strchr(s, '-')) rows = SDL_atoi(strchr(s, '-') + 1) - row + 1;
    }
    file = kind == 0 ? s_menu : kind == 1 ? s_battle : s_report;
    file_n = kind == 0 ? s_menu_n : kind == 1 ? s_battle_n : s_report_n;
    tpx = kind == 0 ? 0x140 : kind == 1 ? 0x200 : 0x280;
    if (!file || last < first || last - first >= 64 || rows < 1 || rows > 16) return NULL;
    end = file + file_n;
    sh = file + rd32(file);
    for (f = first; f <= last; f++) found += ui_disc_frame(sh, end, f, tpx, 0, row, box, NULL, 0, 0, 0, 0, 0, -1, 0); /* a gap in a range stays blank */
    cw = box[2] - box[0], ch = box[3] - box[1], n = (last - first + 1) * rows; /* a range: a strip of equal cells */
    if (!found || cw <= 0 || ch <= 0 || cw > 1024 || ch > 512 || cw * n > 8192) return NULL;
    px = (uint32_t *)SDL_calloc((size_t)cw * n * ch, 4);
    for (r = 0; px && r < rows; r++) {
        for (f = first; f <= last; f++) {
            ui_disc_frame(sh, end, f, tpx, 0, row + r, box, px, cw * n, ch, (r * (last - first + 1) + f - first) * cw - box[0], -box[1], 0, -1, 0);
        }
    }
    *w = cw * n, *h = ch;
    return (uint8_t *)px;
}

/* --- the game's text bytes and its fonts --- */
const char UI_DISC_P1[0x2C] = {[0x01] = ' ', [0x04] = ',', [0x05] = '.', [0x07] = ':', [0x08] = ';', [0x0B] = '^', [0x0C] = '_', [0x0F] = '/', [0x10] = '\\',
                                [0x13] = '\'', [0x14] = '"', [0x15] = '(', [0x16] = ')', [0x19] = '+', [0x1A] = '-', [0x1C] = '=', [0x1D] = '<', [0x1E] = '>',
                                [0x2A] = '%', [0x2B] = '&'};
const char *const UI_DISC_P2[56] = {"¡", NULL, "§", "µ", "¿", "Ã", "Ä", NULL, "Æ", "Ç", "Ñ", "Õ", "Ö", "Ø", "Ü", "ß", "à", "â", "ã", "ä", "ç", "è", "é", "ê", "ë", "ì", "î", "ï", "ñ", "ò", "ô", "õ", "ö", "ù", "û", "ü", "á", "í", "ó", "ú", "Â", "Ê", "Ô", "Ë", "Ï", "Á", "É", "Í", "Ó", "Ú", "À", "È", "Ì", "Ò", "Ù", "º"}; /* 01 3b..72 */

/* The glyph of a codepoint: its index in the style's table (glyphs, or from 230 on the icons), -1 none */
static int glyph_index(unsigned cp) {
    int i;

    if (cp >= '0' && cp <= '9') return (int)cp - '0';
    if (cp >= 'A' && cp <= 'Z') return 0x0E - 4 + (int)cp - 'A';
    if (cp >= 'a' && cp <= 'z') return 0x28 - 4 + (int)cp - 'a';
    if (cp == '?') return 0xE6 - 4;
    if (cp == '!') return 0xE7 - 4;
    if (cp == '~' || cp == 0x30FB) return (cp == '~' ? 0xE9 : 0xE5) - 4; /* the name entry's signs (font codes E9, E5) */
    if (cp >= 0xE142 && cp <= 0xE1E9) return (int)(cp - 0xE100) - 4; /* the game's kana, as ui_game.c names them */
    if (cp > UI_ICON && cp <= UI_ICON + 0x3A) return 230 + (int)(cp - UI_ICON) - 1; /* the font's own icons */
    for (i = 1; i < (int)sizeof UI_DISC_P1; i++) {
        if (UI_DISC_P1[i] && (unsigned)(unsigned char)UI_DISC_P1[i] == cp) return 230 + i - 1;
    }
    for (i = 0; i < 56; i++) {
        const char *u = UI_DISC_P2[i];

        if (u && ((((unsigned char)u[0] & 0x1F) << 6) | ((unsigned char)u[1] & 0x3F)) == cp) return 230 + 0x3B + i - 1;
    }
    return -1;
}

int ui_disc_font_ok(void) {
    return ready() && s_exe != NULL && s_exe_n > 0x800;
}

/* style 1..3. px: UI_DISC_CELL x UI_DISC_CELL premultiplied RGBA */
int ui_disc_glyph(int style, int pal, unsigned cp, UiDiscGlyph *g) {
    int i = glyph_index(cp), x, y;
    size_t at;
    const uint8_t *e;

    if (i < 0 || style < 1 || style > 3 || !ui_disc_font_ok()) return 0;
    /* each style's glyphs (230 of 11 bytes, padded to 4) then its icons (114) */
    at = GLYPH_ADDR - rd32(s_exe + 0x18) + 0x800 + (size_t)(style - 1) * (0x9E4 + 0x4E8);
    at += i < 230 ? (size_t)i * 11 : 0x9E4 + (size_t)(i - 230) * 11;
    if (at + 11 > s_exe_n) return 0;
    e = s_exe + at; /* page u v clutX clutY w h dx dy advance unused */
    if (e[0] == 0xFF || e[5] > UI_DISC_CELL || e[6] > UI_DISC_CELL) return 0;
    memset(g, 0, sizeof *g);
    g->w = e[5], g->h = e[6], g->dx = (int8_t)e[7], g->dy = (int8_t)e[8], g->advance = e[9] + (int8_t)e[7];
    for (y = 0; y < g->h; y++) {
        for (x = 0; x < g->w; x++) g->px[y * UI_DISC_CELL + x] = texel(0x140 + (e[0] << 6), 0, e[1] + x, e[2] + y, 0, 0x140 + e[3], e[4] + pal, -1);
    }
    return 1;
}

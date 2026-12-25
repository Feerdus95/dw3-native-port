/* The prompts of the themes' screens: the game's own, as the keys or pad in use show them. ui_prompt_tex for the adapters with prompts of their
   own (ui_cards.h), and the bindings prompt.* for any screen. */
#include <SDL3/SDL.h>
#include "ui_game.h"
#include "ui_int.h"
#include "ui_cards.h"
#include "platform.h"

UiTex *ui_prompt_tex(int bit) {
    static UiTex *tex[16];
    static const SDL_Surface *src[16];
    SDL_Surface *s;
    unsigned *unused;
    int i;

    if (bit < 0 || bit > 15 || !controls_game_icon(bit, &s, &unused) || s == NULL || s->w != 48 || s->h != 48) return NULL;
    if (tex[bit] == NULL && (tex[bit] = ui_tex_new(48, 48)) == NULL) return NULL;
    if (src[bit] != s) { /* the prompt changed (keyboard or pad used last, a key set) */
        for (i = 0; i < 48; i++) SDL_memcpy(tex[bit]->px + (size_t)i * 48 * 4, (const uint8_t *)s->pixels + (size_t)i * s->pitch, 48 * 4);
        tex[bit]->gen++, tex[bit]->dy0 = tex[bit]->h, tex[bit]->dy1 = 0;
        src[bit] = s;
    }
    return tex[bit];
}

UiTex *ui_card_fx(int fx) {
    enum { KEPT = 64 }; /* the editor's 40 cards take 32 */
    static struct {
        UiTex *tex;
        int fx, step;
        Uint64 used;
    } *kept;
    static Uint64 clock;
    int step = card_fx_step(), w, h, margin, i, at = -1;

    if ((fx & 7) == NCR_NONE || (kept == NULL && (kept = SDL_calloc(KEPT, sizeof *kept)) == NULL)) return NULL;
    card_fx_size(fx, &w, &h, &margin);
    for (i = 0; i < KEPT && !(kept[i].tex != NULL && kept[i].fx == fx); i++) {
        if (at < 0 || kept[i].used < kept[at].used) at = i; /* an empty place, or the one unused for longest, whatever its size */
    }
    if (i < KEPT) at = i;
    else {
        UiTex *t = kept[at].tex;

        if (t != NULL && (t->w != w || t->h != h)) {
            if (ui_tex_freed != NULL) ui_tex_freed(t);
            SDL_free(t->px), SDL_free(t);
            kept[at].tex = NULL;
        }
        if (kept[at].tex == NULL && (kept[at].tex = ui_tex_new(w, h)) == NULL) return NULL;
        kept[at].fx = fx, kept[at].step = -1;
    }
    if (kept[at].step != step) {
        UiTex *t = kept[at].tex;

        card_fx_pixels(fx, step, t->px, w * 4);
        t->nearest = 1, t->gen++, t->dy0 = 0, t->dy1 = h, kept[at].step = step;
    }
    kept[at].used = ++clock;
    return kept[at].tex;
}

/* controls_shoulder_text's full-width letters (82 60+ upper case, 82 4F+ digits) as plain ones */
const char *ui_shoulder_text(int k) {
    static char key[4][8];
    char raw[16];
    int o;

    controls_shoulder_text(k < 2 ? 10 + k : 6 + k, raw, sizeof raw);
    for (o = 0; raw[o] != 0 && raw[o + 1] != 0 && o < 14; o += 2) {
        unsigned char c = (unsigned char)raw[o + 1];

        key[k][o / 2] = c >= 0x60 ? (char)('A' + c - 0x60) : (char)('0' + c - 0x4F);
    }
    key[k][o / 2] = 0;
    return key[k];
}

static const UiBindingDef DEFS[] = { /* get() reads them by place: L1's, then R1's; R2's three at the end */
    {"prompt.l1", UI_T_STR, 0, 0, "The key or button of L1 as text, for when it has no picture"},
    {"prompt.r1", UI_T_STR, 0, 0, "The key or button of R1 as text"},
    {"prompt.l1_img", UI_T_IMG, 0, 0, "L1's prompt as a picture, as the keys or pad in use show it"},
    {"prompt.r1_img", UI_T_IMG, 0, 0, "R1's prompt as a picture"},
    {"prompt.has_l1_img", UI_T_NUM, 0, 1, "1: L1's prompt has a picture (else its text)"},
    {"prompt.has_r1_img", UI_T_NUM, 0, 1, "1: R1's prompt has a picture (else its text)"},
    {"prompt.r2", UI_T_STR, 0, 0, "The key or button of R2 as text"},
    {"prompt.r2_img", UI_T_IMG, 0, 0, "R2's prompt as a picture"},
    {"prompt.has_r2_img", UI_T_NUM, 0, 1, "1: R2's prompt has a picture (else its text)"},
};

static int get(int id, const int idx[2], UiValue *o) {
    (void)idx;
    o->type = DEFS[id].type;
    if (id < 2) o->str = ui_shoulder_text(id);
    else if (id < 4) o->img = ui_prompt_tex(10 + (id & 1));
    else if (id < 6) o->num = ui_prompt_tex(10 + (id & 1)) != NULL;
    else if (id == 6) o->str = ui_shoulder_text(3);
    else if (id == 7) o->img = ui_prompt_tex(9);
    else o->num = ui_prompt_tex(9) != NULL;
    return 1;
}

static void update(void) {
}

const UiAdapter UI_PROMPTS = {"prompts", DEFS, (int)SDL_arraysize(DEFS), get, update};

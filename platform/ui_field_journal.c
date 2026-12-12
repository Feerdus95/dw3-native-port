/* UI theme adapter: the Digilog, the journal (theme screen "field_journal"). The patched journal (patches/src/menus/field_menu/item_list.c) pushes a
   NativeUiJournal every frame it is up (include/native_ui_field.h); the screen shows while the values keep coming, and the game's own panels are not
   drawn. The place's picture (postcards.c) is an image value, journal.picture. Bindings: docs/ui-field-menu.md, section "Digilog". */
#include <SDL3/SDL.h>
#include <stddef.h>
#include "ui_game.h"
#include "ui_int.h"
#include "platform.h"
#include "../include/native_ui_field.h"

#define SHOW_MS 80 /* a screen outlives its last push by this */
#define PIC_W 624  /* postcards.c: the frame's inside, four times over */
#define PIC_H 200

static NativeUiJournal s_j;
static Uint64 s_at;
static UiTex *s_pic;
static int s_pic_mode = -1;

void native_ui_journal(const NativeUiJournal *j) {
    s_j = *j;
    s_at = SDL_GetTicks();
}

/* The chosen entry's field as a texture of its own, remade when the field changes */
static UiTex *picture(void) {
    const SDL_Surface *s;
    int x, y;

    if (!s_j.has_picture || (s = postcard_surface(s_j.mode)) == NULL) return NULL;
    if (s_pic == NULL && (s_pic = ui_tex_new(PIC_W, PIC_H)) == NULL) return NULL;
    if (s_pic_mode != s_j.mode) {
        for (y = 0; y < PIC_H; y++) {
            const uint8_t *src = (const uint8_t *)s->pixels + (size_t)(y * s->h / PIC_H) * s->pitch;
            uint8_t *dst = s_pic->px + (size_t)y * PIC_W * 4;

            for (x = 0; x < PIC_W; x++, dst += 4) {
                SDL_memcpy(dst, src + (size_t)(x * s->w / PIC_W) * 4, 3);
                dst[3] = 255;
            }
        }
        s_pic->gen++, s_pic->dy0 = s_pic->h, s_pic->dy1 = 0; /* all of it goes up */
        s_pic_mode = s_j.mode;
    }
    return s_pic;
}

/* The key or button that turns a page (the keyboard's Q / E, the pad's shoulders) as the prompts of the rest of the menus */
static UiTex *s_key[2];
static const SDL_Surface *s_key_src[2];

static UiTex *key_img(int k) {
    SDL_Surface *s;
    unsigned *tex;
    int i;

    if (!controls_game_icon(10 + k, &s, &tex) || s == NULL || s->w != 48 || s->h != 48) return NULL;
    if (s_key[k] == NULL && (s_key[k] = ui_tex_new(48, 48)) == NULL) return NULL;
    if (s_key_src[k] != s) {
        for (i = 0; i < 48; i++) SDL_memcpy(s_key[k]->px + (size_t)i * 48 * 4, (const uint8_t *)s->pixels + (size_t)i * s->pitch, 48 * 4);
        s_key[k]->gen++, s_key[k]->dy0 = s_key[k]->h, s_key[k]->dy1 = 0;
        s_key_src[k] = s;
    }
    return s_key[k];
}

enum { K_NUM, K_STR, K_ROWS, K_PICTURE, K_HAS_PLACE, K_KEY0, K_KEY1, K_HAS_KEY0, K_HAS_KEY1 };

#define O(f) offsetof(NativeUiJournal, f)
/* name, type, min, max, what it is, how it is read, offset, stride, rows */
#define BINDINGS(X) \
    X("journal.tab", UI_T_NUM, 0, 1, "The tab: 0 active, 1 done", K_NUM, O(tab), 0, 0) \
    X("journal.title", UI_T_STR, 0, 0, "The title band, in the game's language", K_STR, O(title), 0, 0) \
    X("journal.tab_label", UI_T_STR, 0, 0, "The tab's name with its arrows", K_STR, O(tab_label), 0, 0) \
    X("journal.list_label", UI_T_STR, 0, 0, "The list's heading", K_STR, O(list_label), 0, 0) \
    X("journal.count", UI_T_NUM, 0, 99, "How many entries the tab has", K_NUM, O(count), 0, 0) \
    X("journal.page", UI_T_NUM, 1, 10, "The page shown, from 1", K_NUM, O(page), 0, 0) \
    X("journal.pages", UI_T_NUM, 1, 10, "How many pages there are", K_NUM, O(pages), 0, 0) \
    X("journal.has_prev", UI_T_NUM, 0, 1, "1: there is a page before", K_NUM, O(has_prev), 0, 0) \
    X("journal.has_next", UI_T_NUM, 0, 1, "1: there is a page after", K_NUM, O(has_next), 0, 0) \
    X("journal.row", UI_T_LIST, 0, NUJ_ROWS, "The page's entries", K_ROWS, 0, 0, 0) \
    X("journal.row[].text", UI_T_STR, 0, 0, "A story step's title, or a side quest's reward", K_STR, O(row), sizeof(s_j.row[0]), NUJ_ROWS) \
    X("journal.row[].main", UI_T_NUM, 0, 1, "1: a story step still to do", K_NUM, O(row_main), sizeof(int), NUJ_ROWS) \
    X("journal.sel", UI_T_NUM, -1, NUJ_ROWS - 1, "The entry the cursor is on, -1 none", K_NUM, O(sel), 0, 0) \
    X("journal.has_entry", UI_T_NUM, 0, 1, "1: the tab has entries, and the chosen one's bindings are set", K_NUM, O(has_entry), 0, 0) \
    X("journal.kind", UI_T_NUM, 0, 2, "The chosen entry: 0 story, 1 side quest, 2 done", K_NUM, O(kind), 0, 0) \
    X("journal.kind_label", UI_T_STR, 0, 0, "Its kind's badge text", K_STR, O(kind_label), 0, 0) \
    X("journal.name", UI_T_STR, 0, 0, "Its title", K_STR, O(name), 0, 0) \
    X("journal.place", UI_T_STR, 0, 0, "Its field's name, empty: none", K_STR, O(place), 0, 0) \
    X("journal.has_place", UI_T_NUM, 0, 1, "1: its field has a name", K_HAS_PLACE, 0, 0, 0) \
    X("journal.has_picture", UI_T_NUM, 0, 1, "1: its field's picture is there", K_NUM, O(has_picture), 0, 0) \
    X("journal.picture", UI_T_IMG, 0, 0, "Its field seen from afar, 624 x 200", K_PICTURE, 0, 0, 0) \
    X("journal.status", UI_T_NUM, 0, 2, "0 in progress, 1 done, 2 needs an item", K_NUM, O(status), 0, 0) \
    X("journal.record_label", UI_T_STR, 0, 0, "The status's heading", K_STR, O(record_label), 0, 0) \
    X("journal.status_label", UI_T_STR, 0, 0, "How it stands: in progress, completed, or the word NEEDS", K_STR, O(status_label), 0, 0) \
    X("journal.need", UI_T_STR, 0, 0, "The item it needs", K_STR, O(need), 0, 0) \
    X("journal.reward", UI_T_STR, 0, 0, "A side quest's reward item, empty: none", K_STR, O(reward), 0, 0) \
    X("journal.reward_label", UI_T_STR, 0, 0, "The reward's heading (the achievement, when done)", K_STR, O(reward_label), 0, 0) \
    X("journal.reward_icon", UI_T_NUM, 72, 99, "The reward's category icon (a frame of the menu sprites)", K_NUM, O(reward_icon), 0, 0) \
    X("journal.help1", UI_T_STR, 0, 0, "The entry's text, first line", K_STR, O(help[0]), 0, 0) \
    X("journal.help2", UI_T_STR, 0, 0, "Its second line", K_STR, O(help[1]), 0, 0) \
    X("journal.can_map", UI_T_NUM, 0, 1, "1: cross shows the entry's area on the map", K_NUM, O(can_map), 0, 0) \
    X("journal.l1", UI_T_STR, 0, 0, "The key or button of the previous page (L1 on a pad)", K_STR, O(l1), 0, 0) \
    X("journal.r1", UI_T_STR, 0, 0, "The key or button of the next page (R1 on a pad)", K_STR, O(r1), 0, 0) \
    X("journal.l1_img", UI_T_IMG, 0, 0, "Its prompt as a picture, the one of the rest of the menus", K_KEY0, 0, 0, 0) \
    X("journal.r1_img", UI_T_IMG, 0, 0, "The next page's prompt as a picture", K_KEY1, 0, 0, 0) \
    X("journal.has_l1_img", UI_T_NUM, 0, 1, "1: the previous page's prompt has a picture (else its text)", K_HAS_KEY0, 0, 0, 0) \
    X("journal.has_r1_img", UI_T_NUM, 0, 1, "1: the next page's prompt has a picture (else its text)", K_HAS_KEY1, 0, 0, 0) \
    X("journal.hint_select", UI_T_STR, 0, 0, "The foot: select", K_STR, O(hint[0]), 0, 0) \
    X("journal.hint_tabs", UI_T_STR, 0, 0, "The foot: the tabs", K_STR, O(hint[1]), 0, 0) \
    X("journal.hint_back", UI_T_STR, 0, 0, "The foot: back", K_STR, O(hint[2]), 0, 0) \
    X("journal.hint_map", UI_T_STR, 0, 0, "The foot: the map", K_STR, O(hint[3]), 0, 0)

#define DEF(name, type, lo, hi, desc, kind, off, stride, rows) {name, type, lo, hi, desc},
#define META(name, type, lo, hi, desc, kind, off, stride, rows) {kind, off, stride, rows},
static const UiBindingDef DEFS[] = {BINDINGS(DEF)};
static const struct {
    int kind;
    size_t off, stride;
    int rows;
} META[] = {BINDINGS(META)};

static int get(int id, const int idx[2], UiValue *o) {
    const char *base = (const char *)&s_j;
    int rows = META[id].rows ? META[id].rows : 1, r = idx[0] < 0 ? 0 : idx[0] >= rows ? rows - 1 : idx[0];

    o->type = DEFS[id].type == UI_T_STR || DEFS[id].type == UI_T_IMG ? DEFS[id].type : UI_T_NUM;
    switch (META[id].kind) {
    case K_NUM: o->num = *(const int *)(base + META[id].off + (size_t)r * META[id].stride); return 1;
    case K_STR: o->str = base + META[id].off + (size_t)r * META[id].stride; return 1;
    case K_ROWS: o->num = s_j.nrows; return 1;
    case K_PICTURE: o->img = picture(); return 1;
    case K_KEY0: case K_KEY1: o->img = key_img(META[id].kind - K_KEY0); return 1;
    case K_HAS_KEY0: case K_HAS_KEY1: o->num = key_img(META[id].kind - K_HAS_KEY0) != NULL; return 1;
    case K_HAS_PLACE: o->num = s_j.place[0] != 0; return 1;
    }
    return 0;
}

static void update(void) {
    ui_game_show("field_journal", SDL_GetTicks() - s_at < SHOW_MS);
}

const UiAdapter UI_FIELD_JOURNAL = {"field_journal", DEFS, (int)SDL_arraysize(DEFS), get, update};

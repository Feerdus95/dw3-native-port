/* The Saves page's panel: what each save of the card shown holds (saves.c) */
#include "launcher.h"

enum { PAD = 16, PANEL_Y = 32, LINE = 14 };

static void slot_line(const Lang *l, int k, const SlotInfo *s, char *out, int size, Uint32 *colour)
{
    char forms[96];
    int text = S_SV_NONE;
    *colour = C_TEXT;
    if (s->state != SL_OK) {
        SDL_snprintf(out, size, "%s %d   %s", l->s[S_SV_SLOT], k + 1, l->s[s->state == SL_EMPTY ? S_SV_EMPTY : S_SV_DAMAGED]);
        *colour = s->state == SL_EMPTY ? C_SOFT : C_RED;
        return;
    }
    if (s->forms == F_READY) {
        SDL_snprintf(forms, sizeof forms, l->s[S_SV_OK], s->count);
    } else {
        text = s->forms == F_STALE ? S_SV_STALE : s->forms == F_NEWER ? S_SV_NEWER : s->forms == F_BAD ? S_SV_BAD : S_SV_NONE;
        SDL_snprintf(forms, sizeof forms, "%s", l->s[text]);
    }
    *colour = s->forms == F_STALE || s->forms == F_BAD ? C_GOLD : s->forms == F_READY ? C_TEXT : C_SOFT;
    SDL_snprintf(out, size, "%s %d   %d:%02d   %s", l->s[S_SV_SLOT], k + 1, s->hours, s->minutes, forms);
}

bool saves_fits(const Lang *l, int width)
{
    static const int FORMS[] = {F_NONE, F_READY, F_STALE, F_NEWER, F_BAD};
    char line[200];
    Uint32 colour;
    for (int i = 0; i < 5; i++) {
        const SlotInfo worst = {SL_OK, FORMS[i], 66, 999, 59};
        slot_line(l, 2, &worst, line, sizeof line, &colour);
        if (text_width(line, 1) > width) {
            return false;
        }
    }
    return text_width(l->s[S_SV_NOCARD], 1) <= width;
}

void saves_draw(void)
{
    const Card *c = saves_card();
    panel(PAD, PANEL_Y, SCREEN_W - 2 * PAD, SAVE_SLOTS * LINE + 8);
    if (!c) {
        text(PAD + 8, PANEL_Y + 4 + LINE, 1, C_SOFT, L->s[S_SV_NOCARD]);
        return;
    }
    for (int k = 0; k < SAVE_SLOTS; k++) {
        char line[200];
        Uint32 colour;
        slot_line(L, k, &c->slot[k], line, sizeof line, &colour);
        text(PAD + 8, PANEL_Y + 4 + k * LINE, 1, colour, line);
    }
}

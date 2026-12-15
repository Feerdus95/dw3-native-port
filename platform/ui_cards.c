/* The prompts of the card screens (ui_cards.h): the game's own, as the keys or pad in use show them. */
#include <SDL3/SDL.h>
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

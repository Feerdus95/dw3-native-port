/* battle_quick_messages: damage and healing as numbers over the fighter that takes them, in place of the message
   (patches/src/battle/battle_mode/message.c): digits of the port's own that drop in one after another, bounce once, hold and
   fade. The game's side puts a packet in BATTLE_LAYER_FRONT's table (native.h: NATIVE_PRIM_NUMBER); the card draws it. */
#include <SDL3/SDL.h>
#include "platform.h"
#include "../include/native.h"

/* a font texel is 2 of the surface's, the outline 1 */
#define W 12
#define H 16
#define UNIT (5.0f / 6.0f) /* a surface texel, in the game's 240 lines */
#define ADVANCE (11 * UNIT)
#define FADES 3

static const char *const FONT[10] = { /* 5 x 7, a row after another */
    "01110110111101111011110111101101110", "00110011100011000110001100011011111", "01110110110001100110011001100011111",
    "11110000110001101110000110001111110", "00111010111101111011111110001100011", "11111110001111000011000111101101110",
    "01110110001111011011110111101101110", "11111000110011000110011000110001100", "01110110111101101110110111101101110",
    "01110110111101101111000110001101110",
};

static SDL_Surface *digit(int colour, int d, int fade) {
    static SDL_Surface *made[3][10][FADES];
    static const uint8_t TOP[3][3] = {{255, 255, 255}, {170, 255, 150}, {170, 235, 255}},
                         BOTTOM[3][3] = {{190, 200, 225}, {40, 200, 70}, {30, 160, 230}};
    SDL_Surface **s = &made[colour][d][fade];
    int pass, x, y;

    if (*s != NULL || (*s = SDL_CreateSurface(W, H, SDL_PIXELFORMAT_RGBA32)) == NULL) {
        return *s;
    }
    SDL_FillSurfaceRect(*s, NULL, 0);
    for (pass = 0; pass < 2; pass++) { /* every outline, then every texel over them */
        for (y = 0; y < 7; y++) {
            for (x = 0; x < 5; x++) {
                SDL_Rect r = {2 * x + pass, 2 * y + pass, pass ? 2 : 4, pass ? 2 : 4};
                uint8_t c[3] = {10, 10, 30};
                int k;

                if (FONT[d][y * 5 + x] != '1') {
                    continue;
                }
                for (k = 0; pass && k < 3; k++) {
                    c[k] = (uint8_t)(TOP[colour][k] + (BOTTOM[colour][k] - TOP[colour][k]) * y / 6);
                }
                SDL_FillSurfaceRect(*s, &r, SDL_MapSurfaceRGBA(*s, c[0], c[1], c[2], (uint8_t)(255 * (FADES - fade) / FADES)));
            }
        }
    }
    return *s;
}

/* KEY: the value (14 bits), the colour (2), its age in ticks (8). X: the number's middle; Y: its top */
void native_number_draw(unsigned key, float x, float y, float xs, int cx1, int cy1, int cx2, int cy2) {
    static unsigned tex[3][10][FADES];
    int value = key & 0x3FFF, colour = (key >> 14 & 3) % 3, age = key >> 16 & 0xFF, n, k;
    int fade = age < NATIVE_NUMBER_TICKS - 10 ? 0 : SDL_min((age - (NATIVE_NUMBER_TICKS - 10)) * FADES / 10, FADES - 1);
    char text[8];

    if (gte_widescreen() && xs == 1) {
        xs = 0.75f; /* as the effects' images: narrowed like the 3D */
    }
    n = SDL_snprintf(text, sizeof text, "%d", value);
    x -= ((n - 1) * ADVANCE + W * UNIT) * xs / 2;
    for (k = 0; k < n; k++, x += ADVANCE * xs) {
        int t = age - 3 * k, d = text[k] - '0';
        float dy = 0, u;
        SDL_Surface *s;

        if (t < 0) {
            continue;
        }
        if (t < 8) { /* falls in */
            dy = -29 * (1 - t * t / 64.0f);
        } else if (t < 16) { /* and bounces */
            u = (t - 8) / 8.0f;
            dy = -10 * 4 * u * (1 - u);
        }
        if ((s = digit(colour, d, fade)) != NULL) {
            gfx_image(s, &tex[colour][d][fade], x, y + dy, x + W * UNIT * xs, y + dy + H * UNIT, 0, cx1, cy1, cx2, cy2);
        }
    }
}

#ifndef MENU_SKIN_H
#define MENU_SKIN_H

#include <SDL3/SDL.h>

/* The options overlay's look: the game's panels (the Digilog's colours and frame,
   item_list.c.patch), so the overlay reads as one of its menus. In 320x240 units (428x240 on a wide window). */

/* A panel: the game's navy fill and its frame, the bottom-left corner cut */
void skin_panel(SDL_Renderer *r, const SDL_FRect *box);

/* The same with the field menu's black shadow (2 px, opaque) below and to the right (the skip and fast forward corners) */
void skin_panel_shadow(SDL_Renderer *r, const SDL_FRect *box);

/* A thin rule across a panel, from x0 to x1 */
void skin_rule(SDL_Renderer *r, float x0, float x1, float y);
void skin_vrule(SDL_Renderer *r, float x, float y0, float y1);

/* The chosen row's bar, with the accent mark down its left side */
void skin_row(SDL_Renderer *r, const SDL_FRect *bar);

/* The game's scroll bar (updateScrollBar): a white thumb, no track */
void skin_thumb(SDL_Renderer *r, const SDL_FRect *thumb);

/* A line of text in the game's font at x, y (the debug font's top), in the ink set last; its
   width. The debug font stands in until the game's sheets are in VRAM. */
void skin_text(SDL_Renderer *r, float x, float y, const char *s);
float skin_text_width(const char *s);

/* The font's size for skin_text: 0 the small one (FONT_STYLES[3]), 1 the field menu's (FONT_STYLES[1]) */
void skin_font(int big);

/* Text colours: the label, the dimmed label, the value, the header */
void skin_ink(SDL_Renderer *r, int which);
enum { INK_LABEL, INK_DIM, INK_HEAD, INK_VALUE, INK_NOTE, INK_OFF, INK_CHANGED, INK_TEXT2 };

/* UTF-8 in the disc's font (the accents with it) at a scale of its 14 px lines; clip: the width it is cut at, 0 whole.
   skin_wrap breaks at spaces into at most `most` lines, `step` apart (r NULL: counts alone); the lines it takes */
enum { SKIN_LINE = 14 };
void skin_utf8(SDL_Renderer *r, float x, float y, float scale, float clip, const char *s);
float skin_utf8_width(float scale, const char *s);
int skin_wrap(SDL_Renderer *r, float x, float y, float scale, float width, float step, int most, const char *s);

#endif

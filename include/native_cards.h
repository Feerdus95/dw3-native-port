/* card_rarities: a rank for each card, R, SR, SSR or UR, that all its copies share. It only changes how the card looks. The album's fusion and
   the boosters give them. GAME's own part and the rules are in engine/game/party.c, the pictures in platform/card_ranks.c, the saving in
   platform/forms.c. Plain types only: the platform includes it too. docs/card-ranks.md */
#ifndef NATIVE_CARDS_H
#define NATIVE_CARDS_H

#define NATIVE_CARD_IDS 316 /* the ids run 1..315 */
#define NATIVE_RANKED 315 /* the ones with ranks are below it: the album's (its CARD_COUNT), which leaves the last out */

enum { NCR_NONE, NCR_R, NCR_SR, NCR_SSR, NCR_UR };

/* A look to draw: NCF_CARD the rank over a card of 40 x 46 (LEVEL 0..4: a reveal's glow round it), NCF_SMALL over a folder's 32 x 32
   picture; a reveal's NCF_FLASH (LEVEL 0..12, how much of the card it covers) and NCF_RAYS (0..4, as they go out); NCF_BADGE its letters,
   24 x 11; NCF_CHIP the mark on a card that can be fused, 11 x 11, the same for any rank. VARIANT (0..7) keeps cards side by side from moving as one. NCF_NARROW: nothing past the card's right side */
enum { NCF_CARD, NCF_SMALL, NCF_FLASH, NCF_RAYS, NCF_BADGE, NCF_CHIP, NCF_NARROW = 0x2000 };
#define NATIVE_CARD_FX(kind, rank, variant, level) ((rank) | ((variant) & 7) << 3 | (level) << 6 | (kind) << 10)
#define NATIVE_CARD_FX_KIND(fx) ((fx) >> 10 & 7)

/* A reveal's steps, NATIVE_REVEAL_TICKS vsyncs each: the back (or the card as it was) turns to the rank's light in 4, which goes out over the
   card in 6 more, and its glow by the 13th */
#define NATIVE_REVEAL_TICKS 4
#define NATIVE_REVEAL_STEPS 14
static inline int native_reveal_flash(int step) { /* NCF_FLASH's level */
    return step < 0 || step > 9 ? 0 : step < 4 ? 3 * (step + 1) : 12 - 2 * (step - 3);
}
static inline int native_reveal_halo(int step) { /* NCF_CARD's */
    return step < 4 || step > 13 ? 0 : (4 * (13 - step) + 8) / 9;
}

extern int g_card_rarities;           /* card_rarities = 1 (platform/card_ranks.c) */
extern int g_card_shine;              /* card_shine = 1: the sweep over the folder editor's ranked cards (card_ranks.c) */
int native_card_rank(int card);       /* its rank, 0 with the option off */
int native_card_cost(int card);       /* the copies the next rank takes, 0 at the last one (or the option off); 4 are always left */
int native_card_fuse(int card);       /* 1: done */
int native_card_reach(int card);      /* the copies that fusing it as far as they go would take, 0: not even the next rank */
int native_card_pull(int card);       /* a booster gave it: 1 when it came with a higher rank than it had */
int native_card_spare(int card);      /* the copies that can be sold: all but one, or but those a folder has */
int native_has_boosters(void);        /* 1: the bag has one */
void native_cards_load(const unsigned char *ranks); /* NATIVE_CARD_IDS of them; NULL: a new game */
void native_cards_save(unsigned char *ranks);
#define NATIVE_CARD_KEEP 4            /* a folder holds as many of one card */

/* The game's part of drawing one: into a layer's (its id) ordering table, over what is added after it at the same depth. X, Y the card's corner,
   scales as the sprites' (0x1000: whole), about the card's middle. A primitive of three words: 0x1A000000 | fx, y << 16 | x, sy << 16 | sx */
void native_card_draw(int layer, int depth, int fx, int x, int y, int scale_x, int scale_y);

/* The card's rank as a reveal's STEP has it (NATIVE_REVEAL_STEPS or more, or less than 0: at rest), HAD until the light covers it; the same for the
   album's fusion and a booster's cards */
void native_card_show(int layer, int depth, int rank, int had, int variant, int x, int y, int step);

/* platform/card_ranks.c */
void card_fx_size(int fx, int *w, int *h, int *margin);                    /* the picture's size, and how far out of the card it begins */
int card_fx_step(void);                                                    /* 20 a second */
void card_fx_pixels(int fx, int step, unsigned char *rgba, int pitch);     /* premultiplied; alpha 0: added */
/* NARROW: how much the picture is narrowed (the 16:9 one: 0.75), which sx already carries */
void card_fx_draw(int fx, float x, float y, float sx, float sy, float narrow, int cx1, int cy1, int cx2, int cy2);

#endif

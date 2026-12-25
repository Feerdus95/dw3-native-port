/* The ranked cards' pictures (platform/card_ranks.c): the card's numbers are never covered, a loop closes, each rank and phase differs, and the
   codes hold what is put in them, and the themes' cache of them (platform/ui_cards.c) never runs out. "test_card_ranks FILE" writes the pictures raw instead, to look at. python tools/run_tests.py card_ranks */
#include "../platform/card_ranks.c"
#include "../platform/ui_cards.c"

uint64_t ui_ticks(void) { return 0; }
int gfx_image_update(const SDL_Surface *img, unsigned *tex) { return 1; }
void gfx_image(const SDL_Surface *img, unsigned *tex, float x0, float y0, float x1, float y1, int add, int cx1, int cy1, int cx2, int cy2) {}
void gfx_image_free(unsigned *tex) {}
/* what ui_cards.c asks of the port */
void (*ui_tex_freed)(UiTex *t);
UiTex *ui_tex_new(int w, int h) {
    UiTex *t = SDL_calloc(1, sizeof *t);

    t->px = SDL_calloc((size_t)w * h, 4), t->w = w, t->h = h;
    return t;
}
int controls_game_icon(int bit, SDL_Surface **img, unsigned **tex) { return 0; }
void controls_shoulder_text(int k, char *out, int size) { out[0] = 0; }

static int s_bad;
#define CHECK(x) ((x) ? 0 : (s_bad++, printf("line %d: %s\n", __LINE__, #x)))

static unsigned char s_a[MAX_H][MAX_W][4], s_b[MAX_H][MAX_W][4];

static void draw(unsigned char out[MAX_H][MAX_W][4], int fx, int step) {
    memset(out, 0, sizeof s_a);
    card_fx_pixels(fx, step, out[0][0], MAX_W * 4);
}

static int differ(int fx, int step, int fx2, int step2) {
    draw(s_a, fx, step), draw(s_b, fx2, step2);
    return memcmp(s_a, s_b, sizeof s_a) != 0;
}

int main(int argc, char **argv) {
    int rank, step, x, y, w, h, m, k;

    if (argc > 1) {
        FILE *f = fopen(argv[1], "wb");

        for (step = 0; step < LOOP; step++) {
            for (rank = NCR_R; rank <= NCR_UR; rank++) {
                draw(s_a, NATIVE_CARD_FX(NCF_CARD, rank, 0, 0), step), fwrite(s_a, 1, sizeof s_a, f);
                draw(s_a, NATIVE_CARD_FX(NCF_SMALL, rank, 0, 0), step), fwrite(s_a, 1, sizeof s_a, f);
                draw(s_a, NATIVE_CARD_FX(NCF_CARD, rank, 0, 4 - step % 5), step), fwrite(s_a, 1, sizeof s_a, f);
                draw(s_a, NATIVE_CARD_FX(NCF_RAYS, rank, 0, step % 5), step), fwrite(s_a, 1, sizeof s_a, f);
                draw(s_a, NATIVE_CARD_FX(NCF_BADGE, rank, 0, 0), step), fwrite(s_a, 1, sizeof s_a, f);
                draw(s_a, NATIVE_CARD_FX(NCF_CHIP, rank, 0, 0), step), fwrite(s_a, 1, sizeof s_a, f);
            }
        }
        fclose(f);
        return 0;
    }
    for (rank = NCR_R; rank <= NCR_UR; rank++) {
        int fx = NATIVE_CARD_FX(NCF_CARD, rank, 3, 2);

        CHECK((fx & 7) == rank && (fx >> 3 & 7) == 3 && (fx >> 6 & 15) == 2 && NATIVE_CARD_FX_KIND(fx) == NCF_CARD);
        CHECK(NATIVE_CARD_FX_KIND(NATIVE_CARD_FX(NCF_FLASH, rank, 7, 12)) == NCF_FLASH);
        for (step = 0; step < LOOP; step++) {
            draw(s_a, NATIVE_CARD_FX(NCF_CARD, rank, 0, 4), step);
            for (y = 35, k = 0; y < 43; y++) { /* the AP and HP, or the kind's mark */
                for (x = 5; x < 35; x++) {
                    k += s_a[y + MARGIN][x + MARGIN][0] + s_a[y + MARGIN][x + MARGIN][1] + s_a[y + MARGIN][x + MARGIN][2] + s_a[y + MARGIN][x + MARGIN][3];
                }
            }
            CHECK(k == 0);
            draw(s_a, NATIVE_CARD_FX(NCF_CARD, rank, 0, 4) | NCF_NARROW, step);
            for (y = 0, k = 0; y < MAX_H; y++) {
                for (x = MARGIN + 43; x < MAX_W; x++) {
                    k += s_a[y][x][3];
                }
            }
            CHECK(k == 0);
        }
        CHECK(!differ(NATIVE_CARD_FX(NCF_CARD, rank, 0, 0), 0, NATIVE_CARD_FX(NCF_CARD, rank, 0, 0), LOOP));
        CHECK(differ(NATIVE_CARD_FX(NCF_CARD, rank, 0, 0), 0, NATIVE_CARD_FX(NCF_CARD, rank, 0, 0), 12));
        CHECK(differ(NATIVE_CARD_FX(NCF_CARD, rank, 0, 0), 0, NATIVE_CARD_FX(NCF_CARD, rank, 1, 0), 0));
        CHECK(rank == NCR_UR || differ(NATIVE_CARD_FX(NCF_CARD, rank, 0, 0), 6, NATIVE_CARD_FX(NCF_CARD, rank + 1, 0, 0), 6));
    }
    draw(s_a, 0, 0);
    for (y = 0, k = 0; y < MAX_H; y++) {
        for (x = 0; x < MAX_W; x++) {
            k += s_a[y][x][0] + s_a[y][x][3];
        }
    }
    CHECK(k == 0);
    card_fx_size(NATIVE_CARD_FX(NCF_RAYS, 1, 0, 0), &w, &h, &m);
    CHECK(w <= MAX_W && h <= MAX_H && m == RAYS_MARGIN);
    CHECK(native_reveal_flash(3) == 12 && native_reveal_flash(9) == 0 && native_reveal_halo(4) == 4 && native_reveal_halo(13) == 0);
    for (rank = NCR_R; rank <= NCR_UR; rank++) { /* more pictures of other sizes than the cache holds, as the album leaves it */
        for (k = 0; k < 8; k++) {
            for (step = 0; step < 3; step++) {
                CHECK(ui_card_fx(NATIVE_CARD_FX(NCF_CARD, rank, k, step)) != NULL);
            }
        }
    }
    for (k = 0; k < 40; k++) { /* then a folder's cards */
        UiTex *t = ui_card_fx(NATIVE_CARD_FX(NCF_SMALL, NCR_R + k % 4, k, 0));

        CHECK(t != NULL && t->w == 32 && t->h == 32);
    }
    printf(s_bad ? "%d FAILED\n" : "card_ranks: OK\n", s_bad);
    return s_bad != 0;
}

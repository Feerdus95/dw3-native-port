/* The memory card's extra-form areas end to end (platform/memcard.c + forms.c), the way the game reads and writes a save: a
   sector (128 bytes) a call. A scratch card in a temp folder; nothing of the player's is touched. Run from build/:
   i686-w64-mingw32-clang -I<SDL>/include -I../platform ../tools/test_memcard_forms.c ../platform/memcard.c ../platform/forms.c -L<SDL>/lib -lSDL3 -o test_memcard_forms.exe && ./test_memcard_forms.exe */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "../include/native_forms.h"
#include "../include/native_dw3x.h"
#include "../include/native.h"

int g_log;
static char s_dir[600];
const char *data_dir(void) { return s_dir; }

/* main/game/partner.c's (B's), not linked here: the extra a save writes is the test's */
static NativeExtra s_snap;
void native_extra_snapshot(void) { native_extra_set(&s_snap); }
const char *native_form_name(unsigned identity) { return identity == 0x80000001u ? "Flamedramon" : NULL; }

long MemCardReadFile(long chan, const char *file, void *adrs, long ofs, long bytes);
long MemCardWriteFile(long chan, const char *file, void *adrs, long ofs, long bytes);
long MemCardCreateFile(long chan, const char *file, long blocks);
long MemCardFormat(long chan);
long MemCardSync(long mode, long *cmds, unsigned long *result);
void MemCardInit(long val);

#define FILE_NAME "BESLES-03936DMW3"
#define SLOT(k) (0x300 + (k) * 0x2700)

/* a section a sector at a time, as readSave / writeSave */
static void io(int write, int slot, uint8_t *buf) {
    long ofs;

    for (ofs = 0; ofs < 0x2700; ofs += 128) {
        long cmd, r;
        unsigned long res;
        if (write) MemCardWriteFile(0, FILE_NAME, buf + ofs, SLOT(slot) + ofs, 128);
        else MemCardReadFile(0, FILE_NAME, buf + ofs, SLOT(slot) + ofs, 128);
        r = MemCardSync(0, &cmd, &res);
        assert(r == 1 && res == 0);
    }
}

static void card_bytes(uint8_t *out) {
    char path[700];
    FILE *f;

    snprintf(path, sizeof path, "%s/../saves/card1.mcd", s_dir);
    f = fopen(path, "rb");
    assert(f && fread(out, 0x20000, 1, f) == 1);
    fclose(f);
}

static void side_remove(const char *rel) {
    char path[700];

    snprintf(path, sizeof path, "%s/../saves/%s", s_dir, rel);
    SDL_RemovePath(path);
}

/* a file of the saves folder whole (SDL_free it) */
static uint8_t *saves_file(const char *rel, size_t *size) {
    char path[700];

    snprintf(path, sizeof path, "%s/../saves/%s", s_dir, rel);
    return SDL_LoadFile(path, size);
}

static void saves_put(const char *rel, const void *d, size_t size) {
    char path[700];

    snprintf(path, sizeof path, "%s/../saves/%s", s_dir, rel);
    assert(SDL_SaveFile(path, d, size));
}

/* the side file's sections of SLOT for the save CRC (TAG, or any when NULL) */
static int sections(const uint8_t *d, size_t n, int slot, uint32_t crc, const char *tag) {
    Dw3xSection s;
    size_t pos = DW3X_HEADER;
    int c = 0;

    while (dw3x_next(d, n, &pos, &s) == DW3X_SECTION) {
        c += s.slot == slot && s.slot_crc == crc && (tag == NULL || !memcmp(s.tag, tag, 4));
    }
    return c;
}

/* whether the saves folder's REL holds D (N bytes) */
static int file_is(const char *rel, const void *d, size_t n) {
    size_t size;
    uint8_t *got = saves_file(rel, &size);
    int same = got && size == n && memcmp(got, d, n) == 0;

    SDL_free(got);
    return same;
}

static int exists(const char *rel) {
    char path[700];

    snprintf(path, sizeof path, "%s/../saves/%s", s_dir, rel);
    return SDL_GetPathInfo(path, NULL);
}

/* the file's 4 blocks in the card image: block b of the file's chain */
static int file_ofs(const uint8_t *card, long ofs) {
    int b;

    for (b = 1; b < 16; b++) {
        if (card[b * 0x80] == 0x51 && strncmp((const char *)card + b * 0x80 + 10, FILE_NAME, 20) == 0) {
            long k = ofs / 0x2000;
            while (k-- > 0) {
                int n = card[b * 0x80 + 8] | card[b * 0x80 + 9] << 8;
                b = n + 1;
            }
            return b * 0x2000 + (int)(ofs % 0x2000);
        }
    }
    assert(!"file not found");
    return 0;
}

int main(void) {
    static uint8_t data[3][0x2700], got[0x2700], card[0x20000], before[0x20000];
    NativeForm f, g;
    unsigned ids[8];
    int i, k;
    const char *tmp = SDL_GetPrefPath("dw3test", "forms");

    snprintf(s_dir, sizeof s_dir, "%sdata", tmp);
    SDL_CreateDirectory(s_dir);
    {
        char p[700];
        snprintf(p, sizeof p, "%s/../saves/card1.mcd", s_dir);
        SDL_RemovePath(p);
        snprintf(p, sizeof p, "%s/../saves/card1.pre-dw3x.mcd", s_dir);
        SDL_RemovePath(p);
        snprintf(p, sizeof p, "%s/../saves/card1.pre-stale.1.mcd", s_dir);
        SDL_RemovePath(p);
        snprintf(p, sizeof p, "%s/../saves/card1.pre-stale.mcd", s_dir);
        SDL_RemovePath(p);
        side_remove("card1.dw3x");
        side_remove("card1.dw3x.bad");
        side_remove("card1.dw3x.tmp");
        side_remove("card1.dw3x.bad.1");
        side_remove("card1.dw3x.bad.2");
        side_remove("card1.pre-stale.dw3x");
        side_remove("card1.pre-stale.1.dw3x");
        side_remove("card1.pre-stale.2.dw3x");
    }
    for (k = 0; k < 3; k++) for (i = 0; i < 0x2700; i++) data[k][i] = (uint8_t)(i * 7 + k * 31 + 1);

    /* a new card, a save file of 4 blocks, as the game makes it, its slots written the old way (no areas: tail zeroed) */
    MemCardInit(0);
    assert(MemCardCreateFile(0, FILE_NAME, 4) == 0);
    native_forms_reset();
    assert(!exists("card1.pre-dw3x.mcd"));
    io(1, 0, data[0]);
    assert(exists("card1.pre-dw3x.mcd")); /* the card as it was, kept before the first area */
    card_bytes(card);
    assert(memcmp(card + file_ofs(card, 0x7800), "DW3X", 4) == 0);                  /* slot 0 has an area (empty) */
    assert(card[file_ofs(card, 0x7800 + 680)] == 0);                                /* slot 1's isn't written */
    assert(!exists("card1.mcd.tmp"));                                               /* the rename left nothing behind */

    /* slot 1 saved with two forms; the game's section is as the game wrote it, slot 0's area untouched */
    f = (NativeForm){.identity = 471, .exp = 5000, .skills = 0x1234, .partner = 2, .level = 33};
    native_form_set(&f);
    f = (NativeForm){.identity = 471, .exp = 70, .skills = 5, .partner = 5, .level = 7};
    native_form_set(&f);
    card_bytes(before);
    io(1, 1, data[1]);
    card_bytes(card);
    for (i = 0; i < 0x2700; i++) assert(card[file_ofs(card, SLOT(1) + i)] == data[1][i]);
    for (i = 0; i < 680; i++) assert(card[file_ofs(card, 0x7800 + i)] == before[file_ofs(before, 0x7800 + i)]);
    for (i = 0; i < 0x2700; i++) assert(card[file_ofs(card, SLOT(0) + i)] == data[0][i]);

    /* loading slot 1 gives those forms, loading slot 2 (never saved: no area) gives none, loading slot 0 none */
    native_forms_reset();
    io(0, 1, got);
    assert(memcmp(got, data[1], sizeof got) == 0);
    assert(!native_form_get(2, 471, &g)); /* staged only: the game's slot isn't in GAME yet */
    native_forms_commit();
    assert(native_form_get(2, 471, &g) && g.level == 33 && g.exp == 5000 && g.skills == 0x1234);
    assert(native_form_get(5, 471, &g) && g.level == 7);
    io(0, 2, got);
    native_forms_commit();
    assert(native_form_list(2, ids, 8) == 0);
    io(0, 0, got);
    native_forms_commit();
    assert(native_form_list(5, ids, 8) == 0);

    /* the card is read again from the disk: the same */
    native_forms_reset();
    MemCardInit(0);
    io(0, 1, got);
    native_forms_commit();
    assert(native_form_get(2, 471, &g) && g.exp == 5000);

    /* slot 1 saved since by something that doesn't know the areas (the original game, an emulator, an imported card): its forms
       belong to another save and aren't loaded, and the card is kept as it was before they are replaced */
    {
        static uint8_t kept[0x20000], changed[0x20000];
        char p[700];
        FILE *fp;

        card_bytes(kept);
        memcpy(changed, kept, sizeof changed);
        changed[file_ofs(changed, SLOT(1) + 10)] ^= 0x5A;
        snprintf(p, sizeof p, "%s/../saves/card1.mcd", s_dir);
        fp = fopen(p, "wb");
        assert(fp && fwrite(changed, sizeof changed, 1, fp) == 1);
        fclose(fp);
        MemCardInit(0);
        native_forms_reset();
        assert(!exists("card1.pre-stale.mcd"));
        io(0, 1, got);
        assert(exists("card1.pre-stale.mcd"));
        /* saved again by something else: the first copy is kept beside the new one; the same card again makes no more */
        changed[file_ofs(changed, SLOT(1) + 11)] ^= 0x33;
        snprintf(p, sizeof p, "%s/../saves/card1.mcd", s_dir);
        fp = fopen(p, "wb");
        assert(fp && fwrite(changed, sizeof changed, 1, fp) == 1);
        fclose(fp);
        MemCardInit(0);
        native_forms_reset();
        assert(!exists("card1.pre-stale.1.mcd"));
        io(0, 1, got);
        assert(exists("card1.pre-stale.1.mcd") && !exists("card1.pre-stale.2.mcd"));
        MemCardInit(0);
        native_forms_reset();
        io(0, 1, got);
        assert(!exists("card1.pre-stale.2.mcd"));
        snprintf(p, sizeof p, "%s/../saves/card1.pre-stale.1.mcd", s_dir);
        SDL_RemovePath(p);
        native_forms_commit();
        assert(native_form_list(2, ids, 8) == 0 && native_form_list(5, ids, 8) == 0);
        snprintf(p, sizeof p, "%s/../saves/card1.pre-stale.mcd", s_dir);
        SDL_RemovePath(p);
        snprintf(p, sizeof p, "%s/../saves/card1.mcd", s_dir);
        fp = fopen(p, "wb");
        assert(fp && fwrite(kept, sizeof kept, 1, fp) == 1);
        fclose(fp);
        MemCardInit(0); /* the card as it was */
        native_forms_reset();
        io(0, 1, got);
        native_forms_commit();
        assert(native_form_get(2, 471, &g) && g.exp == 5000);
    }

    /* a card from before the areas (tail 0xFF, as a PSX's), read: the card is kept as it was; saved: the game's bytes as written */
    {
        long ofs;
        uint8_t ff[128];
        char p[700];

        memset(ff, 0xFF, sizeof ff);
        side_remove("card1.dw3x"); /* nor a side file */
        for (ofs = 0x7800; ofs < 0x8000; ofs += 128) MemCardWriteFile(0, FILE_NAME, ff, ofs, 128); /* a tail write isn't a slot's: no hook */
        snprintf(p, sizeof p, "%s/../saves/card1.pre-dw3x.mcd", s_dir);
        SDL_RemovePath(p);
        native_forms_reset();
        io(0, 1, got);
        assert(exists("card1.pre-dw3x.mcd"));
        native_forms_commit();
        assert(native_form_list(2, ids, 8) == 0);
        f = (NativeForm){.identity = 471, .exp = 3, .skills = 4, .partner = 1, .level = 2};
        native_form_set(&f);
        io(1, 1, data[1]);
        card_bytes(card);
        assert(memcmp(card + file_ofs(card, 0x7800 + 680), "DW3X", 4) == 0);
    }

    /* an area that's not ours is left as it is, the save goes on */
    {
        uint8_t other[128];
        uint8_t t[128];

        memset(other, 0xFF, sizeof other);
        memcpy(other, "XYZZY", 5);
        MemCardWriteFile(0, FILE_NAME, other, 0x7800 + 1408, 128); /* inside slot 2's area (1360-2039) */
        io(1, 2, data[2]);
        card_bytes(card);
        assert(memcmp(card + file_ofs(card, 0x7800 + 1408), "XYZZY", 5) == 0);
        assert(memcmp(card + file_ofs(card, 0x7800 + 1360), "DW3X", 4) != 0); /* no area was written over it */
        for (i = 0; i < 0x2700; i++) assert(card[file_ofs(card, SLOT(2) + i)] == data[2][i]);
        (void)t;
    }

    /* --- the side file, saves/card1.dw3x --- */
    {
        static uint8_t kept[0x20000], changed_card[0x20000];
        uint8_t *side, *side2;
        size_t size, size2;
        char p[700];
        FILE *fp;

        /* every save above wrote it: a form a mod's identity names lives only there, and comes back with its choices and gauges */
        assert(exists("card1.dw3x") && !exists("card1.dw3x.tmp"));
        /* the game's own layer writes a slot's save in one call, 0x26C4 bytes: it ends short of the slot's 0x2700 */
        side_remove("card1.dw3x");
        MemCardWriteFile(0, FILE_NAME, data[1], SLOT(1), 0x26C4);
        {
            long c2;
            unsigned long r2;
            assert(MemCardSync(0, &c2, &r2) == 1 && r2 == 0);
        }
        assert(exists("card1.dw3x"));
        native_forms_reset();
        f = (NativeForm){.identity = 471, .exp = 5000, .skills = 0x1234, .partner = 2, .level = 33};
        native_form_set(&f);
        f = (NativeForm){.identity = 0x80000001u, .exp = 77, .skills = 1, .partner = 2, .level = 10};
        native_form_set(&f);
        f = (NativeForm){.identity = 0x80000002u, .exp = 1, .skills = 0, .partner = 4, .level = 3}; /* a mod not installed: kept */
        native_form_set(&f);
        memset(&s_snap, 0, sizeof s_snap);
        s_snap.gauge[0] = 1000, s_snap.gauge[3] = 250;
        s_snap.sel[2][1] = 0x80000001u, s_snap.battle[2] = 0x80000001u;
        io(1, 1, data[1]);
        native_forms_reset();
        MemCardInit(0);
        io(0, 1, got);
        native_forms_commit();
        {
            NativeExtra e;

            native_extra_get(&e);
            assert(e.gauge[0] == 1000 && e.gauge[3] == 250 && e.sel[2][1] == 0x80000001u && e.battle[2] == 0x80000001u);
        }
        assert(native_form_get(2, 0x80000001u, &g) && g.level == 10 && g.exp == 77);
        assert(native_form_get(4, 0x80000002u, &g) && g.level == 3);
        assert(native_form_get(2, 471, &g) && g.exp == 5000);
        side = saves_file("card1.dw3x", &size);
        assert(side && size > 16 && memcmp(side, "DW3F", 4) == 0);
        for (i = 0; i + 11 <= (int)size && memcmp(side + i, "Flamedramon", 11) != 0; i++) {}
        assert(i + 11 <= (int)size); /* the names, for a launcher without the mod */
        SDL_free(side);
        /* the area still has 471 for an older port, and only it */
        card_bytes(card);
        assert(memcmp(card + file_ofs(card, 0x7800 + 680), "DW3X", 4) == 0 && card[file_ofs(card, 0x7800 + 680 + 6)] == 1);

        /* a newer card with an older side file can't happen, the side file goes first: a new side file with the card from before
           the save (a cut between the two) loads the generation the card's save had */
        card_bytes(kept);
        data[1][100] ^= 0x77;
        f = (NativeForm){.identity = 0x80000001u, .exp = 99, .skills = 1, .partner = 2, .level = 11};
        native_form_set(&f);
        io(1, 1, data[1]);
        snprintf(p, sizeof p, "%s/../saves/card1.mcd", s_dir);
        fp = fopen(p, "wb");
        assert(fp && fwrite(kept, sizeof kept, 1, fp) == 1);
        fclose(fp);
        MemCardInit(0);
        native_forms_reset();
        io(0, 1, got);
        native_forms_commit();
        assert(native_form_get(2, 0x80000001u, &g) && g.level == 10);
        data[1][100] ^= 0x77; /* the card's save again: written back, with the level 11 one */
        f = (NativeForm){.identity = 0x80000001u, .exp = 99, .skills = 1, .partner = 2, .level = 11};
        native_form_set(&f);
        io(1, 1, data[1]);

        /* a .tmp left by a cut while writing the side file is ignored, and goes with the next save */
        saves_put("card1.dw3x.tmp", "half a fi", 9);
        native_forms_reset();
        MemCardInit(0);
        io(0, 1, got);
        native_forms_commit();
        assert(native_form_get(2, 0x80000001u, &g) && g.level == 11);
        io(1, 1, data[1]);
        assert(!exists("card1.dw3x.tmp"));

        /* a side file of a newer version: not read, never written over */
        side = saves_file("card1.dw3x", &size);
        assert(side);
        side[4] = 2;
        {
            uint32_t c = 0xFFFFFFFFu;
            int b, j;
            for (j = 0; j < 12; j++) for (c ^= side[j], b = 0; b < 8; b++) c = c >> 1 ^ (0xEDB88320u & -(c & 1));
            c = ~c;
            memcpy(side + 12, &c, 4);
        }
        saves_put("card1.dw3x", side, size);
        native_forms_reset();
        io(0, 1, got);
        native_forms_commit();
        assert(!native_form_get(2, 0x80000001u, &g)); /* the area's 471 only */
        assert(native_form_get(2, 471, &g));
        io(1, 1, data[1]);
        side2 = saves_file("card1.dw3x", &size2);
        assert(side2 && size2 == size && memcmp(side, side2, size) == 0);
        SDL_free(side2);
        SDL_free(side);

        /* a damaged one is kept aside, the last three different ones (card1.dw3x.bad, .bad.1, .bad.2), and a new one written */
        saves_put("card1.dw3x", "junk one", 8);
        io(1, 1, data[1]);
        assert(file_is("card1.dw3x.bad", "junk one", 8));
        side = saves_file("card1.dw3x", &size);
        assert(side && memcmp(side, "DW3F", 4) == 0);
        SDL_free(side);
        saves_put("card1.dw3x", "junk two", 8);
        io(1, 1, data[1]);
        assert(file_is("card1.dw3x.bad", "junk two", 8) && file_is("card1.dw3x.bad.1", "junk one", 8));
        saves_put("card1.dw3x", "junk two", 8); /* the same again: no more copies */
        io(1, 1, data[1]);
        assert(!exists("card1.dw3x.bad.2"));
        native_forms_reset();
        io(0, 1, got);
        native_forms_commit();
        assert(native_form_get(2, 471, &g));

        /* a write of the side file that fails (its .tmp can't be made) leaves it as it was and the card is saved; the next save
           keeps that generation (the newest the file has for the slot), and the file as it was before, as card1.pre-stale.dw3x */
        {
            uint32_t x, y, z;
            uint8_t *before;
            size_t before_size;

            f = (NativeForm){.identity = 0x80000005u, .exp = 5, .skills = 0, .partner = 1, .level = 5};
            native_form_set(&f);
            io(1, 1, data[1]);
            x = native_slot_crc(data[1]);
            snprintf(p, sizeof p, "%s/../saves/card1.dw3x.tmp", s_dir);
            assert(SDL_CreateDirectory(p));
            data[1][200] ^= 1;
            y = native_slot_crc(data[1]);
            io(1, 1, data[1]);
            SDL_RemovePath(p);
            card_bytes(card);
            assert(card[file_ofs(card, SLOT(1) + 200)] == data[1][200]); /* the card is saved all the same */
            before = saves_file("card1.dw3x", &before_size);
            assert(before && sections(before, before_size, 1, x, "FORM") == 1 && sections(before, before_size, 1, y, NULL) == 0);
            assert(!exists("card1.pre-stale.dw3x"));
            data[1][201] ^= 1;
            z = native_slot_crc(data[1]);
            io(1, 1, data[1]);
            side = saves_file("card1.dw3x", &size);
            assert(side && sections(side, size, 1, x, "FORM") == 1 && sections(side, size, 1, z, "FORM") == 1);
            SDL_free(side);
            assert(file_is("card1.pre-stale.dw3x", before, before_size));
            SDL_free(before);

            /* stale again, with another file: a second copy; the same file stale again: none more */
            {
                static uint8_t kept_card[0x20000];
                uint8_t *kept_side;
                size_t kept_size;

                card_bytes(changed_card);
                changed_card[file_ofs(changed_card, SLOT(1) + 10)] ^= 0x5A; /* saved since by something else */
                snprintf(p, sizeof p, "%s/../saves/card1.mcd", s_dir);
                fp = fopen(p, "wb");
                assert(fp && fwrite(changed_card, sizeof changed_card, 1, fp) == 1);
                fclose(fp);
                MemCardInit(0);
                memcpy(kept_card, changed_card, sizeof kept_card);
                kept_side = saves_file("card1.dw3x", &kept_size);
                io(1, 1, data[1]);
                assert(exists("card1.pre-stale.1.dw3x") && file_is("card1.pre-stale.dw3x", kept_side, kept_size));
                fp = fopen(p, "wb");
                assert(fp && fwrite(kept_card, sizeof kept_card, 1, fp) == 1);
                fclose(fp);
                saves_put("card1.dw3x", kept_side, kept_size);
                MemCardInit(0);
                io(1, 1, data[1]);
                assert(!exists("card1.pre-stale.2.dw3x"));
                SDL_free(kept_side);
            }
            native_forms_reset();
            io(0, 1, got);
            native_forms_commit();
            assert(native_form_get(1, 0x80000005u, &g) && g.level == 5);
        }
    }

    /* the save screen's pages: a page nobody has saved to has the game's file with no saves and is not on disk until a write,
       what is saved there stays off card1, the screen opens on the page written last, and slot 2 is card2 */
    {
        static uint8_t one[0x20000], two[0x20000];
        uint8_t summary[128] = {0}, empty[128] = {0};
        long cmd;
        unsigned long res;

        side_remove("card1-5.mcd"); /* an earlier run's */
        side_remove("card1-5.dw3x");
        side_remove("card2.mcd");
        memcpy(summary + 4, "DMW3", 4);
        MemCardWriteFile(0, FILE_NAME, summary, 0x200, 128);
        assert(MemCardSync(0, &cmd, &res) == 1 && res == 0);
        card_bytes(one);
        native_card_step(0, -1);
        assert(native_card_page(0) == NATIVE_CARD_PAGES - 1);
        MemCardReadFile(0, FILE_NAME, summary, 0x200, 128);
        assert(MemCardSync(0, &cmd, &res) == 1 && res == 0 && memcmp(summary, empty, 128) == 0);
        assert(!exists("card1-5.mcd"));
        SDL_Delay(20); /* a later time than card1's */
        io(1, 0, data[0]);
        assert(exists("card1-5.mcd"));
        card_bytes(two);
        assert(memcmp(one, two, sizeof one) == 0);
        native_card_step(0, 1);
        assert(native_card_page(0) == 0);
        native_card_open(0);
        assert(native_card_page(0) == NATIVE_CARD_PAGES - 1);
        MemCardReadFile(0x10, FILE_NAME, summary, 0x200, 128);
        assert(MemCardSync(0, &cmd, &res) == 1 && res == 0 && !exists("card2.mcd"));
    }

    /* a card that can't be written (a folder where its .tmp goes): the write says so and changes nothing, in memory either; once it
       can, the same write goes in */
    {
        static uint8_t was[0x20000], now[0x20000];
        uint8_t junk[128], back[128];
        char p[700];
        long cmd;
        unsigned long res;

        MemCardReadFile(0, FILE_NAME, back, SLOT(0), 128); /* card1 again */
        MemCardSync(0, &cmd, &res);
        native_card_step(0, 1);
        assert(native_card_page(0) == 0);
        card_bytes(was);
        memset(junk, 0x77, sizeof junk);
        snprintf(p, sizeof p, "%s/../saves/card1.mcd.tmp", s_dir);
        assert(SDL_CreateDirectory(p));
        MemCardWriteFile(0, FILE_NAME, junk, SLOT(0) + 256, 128);
        assert(MemCardSync(0, &cmd, &res) == 1 && res == 2);
        MemCardReadFile(0, FILE_NAME, back, SLOT(0) + 256, 128);
        assert(MemCardSync(0, &cmd, &res) == 1 && res == 0 && memcmp(back, junk, 128) != 0);
        assert(MemCardFormat(0) == 2 && MemCardCreateFile(0, "OTHER", 1) == 2);
        card_bytes(now);
        assert(memcmp(was, now, sizeof was) == 0);
        /* a whole save that fails (the game tries three times) leaves the slot's old save with its extra forms, side file and all */
        {
            unsigned old_exp;

            native_forms_reset();
            io(0, 1, got);
            native_forms_commit();
            f = (NativeForm){.identity = 0x80000001u, .exp = 4321, .skills = 1, .partner = 3, .level = 21};
            native_form_set(&f);
            assert(SDL_RemovePath(p));
            io(1, 1, data[1]);
            assert(SDL_CreateDirectory(p));
            f.exp = 9999;
            native_form_set(&f);
            memcpy(got, data[1], sizeof got);
            got[100] ^= 0x55;
            for (i = 0; i < 3; i++) {
                MemCardWriteFile(0, FILE_NAME, got, SLOT(1), 0x26C4);
                assert(MemCardSync(0, &cmd, &res) == 1 && res == 2);
            }
            native_forms_reset();
            MemCardInit(0);
            io(0, 1, got);
            native_forms_commit();
            assert(memcmp(got, data[1], 0x26C4) == 0);
            old_exp = native_form_get(3, 0x80000001u, &g) ? g.exp : 0;
            assert(old_exp == 4321);
        }
        SDL_RemovePath(p);
        MemCardWriteFile(0, FILE_NAME, junk, SLOT(0) + 256, 128);
        assert(MemCardSync(0, &cmd, &res) == 1 && res == 0);
        card_bytes(now);
        assert(memcmp(now + file_ofs(now, SLOT(0) + 256), junk, 128) == 0);
    }

    /* a card file cut short: no card to the game, left as it is until the player formats it, and kept then; the next one beside it */
    {
        static uint8_t whole[0x20000];
        int n;

        side_remove("card1.damaged.mcd");
        side_remove("card1.damaged.1.mcd");
        card_bytes(whole);
        for (n = 0; n < 2; n++) {
            size_t cut = 70000 + n;
            long cmd;
            unsigned long res;

            saves_put("card1.mcd", whole, cut);
            MemCardInit(0);
            MemCardReadFile(0, FILE_NAME, got, SLOT(0), 128);
            assert(MemCardSync(0, &cmd, &res) == 1 && res == 4); /* unformatted */
            assert(file_is("card1.mcd", whole, cut) && !exists(n ? "card1.damaged.1.mcd" : "card1.damaged.mcd"));
            assert(MemCardFormat(0) == 0 && MemCardCreateFile(0, FILE_NAME, 4) == 0);
            assert(file_is(n ? "card1.damaged.1.mcd" : "card1.damaged.mcd", whole, cut));
        }
        assert(!exists("card1.damaged.2.mcd"));
        saves_put("card1.mcd", whole, 100); /* put back while the game runs: read again */
        MemCardInit(0);
        saves_put("card1.mcd", whole, sizeof whole);
        MemCardReadFile(0, FILE_NAME, got, SLOT(0), 128);
        {
            long cmd;
            unsigned long res;
            assert(MemCardSync(0, &cmd, &res) == 1 && res == 0 && memcmp(got, whole + file_ofs(whole, SLOT(0)), 128) == 0);
        }
        side_remove("card1.damaged.mcd");
        side_remove("card1.damaged.1.mcd");
    }

    printf("test_memcard_forms: ok\n");
    return 0;
}

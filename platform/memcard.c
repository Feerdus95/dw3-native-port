/* libmcrd over a raw 128 KB card image (saves/card1.mcd, next to data/, the
   same .mcd format as emulators). Commands finish at once: the one result
   waits for MemCardSync. Two slots (chan 0x00 and 0x10) of NATIVE_CARD_PAGES cards each, the
   save screen's pages (native_cardname.h). */
#define NATIVE_CARD_NAMES
#include <io.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "../include/native_forms.h"
#include "../include/native_dw3x.h"
#include "../include/native.h"

#define CARD_SIZE 0x20000
#define BLOCK 0x2000
#define FRAME 0x80

enum { ERR_NONE, ERR_NO_CARD, ERR_INVALID, ERR_NEW, ERR_UNFORMATTED, ERR_NO_FILE, ERR_EXISTS, ERR_FULL };

/* the kernel's DIRENTRY (the game's CardDirEntry) */
typedef struct DirEntry {
    char name[20];
    int32_t attr, size;
    struct DirEntry *next;
    int32_t head;
    char system[4];
} DirEntry;

static uint8_t s_card[CARD_SIZE];
static char s_path[1100], s_side[1100]; /* the card, and the extra forms' side file (forms.c) */
static char s_name[64] = "card1";        /* the loaded card's, in saves/, without .mcd */
static int s_page[2];                    /* each slot's card among its NATIVE_CARD_PAGES */
int g_card_step;                         /* native.h */
SAVED static long s_cmd, s_result;
SAVED static int s_pending;

static int s_foreign;      /* the loaded card's file is there but isn't a card (cut short, damaged, or it didn't open) */
static uint8_t *s_before;  /* the card as it was before the change under way (malloc'd: the image stays under 16 MB) */

/* D whole in PATH: to a file beside, on the disk before it is renamed over it, so that a crash, a full disk or a power cut
   leaves the one before, not half of this one */
static int put_file(const char *path, const uint8_t *d, size_t size) {
    char tmp[1110];
    FILE *f;

    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    f = fopen(tmp, "wb");
    if (f != NULL) {
        int wrote = fwrite(d, 1, size, f) == size && fflush(f) == 0 && _commit(_fileno(f)) == 0;

        if (fclose(f) == 0 && wrote && SDL_RenamePath(tmp, path)) {
            return 1;
        }
        SDL_RemovePath(tmp);
    }
    return 0;
}

/* The file that isn't a card kept as <card>.damaged.mcd (.damaged.1.mcd, ... when there's one), before the card is written over it */
static int keep_foreign(void) {
    char bk[1110];
    int i;

    snprintf(bk, sizeof bk, "%s/../saves/%s.damaged.mcd", data_dir(), s_name);
    for (i = 1; SDL_GetPathInfo(bk, NULL); i++) {
        snprintf(bk, sizeof bk, "%s/../saves/%s.damaged.%d.mcd", data_dir(), s_name, i);
    }
    if (!SDL_CopyFile(s_path, bk)) {
        SDL_RemovePath(bk);
        LOG("memcard: %s can't be copied, so it isn't written over", s_path);
        return 0;
    }
    LOG("memcard: %s, which isn't a card, is kept as %s", s_path, bk);
    return 1;
}

/* 1 once the card is on the disk */
static int save_card(void) {
    if (s_foreign && !keep_foreign()) {
        return 0;
    }
    s_foreign = 0;
    if (put_file(s_path, s_card, CARD_SIZE)) {
        return 1;
    }
    LOG("memcard: can't write %s", s_path);
    return 0;
}

/* A change of the card: its start, and its end with the change's result R, which is the command's. The card in memory is never
   ahead of the file: when it can't be written the change is undone and the game told (its "Cannot access Memory Card") */
static void change_begin(void) {
    if (s_before == NULL) {
        s_before = malloc(CARD_SIZE);
    }
    if (s_before != NULL) {
        memcpy(s_before, s_card, CARD_SIZE);
    }
}

static long change_end(long r) {
    if (r == ERR_NONE && !save_card()) {
        r = ERR_INVALID;
    }
    if (r != ERR_NONE && s_before != NULL) {
        memcpy(s_card, s_before, CARD_SIZE);
    }
    return r;
}

static uint8_t *dir(int block) {
    return &s_card[block * FRAME];
}

static void dir_checksum(uint8_t *d) {
    uint8_t x = 0;
    int i;

    for (i = 0; i < FRAME - 1; i++) {
        x ^= d[i];
    }
    d[FRAME - 1] = x;
}

static int formatted(void) {
    return s_card[0] == 'M' && s_card[1] == 'C';
}

/* the first block of `name`, or 0 */
static int find_file(const char *name) {
    int b;

    for (b = 1; b < 16; b++) {
        if (dir(b)[0] == 0x51 && strncmp((char *)dir(b) + 10, name, 20) == 0) {
            return b;
        }
    }
    return 0;
}

static int next_block(int b) {
    uint16_t n = (uint16_t)(dir(b)[8] | dir(b)[9] << 8);

    return n == 0xFFFF ? 0 : n + 1;
}

/* copies `bytes` at `ofs` of a file to or from `buf`, the card in memory only */
static long file_copy(const char *name, uint8_t *buf, long ofs, long bytes, int write) {
    int b = find_file(name);

    if (!formatted()) {
        return ERR_UNFORMATTED;
    }
    if (b == 0) {
        return ERR_NO_FILE;
    }
    while (bytes > 0) {
        long n;

        while (b != 0 && ofs >= BLOCK) {
            ofs -= BLOCK;
            b = next_block(b);
        }
        if (b == 0) {
            return ERR_INVALID;
        }
        n = BLOCK - ofs < bytes ? BLOCK - ofs : bytes;
        if (write) {
            memcpy(&s_card[b * BLOCK + ofs], buf, n);
        } else {
            memcpy(buf, &s_card[b * BLOCK + ofs], n);
        }
        buf += n;
        ofs += n;
        bytes -= n;
    }
    return ERR_NONE;
}

/* --- the extra forms (forms.c): the save file is 4 blocks, a summary and three slots' data sections, and the
   0x800 bytes after them are never touched by the game, which is where the forms' areas are --- */
#define TAIL_OFS 0x7800
#define TAIL_SIZE 0x800
#define SLOT_OFS 0x300 /* the first slot's data section: the header, 3 icons and the summary come first */
#define SLOT_SIZE 0x2700
#define SLOTS 3

static int tail_io(const char *file, uint8_t *tail, int write) {
    return file_copy(file, tail, TAIL_OFS, TAIL_SIZE, write) == ERR_NONE;
}

/* whether the file at PATH holds DATA (SIZE bytes), read in pieces: the card's size more in the exe would push the game's memory
   past 16 MB */
static int same_as(const char *path, const uint8_t *data, size_t size) {
    SDL_PathInfo info;
    uint8_t chunk[4096];
    size_t at = 0, n;
    FILE *f;

    if (data == NULL || !SDL_GetPathInfo(path, &info) || info.size != size || (f = fopen(path, "rb")) == NULL) {
        return 0;
    }
    while (at < size && (n = fread(chunk, 1, size - at < sizeof chunk ? size - at : sizeof chunk, f)) > 0 && memcmp(chunk, data + at, n) == 0) {
        at += n;
    }
    fclose(f);
    return at == size;
}

/* A copy kept of DATA (SIZE bytes; NULL: the file at FROM as it is) as <BASE><EXT>. With KEEP 1 it is made once; with more, what
   differs from the newest copy makes a new one and the older ones step aside (<BASE>.1<EXT>, .2<EXT>, ... up to KEEP files), so
   a second loss doesn't cost what the first copy held */
static void keep_copy(const char *base, const char *ext, const uint8_t *data, size_t size, const char *from, int keep) {
    char bk[1110], old[1110], newer[1110];
    FILE *f;
    int i;

    snprintf(bk, sizeof bk, "%s%s", base, ext);
    if (SDL_GetPathInfo(bk, NULL)) {
        if (keep <= 1 || same_as(bk, data, size)) {
            return; /* made once, or the same: its copy is already there */
        }
        for (i = keep - 1; i >= 1; i--) { /* .<i-1> becomes .<i>; the oldest is dropped */
            snprintf(newer, sizeof newer, "%s.%d%s", base, i, ext);
            if (i == 1) {
                SDL_strlcpy(old, bk, sizeof old);
            } else {
                snprintf(old, sizeof old, "%s.%d%s", base, i - 1, ext);
            }
            if (SDL_GetPathInfo(old, NULL)) {
                SDL_RemovePath(newer);
                SDL_RenamePath(old, newer);
            }
        }
    }
    if (data == NULL) {
        if (SDL_CopyFile(from, bk)) {
            LOG("memcard: %s as it was is kept as %s", from, bk);
        }
        return;
    }
    f = fopen(bk, "wb");
    if (f != NULL) {
        int wrote = fwrite(data, size, 1, f) == 1;

        if (fclose(f) == 0 && wrote) {
            LOG("memcard: kept as %s", bk);
        }
    }
}

const char *g_card_base = "card1"; /* platform.h */

/* a copy of the card as it was before the first thing this port's areas did to it: card1.pre-<what>.mcd, kept once (KEEP 1) or
   the last KEEP different ones */
static void backup_once(const char *what, int keep) {
    char base[1110];

    snprintf(base, sizeof base, "%s/../saves/%s.pre-%s", data_dir(), s_name, what);
    keep_copy(base, ".mcd", s_card, CARD_SIZE, NULL, keep);
}

/* the slot whose data section starts at `ofs`, or -1 */
static int slot_at(long ofs) {
    return ofs >= SLOT_OFS && (ofs - SLOT_OFS) % SLOT_SIZE == 0 && (ofs - SLOT_OFS) / SLOT_SIZE < SLOTS ? (int)((ofs - SLOT_OFS) / SLOT_SIZE) : -1;
}

/* the slot whose save's last byte (NATIVE_SAVE_BYTES in) the write of BYTES at OFS reaches, or -1: the game writes a section a sector
   at a time, and this port's card layer in one write (0x26C4 bytes, which ends short of the slot's 0x2700) */
static int slot_save_end(long ofs, long bytes) {
    long k = ofs >= SLOT_OFS ? (ofs - SLOT_OFS) / SLOT_SIZE : -1, last;

    if (k < 0 || k >= SLOTS) {
        return -1;
    }
    last = SLOT_OFS + k * SLOT_SIZE + NATIVE_SAVE_BYTES - 1;
    return ofs <= last && ofs + bytes > last ? (int)k : -1;
}

/* the identity of slot SLOT's save as it is on the card (the areas of version 2 hold it) */
static uint32_t slot_crc(const char *file, int slot) {
    uint8_t save[NATIVE_SAVE_BYTES];

    return file_copy(file, save, SLOT_OFS + slot * SLOT_SIZE, NATIVE_SAVE_BYTES, 0) == ERR_NONE ? native_slot_crc(save) : 0;
}

/* a backup before an area is first made, or replaced because its save is no longer the slot's */
static void backup_for(int state) {
    if (state == NATIVE_AREA_STALE) {
        backup_once("stale", 3);
    } else {
        backup_once("dw3x", 1);
    }
}

/* the side file whole (SDL_free it), NULL when there's none or it's past what a side file can be (*BIG then) */
static uint8_t *side_load(size_t *size, int *big) {
    SDL_PathInfo info;

    *size = 0;
    *big = 0;
    if (!SDL_GetPathInfo(s_side, &info) || info.type != SDL_PATHTYPE_FILE) {
        return NULL;
    }
    if (info.size > DW3X_FILE_MAX) {
        *big = 1;
        return NULL;
    }
    return SDL_LoadFile(s_side, size);
}

/* a read of a slot's data section begins: its area and its side file's sections are staged for the load (the game's once the
   slot is in GAME) */
static void forms_reading(const char *file, int slot) {
    uint8_t tail[TAIL_SIZE], *side;
    size_t size;
    int state, side_state, big;
    uint32_t crc;

    if (!tail_io(file, tail, 0)) {
        return;
    }
    crc = slot_crc(file, slot);
    state = native_forms_stage(tail, slot, crc);
    side = side_load(&size, &big);
    side_state = native_dw3x_stage(side, (unsigned)size, slot, crc);
    SDL_free(side);
    if (side_state == NATIVE_AREA_NEWER) {
        LOG("memcard: %s is from a newer version of the port: it isn't read, nor written over", s_side);
    }
    if (side_state == NATIVE_AREA_OK) {
        return;
    }
    if (state == NATIVE_AREA_STALE) {
        LOG("memcard: slot %d was saved since its forms were, by something else: they aren't loaded", slot + 1);
    }
    if (state != NATIVE_AREA_OK) {
        backup_for(state); /* a save from before the areas, or one whose area isn't ours: the card as the player had it */
    }
}

static uint32_t s_old_crc[SLOTS]; /* the slot's save before the write under way: its side file sections are kept */

/* a write of a slot's data section begins */
static void forms_writing(const char *file, int slot) {
    uint8_t tail[TAIL_SIZE];
    int state;

    s_old_crc[slot] = slot_crc(file, slot);
    if (tail_io(file, tail, 0) && (state = native_forms_area_state(tail, slot, s_old_crc[slot])) != NATIVE_AREA_OK) {
        backup_for(state);
    }
}

/* a slot's data section is written: the store goes to the side file, then to its area (the card is written after both) */
static void forms_written(const char *file, int slot) {
    uint8_t tail[TAIL_SIZE], *side, *out;
    size_t size;
    unsigned out_size;
    int state, big;
    uint32_t crc = slot_crc(file, slot);

    native_extra_snapshot();
    side = side_load(&size, &big);
    state = big ? NATIVE_AREA_BAD : native_dw3x_write(side, (unsigned)size, slot, s_old_crc[slot], crc, &out, &out_size);
    if (big) {
        native_dw3x_write(NULL, 0, slot, s_old_crc[slot], crc, &out, &out_size);
    }
    if (state == NATIVE_AREA_NEWER) {
        LOG("memcard: %s is from a newer version of the port: left as it is", s_side);
    } else if (out == NULL) {
        LOG("memcard: slot %d's extra forms couldn't go to %s (no memory, or past its size): the file is left as it was", slot + 1, s_side);
    } else {
        char base[1110];

        if (state == NATIVE_AREA_BAD) { /* damaged or cut short: the last three different ones kept aside, as they were */
            snprintf(base, sizeof base, "%s.bad", s_side);
            keep_copy(base, "", side, size, s_side, 3);
        } else if (dw3x_slot_state(side, size, slot, s_old_crc[slot], NULL) == DW3X_SLOT_STALE) {
            /* the slot's sections are another save's (saved since by something else, or a write of this file failed): the file
               as it was, before they step aside */
            snprintf(base, sizeof base, "%s/../saves/%s.pre-stale", data_dir(), s_name);
            keep_copy(base, ".dw3x", side, size, s_side, 3);
        }
        if (!put_file(s_side, out, out_size)) {
            LOG("memcard: can't write %s: slot %d's extra forms stay as they were there", s_side, slot + 1);
        }
        free(out);
    }
    SDL_free(side);
    if (!tail_io(file, tail, 0)) {
        return;
    }
    if (native_forms_write(tail, slot, crc) != 0) {
        LOG("memcard: slot %d's area holds data this port doesn't own, left as it is", slot + 1);
        return;
    }
    tail_io(file, tail, 1);
}

static long finish(long cmd, long chan, long result) {
    LOGC(LOG_MC, "mc: command %ld on port %ld: %ld", cmd, chan, result);
    s_cmd = cmd;
    s_result = chan == 0 || chan == 0x10 ? result : ERR_NO_CARD;
    s_pending = 1;
    return 1;
}

long MemCardFormat(long chan);
static void format_image(void);
static int create_in_image(const char *file, long blocks);

/* 0 when there's no file. One that isn't a card, or doesn't open, is a blank card in memory (s_foreign): it may be the player's,
   so it's left as it is, and copied before anything is written over it */
static int read_image(const char *path) {
    FILE *f = fopen(path, "rb");
    int again = s_foreign;

    s_foreign = 0;
    if (f == NULL && !SDL_GetPathInfo(path, NULL)) {
        return 0;
    }
    if (f == NULL || fread(s_card, CARD_SIZE, 1, f) != 1 || !formatted()) {
        if (!again) {
            LOG("memcard: %s isn't a card image, a blank one is used", path);
        }
        memset(s_card, 0, CARD_SIZE);
        s_foreign = 1;
    }
    if (f != NULL) {
        fclose(f);
    }
    return 1;
}

/* A card nobody has saved to, in memory only until the first write: the game's file as the first card has it (its name, title and
   icons) with no saves, so the game doesn't ask to make one; formatted and empty when the first card has none */
static void new_page(void) {
    uint8_t head[0x200];
    char first[1100], file[21] = "";
    int b, found = 0;

    snprintf(first, sizeof first, "%s/../saves/%s.mcd", data_dir(), g_card_base);
    if (read_image(first) && formatted()) {
        for (b = 1; b < 16 && !found; b++) {
            if (dir(b)[0] == 0x51 && memcmp(&s_card[b * BLOCK + 0x204], "DMW3", 4) == 0) {
                memcpy(file, dir(b) + 10, 20);
                memcpy(head, &s_card[b * BLOCK], sizeof head);
                found = 1;
            }
        }
    }
    s_foreign = 0; /* that was the first card's */
    format_image();
    if (found && create_in_image(file, 4) == ERR_NONE) {
        memcpy(&s_card[find_file(file) * BLOCK], head, sizeof head);
    }
}

/* loads slot CHAN's card when it isn't the loaded one; 0 when CHAN is no slot */
static int use_card(long chan) {
    char path[1100];
    int port = chan == 0x10;

    if (chan != 0 && chan != 0x10) {
        return 0;
    }
    native_card_name(s_name, sizeof s_name, g_card_base, port, s_page[port]);
    snprintf(path, sizeof path, "%s/../saves/%s.mcd", data_dir(), s_name);
    if (s_foreign || strcmp(path, s_path) != 0) { /* (one that didn't open may now) */
        SDL_strlcpy(s_path, path, sizeof s_path);
        snprintf(s_side, sizeof s_side, "%s/../saves/%s.dw3x", data_dir(), s_name);
        if (!read_image(s_path)) {
            new_page();
        }
    }
    return 1;
}

/* native.h: the page whose card was written last, where the screen opens */
void native_card_open(int port) {
    SDL_Time newest = 0;
    int page;

    s_page[port] = 0;
    for (page = 0; page < NATIVE_CARD_PAGES; page++) {
        char name[64], path[1100];
        SDL_PathInfo info;

        native_card_name(name, sizeof name, g_card_base, port, page);
        snprintf(path, sizeof path, "%s/../saves/%s.mcd", data_dir(), name);
        if (SDL_GetPathInfo(path, &info) && info.modify_time > newest) {
            newest = info.modify_time;
            s_page[port] = page;
        }
    }
}

void native_card_step(int port, int dir) { s_page[port] = (s_page[port] + dir + NATIVE_CARD_PAGES) % NATIVE_CARD_PAGES; }

int native_card_page(int port) { return s_page[port]; }

void MemCardInit(long val) {
    char path[1100];

    (void)val;
    snprintf(path, sizeof path, "%s/../saves", data_dir());
    SDL_CreateDirectory(path); /* a first run has none */
    s_page[0] = s_page[1] = 0;
    native_card_name(s_name, sizeof s_name, g_card_base, 0, 0);
    snprintf(s_side, sizeof s_side, "%s/../saves/%s.dw3x", data_dir(), s_name);
    snprintf(s_path, sizeof s_path, "%s/../saves/%s.mcd", data_dir(), s_name);
    if (!read_image(s_path)) {
        /* a new player: a formatted card, so the first save doesn't ask to format */
        LOG("memcard: a new card at %s", s_path);
        MemCardFormat(0);
    }
}

void MemCardStart(void) {}

/* 1 once a command finished (its McFunc* and McErr*), -1 when none is pending */
long MemCardSync(long mode, long *cmds, unsigned long *result) {
    (void)mode;
    if (!s_pending) {
        return -1;
    }
    s_pending = 0;
    *cmds = s_cmd;
    *result = (unsigned long)s_result;
    return 1;
}

long MemCardExist(long chan) {
    return finish(1, chan, ERR_NONE);
}

long MemCardAccept(long chan) {
    use_card(chan);
    return finish(2, chan, formatted() ? ERR_NONE : ERR_UNFORMATTED);
}

long MemCardReadFile(long chan, const char *file, void *adrs, long ofs, long bytes) {
    long r = use_card(chan) ? file_copy(file, adrs, ofs, bytes, 0) : ERR_NO_CARD;

    if (r == ERR_NONE && slot_at(ofs) >= 0) {
        forms_reading(file, slot_at(ofs));
    }
    return finish(3, chan, r);
}

long MemCardWriteFile(long chan, const char *file, void *adrs, long ofs, long bytes) {
    long r;
    int k;

    int card = use_card(chan);

    change_begin();
    if (card && slot_at(ofs) >= 0) {
        forms_writing(file, slot_at(ofs));
    }
    r = card ? file_copy(file, adrs, ofs, bytes, 1) : ERR_NO_CARD;
    if (r == ERR_NONE && (k = slot_save_end(ofs, bytes)) >= 0) {
        forms_written(file, k); /* the write that reaches the end of the slot's save: its last sector, or the whole section at once */
    }
    return finish(4, chan, change_end(r));
}

/* the synchronous ones return their McErr* themselves */
long MemCardGetDirentry(long chan, char *name, DirEntry *d, long *files, long ofs, long max) {
    long n = 0;
    int b;

    (void)name; /* the game only lists "*" */
    *files = 0;
    if (!use_card(chan)) {
        return ERR_NO_CARD;
    }
    if (!formatted()) {
        return ERR_UNFORMATTED;
    }
    for (b = 1; b < 16; b++) {
        if (dir(b)[0] != 0x51 || n - ofs >= max) {
            continue;
        }
        if (n++ < ofs) {
            continue;
        }
        memset(d, 0, sizeof *d);
        memcpy(d->name, dir(b) + 10, 20);
        d->name[19] = 0;
        d->attr = 0x51;
        d->size = (int32_t)(dir(b)[4] | dir(b)[5] << 8 | dir(b)[6] << 16 | (uint32_t)dir(b)[7] << 24);
        d->head = b;
        d++;
    }
    *files = n - ofs;
    return ERR_NONE;
}

static int create_in_image(const char *file, long blocks) {
    int free[15], nfree = 0, b, i;

    if (!formatted()) {
        return ERR_UNFORMATTED;
    }
    if (find_file(file) != 0) {
        return ERR_EXISTS;
    }
    for (b = 1; b < 16; b++) {
        if ((dir(b)[0] & 0xF0) == 0xA0) {
            free[nfree++] = b;
        }
    }
    if (blocks < 1 || nfree < blocks) {
        return ERR_FULL;
    }
    for (i = 0; i < blocks; i++) {
        uint8_t *d = dir(free[i]);
        uint16_t next = i + 1 < blocks ? (uint16_t)(free[i + 1] - 1) : 0xFFFF;

        memset(d, 0, FRAME);
        d[0] = i == 0 ? 0x51 : i + 1 < blocks ? 0x52 : 0x53;
        if (i == 0) {
            uint32_t size = (uint32_t)blocks * BLOCK;

            memcpy(d + 4, &size, 4);
            strncpy((char *)d + 10, file, 20);
        }
        d[8] = (uint8_t)next;
        d[9] = (uint8_t)(next >> 8);
        dir_checksum(d);
        memset(&s_card[free[i] * BLOCK], 0, BLOCK);
    }
    return ERR_NONE;
}

long MemCardCreateFile(long chan, const char *file, long blocks) {
    if (!use_card(chan)) {
        return ERR_NO_CARD;
    }
    change_begin();
    return change_end(create_in_image(file, blocks));
}

static void format_image(void) {
    int f;

    memset(s_card, 0, CARD_SIZE);
    s_card[0] = 'M';
    s_card[1] = 'C';
    dir_checksum(dir(0));
    for (f = 1; f < 16; f++) {
        dir(f)[0] = 0xA0;
        dir(f)[8] = dir(f)[9] = 0xFF;
        dir_checksum(dir(f));
    }
    for (f = 16; f < 36; f++) { /* the broken sector list: none */
        memset(dir(f), 0xFF, 4);
        dir(f)[8] = dir(f)[9] = 0xFF;
        dir_checksum(dir(f));
    }
    memcpy(dir(63), dir(0), FRAME);
}

long MemCardFormat(long chan) {
    if (!use_card(chan)) {
        return ERR_NO_CARD;
    }
    change_begin();
    format_image();
    return change_end(ERR_NONE);
}

long MemCardUnformat(long chan) {
    if (!use_card(chan)) {
        return ERR_NO_CARD;
    }
    change_begin();
    memset(s_card, 0, BLOCK);
    return change_end(ERR_NONE);
}

/* card_rebalance (platform/card_rivals.c): off, the opponent is the file's own; on, only Netska's six change. With the
   disc's data extracted (data/files/1956.bin), each of the six comes out as the file Netska tested has it */
#include <stdio.h>
#include <string.h>
#include "../platform/card_rivals.c"

int g_card_rebalance;

static unsigned fnv(const unsigned char *p, int n) {
    unsigned h = 2166136261u;

    while (n--) {
        h = (h ^ *p++) * 16777619u;
    }
    return h;
}

int main(void) {
    static const struct {
        int entry;
        unsigned hash;
    } NETSKA[] = {{145, 0x47a8ea93u}, {149, 0xfdc9538au}, {153, 0x6916798bu}, {157, 0xbdfa06e8u}, {159, 0xc97fe055u}, {161, 0xed1cab3bu}};
    static unsigned char file[0x10000], zero[0xD0];
    int bad = 0, i, k, n = 0, cards = 0;
    FILE *f;

    bad += native_card_rivals(zero, 145) != zero;
    g_card_rebalance = 1;
    for (i = 0; i < 256; i++) {
        const unsigned char *c = native_card_rivals(zero, i);

        for (k = 0; k < 0xD0; k += 4) {
            cards += c[k] || c[k + 1];
        }
    }
    bad += cards != 37;
    f = fopen(NATIVE_DIR "/data/files/1956.bin", "rb");
    if (f != NULL) {
        n = (int)fread(file, 1, sizeof file, f) / 0xD0;
        fclose(f);
    }
    for (i = 0; i < (int)(sizeof NETSKA / sizeof NETSKA[0]) && n > 0; i++) {
        const unsigned char *c = native_card_rivals(file + NETSKA[i].entry * 0xD0, NETSKA[i].entry);

        if (fnv(c, 0xD0) != NETSKA[i].hash) {
            printf("entry %d is not Netska's\n", NETSKA[i].entry), bad++;
        }
    }
    for (i = 0; i < n && i < 145; i++) { /* the others are untouched */
        bad += memcmp(native_card_rivals(file + i * 0xD0, i), file + i * 0xD0, 0xD0) != 0;
    }
    return bad != 0;
}

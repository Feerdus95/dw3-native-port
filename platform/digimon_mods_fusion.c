/* --- the fusion: the pair's DNA script with the mod as the DNA form --- */
#include <string.h>
#include "platform.h"
#include "bytes.h"
#include "digimon_mods_int.h"

/* Script K of the model F of SIZE bytes (entry 41 is the scripts' archive: a table of offsets, the scripts after it; a script runs to the next one's
   start, the last to the end). check_files() and finale() both read it here, so what the loader accepted is what the runtime reads, on a file that
   isn't the one the loader saw as well. MOD_SCRIPT_OK: [*from, *to) is inside the archive's data and *count is its scripts; MOD_SCRIPT_NONE: the model
   has no archive; MOD_SCRIPT_BAD: *why says what is wrong (the table of entries, the archive's place, its table, K or the script's offsets) */
int native_mod_script_at(const uint8_t *f, size_t size, int k, uint32_t *from, uint32_t *to, int *count, const char **why) {
    uint64_t first, a, table, lo, hi, at, start, end;

    *why = "the model's table of entries isn't inside the file";
    if (f == NULL || size < 4 || (first = rd32(f)) < 4 || first % 4 != 0 || first > size) {
        return MOD_SCRIPT_BAD;
    }
    if (first / 4 < 42 || rd32(f + 4 * 41) == 0) {
        return MOD_SCRIPT_NONE;
    }
    a = rd32(f + 4 * 41);
    if (a < first || a + 4 > size) {
        *why = a < first ? "the archive (entry 41) starts inside the model's table of entries" : "the archive (entry 41) starts past the end of the file";
        return MOD_SCRIPT_BAD;
    }
    table = rd32(f + a); /* its first offset is where its scripts start: its table has table / 4 of them */
    if (table < 4 || table % 4 != 0 || a + table > size) {
        *why = "the archive's table of offsets isn't inside the file";
        return MOD_SCRIPT_BAD;
    }
    *count = (int)(table / 4);
    if (k < 0 || k >= *count) {
        *why = "the archive has fewer scripts";
        return MOD_SCRIPT_BAD;
    }
    lo = a + table;
    hi = size;
    at = a + 4 * (uint64_t)k; /* 64 bits throughout: no product or sum wraps, whatever the file says */
    start = a + rd32(f + at);
    end = k + 1 < *count ? a + rd32(f + at + 4) : hi;
    if (start < lo || start > hi) {
        *why = "the script starts outside the archive's data";
        return MOD_SCRIPT_BAD;
    }
    if (end < start || end > hi) {
        *why = "the script ends before it starts or past the end of the file";
        return MOD_SCRIPT_BAD;
    }
    if (start % 2 != 0 || (k + 1 < *count && end % 2 != 0)) { /* finale() reads it as 16-bit words (the last script's odd end only drops a byte) */
        *why = "the script isn't aligned to 2 bytes";
        return MOD_SCRIPT_BAD;
    }
    *from = (uint32_t)start;
    *to = (uint32_t)end;
    return MOD_SCRIPT_OK;
}

static const NativeMod *s_fusing;

/* the mod whose fusion technique PAIR_TECH is; the other partner of the pair as ACTIVE sees it, or 0 */
int native_dna_begin(int pair_tech, int active) {
    s_fusing = NULL;
    for (int k = 0; k < g_mod_n; k++) {
        const NativeMod *m = &g_mod_list[k];

        if (m != NULL && m->pair[0] != 0 && pair_tech == m->tech + 6) {
            s_fusing = m;
            return active == m->pair[0] ? m->pair[1] : m->pair[0];
        }
    }
    return 0;
}

/* the tag menu's technique for ACTIVE with PARTNER: a mod's fusion, or 0 */
int native_pair_tech(int active, int partner) {
    for (int k = 0; k < g_mod_n; k++) {
        const NativeMod *m = &g_mod_list[k];

        if (m != NULL && m->pair[0] != 0 && ((m->pair[0] == active && m->pair[1] == partner) || (m->pair[1] == active && m->pair[0] == partner))) {
            return m->tech + 6;
        }
    }
    return 0;
}

/* the finale of the fusion: the mod's attack K (a script of its file: dw2-extractor/flame_dcb.py dna_body) without its end, or NULL */
static const short *finale(const NativeMod *m, int k, int *n) {
    NativeMod *w = &g_mod_list[m - g_mod_list]; /* its file, read once */
    uint32_t from, to;
    int count;
    const char *why;

    if (w->fin_size == 0) {
        w->fin_size = native_read_raw(m->fid, &w->fin);
        w->fin_size = w->fin_size == 0 ? -1 : w->fin_size;
    }
    if (w->fin_size < 4 || native_mod_script_at(w->fin, (size_t)w->fin_size, k, &from, &to, &count, &why) != MOD_SCRIPT_OK) {
        return NULL;
    }
    for (*n = (int)(to - from) / 2; *n > 0 && ((const short *)(w->fin + from))[*n - 1] == 0; (*n)--) {
    }
    if (*n < 2 || ((const short *)(w->fin + from))[*n - 1] != 255) {
        return NULL;
    }
    (*n)--; /* its own end */
    return (const short *)(w->fin + from);
}

/* script 12 of a pair's fighter (the game's DNA fusion) with the other partner and the mod as the DNA form; the form's attack
   (the commands from its motion 56 to the stage's return) is one of the mod's three, at the random number RND */
short *native_dna_script(const short *pc, int other, unsigned rnd) {
    static short v[1024], w[2048];
    /* the fusion's attack scripts start the looping sound 89 (10, 89, 0) and the model's own scripts stop it at their end (10, 91, 0), which the finale
       leaves out: stopped here, first thing, or it plays on until the next map or fight */
    static const short bridge[] = {10, 91, 0, 7, 0, 15, 11, 15, 5, 0, 0, 5, 2, 1, 4, 2, 2, 3, 7, 1, 30, 11, 30};
    const NativeMod *mod = s_fusing;
    const short *fin;
    int i, k = -1, tail = -1, end = -1, n = 0, m = 0, pick = (int)(rnd % 3);

    memcpy(v, pc, sizeof v); /* script 12 is a few hundred words and has the archive's other scripts after it */
    if (mod == NULL) {
        return v;
    }
    for (i = 0; i < 60; i++) { /* "model add" (2, 6, who, fighter): the partner is model 2, the DNA form 3 */
        if (v[i] == 2 && v[i + 1] == 6 && (v[i + 2] == 2 || v[i + 2] == 3)) {
            v[i + 3] = (short)(v[i + 2] == 2 ? other : mod->id);
        }
    }
    for (i = 0; other == mod->pair[1] && mod->pair_shift != 0 && i < 160; i++) { /* a partner bigger than the game's: its flight farther still */
        if (v[i] == 2 && v[i + 1] == 3 && v[i + 2] == 2) {
            v[i + 5] -= (short)mod->pair_shift;
        }
    }
    for (i = 0; i < 1000 && k < 0; i++) { /* the DNA form's attack: motion 56 */
        k = v[i] == 2 && v[i + 1] == 0 && v[i + 2] == 3 && v[i + 3] == 56 ? i : -1;
    }
    for (i = k + 4; k >= 0 && i < 1000 && tail < 0; i++) { /* the stage's return (4, 0, 0) and the script's end (255) */
        tail = v[i] == 4 && v[i + 1] == 0 && v[i + 2] == 0 ? i : -1;
    }
    for (i = tail; tail >= 0 && i < 1020 && end < 0; i++) {
        end = v[i] == 255 ? i : -1;
    }
    fin = end >= 0 ? finale(mod, mod->dna_scripts[pick], &n) : NULL;
    if (fin == NULL) { /* no finale: the old way, only its motion */
        if (k >= 0) {
            v[k + 3] = (short)mod->dna_motions[pick];
        }
        return v;
    }
    if (v[k - 2] == 11) { /* the form's entrance lasts the motion's 60 ticks, not the 180 of the game's own forms */
        v[k - 1] = 75;
    }
    memcpy(w, v, k * sizeof *w);
    memcpy(w + k, fin, n * sizeof *w);
    m = k + n;
    if (w[m - 2] == 11 && w[m - 1] > 20) { /* the attack's own pause after its last hit */
        w[m - 1] = 20;
    }
    /* the DNA form's leaving, as the game's: a white fade, the field's camera, the form hidden, the fade back in */
    memcpy(w + m, bridge, sizeof bridge);
    m += sizeof bridge / sizeof *bridge;
    memcpy(w + m, v + tail, (end + 1 - tail) * sizeof *w);
    return w;
}

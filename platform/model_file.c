/* The model files' format (model_file.h): their entries, keyframe tracks and skeletons, and the fighters' file's records */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "bytes.h"
#include "model_file.h"

#define PLANT_TOL 4         /* how far a written turn may be from the solved one, in 4096ths of a turn */

/* the record's cameras the DNA forms have at 0 (6, 7, 10, 11: the portrait,
   the views out of battle), in bytes: MetalGarurumon's, whose others match */
const int MODEL_CAM_FILL[MODEL_CAM_FILLS][2] = {{62, 74}, {86, 98}, {136, 146}, {158, 170}, {182, 186}, {190, 194}};

/* --- a file of subs: u32 offsets, then the subs one after another --- */

int model_split(const uint8_t *b, long size, Blob **out) {
    uint32_t n = size >= 4 ? rd32(b) / 4 : 0, i, from, to;

    *out = native_must(calloc(n ? n : 1, sizeof(Blob)), "a model's entries");
    for (i = 0; i < n; i++) {
        uint32_t k = i + 1;

        from = rd32(b + 4 * i);
        if (from == 0) { /* a null entry */
            continue;
        }
        while (k < n && rd32(b + 4 * k) == 0) {
            k++;
        }
        to = k < n ? rd32(b + 4 * k) : (uint32_t)size;
        if (from > to || to > (uint32_t)size) {
            return -1;
        }
        (*out)[i].p = (uint8_t *)b + from;
        (*out)[i].n = to - from;
    }
    return (int)n;
}

uint8_t *model_join(const Blob *subs, int n, long *size) {
    uint32_t at = 4 * n;
    int i;
    uint8_t *out;

    for (i = 0; i < n; i++) {
        at += subs[i].n;
    }
    out = native_must(malloc(at), "a model file");
    *size = at;
    at = 4 * n;
    for (i = 0; i < n; i++) {
        wr32(out + 4 * i, at);
        memcpy(out + at, subs[i].p, subs[i].n);
        at += subs[i].n;
    }
    return out;
}

/* --- keyframe tracks: 4 sections (translation, rotation, scale, extra) of {x, y, z, t} --- */

void model_push(Keys *s, int x, int y, int z, int t) {
    if (s->n == s->cap) {
        s->cap = s->cap ? s->cap * 2 : 16;
        s->k = native_must(realloc(s->k, s->cap * sizeof(Key)), "a motion's keys");
    }
    s->k[s->n].v[0] = x, s->k[s->n].v[1] = y, s->k[s->n].v[2] = z, s->k[s->n].v[3] = t;
    s->n++;
}

int model_parse_track(Blob b, Keys out[4]) {
    uint32_t h[5], p;
    int k;

    memset(out, 0, 4 * sizeof(Keys));
    if (b.n < 16) {
        return 0;
    }
    for (k = 0; k < 4; k++) {
        h[k] = rd32(b.p + 4 * k);
    }
    h[4] = b.n;
    for (k = 0; k < 4; k++) {
        for (p = h[k]; p + 8 <= h[k + 1] && h[k + 1] <= b.n; p += 8) {
            model_push(&out[k], (int16_t)(b.p[p] | b.p[p + 1] << 8), (int16_t)(b.p[p + 2] | b.p[p + 3] << 8),
                 (int16_t)(b.p[p + 4] | b.p[p + 5] << 8), (int16_t)(b.p[p + 6] | b.p[p + 7] << 8));
        }
    }
    return out[0].n > 0;
}

Blob model_build_track(Keys secs[4]) {
    Blob b;
    uint32_t at = 16;
    int k, i, j;

    b.n = 16;
    for (k = 0; k < 4; k++) {
        b.n += 8 * secs[k].n;
    }
    b.p = native_must(malloc(b.n), "a motion track");
    for (k = 0; k < 4; k++) {
        wr32(b.p + 4 * k, at);
        for (i = 0; i < secs[k].n; i++, at += 8) {
            for (j = 0; j < 4; j++) {
                b.p[at + 2 * j] = (uint8_t)secs[k].k[i].v[j];
                b.p[at + 2 * j + 1] = (uint8_t)(secs[k].k[i].v[j] >> 8);
            }
        }
    }
    return b;
}

/* round(a + d * f) as the Python that made the PSX mod: each step a double
   (volatile: x87's longer ones rounded), the half to even */
int model_round(int a, int d, double f) {
    volatile double prod = d * f, sum = a + prod;

    return (int)nearbyint(sum);
}

/* a section's value at t, between its keys */
void model_sample(const Keys *s, int t, int out[3]) {
    const Key *prev = &s->k[0];
    int i, j;

    for (i = 0; i < s->n; i++) {
        const Key *k = &s->k[i];

        if (k->v[3] == t) {
            memcpy(out, k->v, 3 * sizeof(int));
            return;
        }
        if (k->v[3] > t) {
            volatile double f = (double)(t - prev->v[3]) / (k->v[3] - prev->v[3] > 1 ? k->v[3] - prev->v[3] : 1);

            for (j = 0; j < 3; j++) {
                out[j] = model_round(prev->v[j], k->v[j] - prev->v[j], f);
            }
            return;
        }
        prev = k;
    }
    memcpy(out, s->k[s->n - 1].v, 3 * sizeof(int));
}

/* a skeleton's node: {parent + 1, geometry sub, track sub} */
int model_skeleton(Blob b, uint32_t node, int what) {
    uint32_t i = 2 + 3 * node + what;

    return b.n >= 8 && node < rd32(b.p + 4) && 4 * i + 4 <= b.n ? (int)rd32(b.p + 4 * i) : -1;
}

void model_free_keys(Keys k[4]) {
    int i;

    for (i = 0; i < 4; i++) {
        free(k[i].k);
    }
}

/* marks in KEEP the ticks between LO and HI that a straight line can't give within PLANT_TOL */
void model_keep_keys(const int *value, uint8_t *keep, int lo, int hi) {
    double worst = PLANT_TOL, error;
    int t, at = 0;

    for (t = lo + 1; t < hi; t++) {
        error = fabs(value[t] - (value[lo] + (double)(value[hi] - value[lo]) * (t - lo) / (hi - lo)));
        if (error > worst) {
            worst = error, at = t;
        }
    }
    if (at) {
        keep[at] = 1;
        model_keep_keys(value, keep, lo, at);
        model_keep_keys(value, keep, at, hi);
    }
}

/* --- the fighters' file: an entry and a partner's record for 471 --- */

/* the key {s16 model, u8 index, u8 kind} of a model, its offset, or -1; *end: the list's end */
long model_find_key(const uint8_t *f, long size, int model, uint32_t *end) {
    uint32_t at = rd32(f + 4);
    long found = -1;

    for (; (uint64_t)at + 4 <= (uint64_t)size && (f[at] | f[at + 1] << 8) != 0; at += 4) {
        if ((int16_t)(f[at] | f[at + 1] << 8) == model) {
            found = at;
        }
    }
    *end = at;
    return found;
}

/* The fighters' file with a partner's record for MODEL, REC, past the partners' table, and a key for it
   past the list's last. The records' face pointers past the keys move with the 4 bytes inserted */
uint8_t *model_insert_record(const uint8_t *f, long size, long *out_size, int model, const uint8_t *rec, int kind) {
    uint32_t base = rd32(f), o2 = rd32(f + 8), o3 = rd32(f + 12), end, off, ptr, n_player = (o3 - o2) / MODEL_RECORD;
    uint8_t *out;
    int i;

    if (model_find_key(f, size, model, &end) >= 0 || n_player > 255) { /* a key's record index is a byte */
        return NULL;
    }
    *out_size = size + 4 + MODEL_RECORD;
    out = native_must(malloc(*out_size), "the fighters' file");
    memcpy(out, f, end);
    out[end] = (uint8_t)model, out[end + 1] = model >> 8, out[end + 2] = (uint8_t)n_player, out[end + 3] = (uint8_t)kind;
    memcpy(out + end + 4, f + end, o3 - end);
    memcpy(out + o3 + 4, rec, MODEL_RECORD);
    memcpy(out + o3 + 4 + MODEL_RECORD, f + o3, size - o3);
    wr32(out + 8, o2 + 4);
    wr32(out + 12, o3 + 4 + MODEL_RECORD);
    for (i = 0; i < 2; i++) { /* the partners' records, then the enemies' */
        uint32_t from = i ? o3 + 4 + MODEL_RECORD : o2 + 4, to = i ? (uint32_t)*out_size : o3 + 4 + MODEL_RECORD;

        for (off = from; off < to && off + 16 <= (uint32_t)*out_size; off += i ? 72 : MODEL_RECORD) {
            ptr = rd32(out + off + 12);
            if (ptr >= base && ptr - base >= end && ptr - base < o2) {
                wr32(out + off + 12, ptr + 4);
            }
        }
    }
    return out;
}

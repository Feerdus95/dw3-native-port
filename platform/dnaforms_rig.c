/* A model's rig: its record in the fighters' file, its nodes and tracks, its shapes' lowest points */
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "bytes.h"
#include "../include/native.h"
#include "dnaforms_int.h"

/* the 3 (fid, entry) of MODEL's record in the fighters' file F (a partner's or an enemy's): its offset, or 0 */
long dnaforms_record_of(const uint8_t *f, long size, int model) {
    uint32_t o2, o3, end;
    long k, at;

    if (size < 16) {
        return 0;
    }
    o2 = rd32(f + 8), o3 = rd32(f + 12);
    k = model_find_key(f, size, model, &end);
    if (k < 0) {
        return 0;
    }
    at = f[k + 3] < 0x3A ? (long)o2 + f[k + 2] * 196 : (long)o3 + f[k + 2] * 72;
    return at + 16 <= size ? at : 0;
}

void dnaforms_rig_free(Rig *r) {
    int n;

    for (n = 0; n < NODES; n++) {
        model_free_keys(r->keys[n]);
    }
    free(r->subs);
    free(r->f);
}

/* the rig in the file F (taken: freed with it) whose skeleton is entry SKEL; 0 when it isn't one */
int dnaforms_rig_read(Rig *r, uint8_t *f, long size, int skel) {
    int n, trk;

    memset(r, 0, sizeof *r);
    r->f = f;
    r->nb = f != NULL ? model_split(f, size, &r->subs) : -1;
    if (r->nb <= skel || r->subs[skel].n < 8) {
        return 0;
    }
    r->n = (int)rd32(r->subs[skel].p + 4);
    if (r->n < 1 || r->n > NODES) {
        return 0;
    }
    for (n = 0; n < r->n; n++) {
        r->parent[n] = model_skeleton(r->subs[skel], n, 0) - 1;
        r->geo[n] = model_skeleton(r->subs[skel], n, 1);
        trk = r->track[n] = model_skeleton(r->subs[skel], n, 2);
        if (r->parent[n] >= n || r->geo[n] < 0 || r->geo[n] >= r->nb || trk <= 0 || trk >= r->nb) {
            return 0;
        }
        if (!model_parse_track(r->subs[trk], r->keys[n]) || !r->keys[n][1].n || !r->keys[n][2].n) {
            int k;

            model_free_keys(r->keys[n]);
            memset(r->keys[n], 0, sizeof r->keys[n]);
            for (k = 0; k < 3; k++) { /* no track: at its parent */
                int v = k == 2 ? 4096 : 0;

                model_push(&r->keys[n][k], v, v, v, 0);
            }
        }
    }
    return 1;
}

/* MODEL's rig and, in SUB, its record's three entry numbers */
int dnaforms_rig_of(Rig *r, const uint8_t *fighters, long size, int model, int sub[3]) {
    long at = dnaforms_record_of(fighters, size, model), n;
    uint8_t *f;
    int i, fid;

    memset(r, 0, sizeof *r);
    if (at == 0) {
        return 0;
    }
    fid = (int)(rd32(fighters + at) >> 16);
    for (i = 0; i < 3; i++) {
        sub[i] = (int)(rd32(fighters + at + 4 * i) & 0xFFFF);
    }
    n = native_dcb_read_disc(fid, &f); /* the disc's: not Imperialdramon's with its Digital Card Battle attacks */
    return dnaforms_rig_read(r, f, n, sub[0]) && sub[1] < r->nb && sub[2] < r->nb;
}

/* node N's lowest point (y is down) under its turn and size M, from its own origin, in LOW; 0 when it has none */
int dnaforms_lowest(const Rig *r, int n, const Mat *m, double low[3]) {
    const Blob *geo = &r->subs[r->geo[n]];
    uint32_t from, to, c, count;
    int k, found = 0;

    if (geo->n < 8) {
        return 0;
    }
    from = rd32(geo->p), to = rd32(geo->p + 4);
    if (from >= to || to > geo->n || from + 6 > to) {
        return 0;
    }
    count = (uint32_t)s16(geo->p + from);
    for (c = 0; c < count && from + 6 + 6 * (c + 1) <= to; c++) {
        const uint8_t *q = geo->p + from + 6 + 6 * c;
        double v[3];

        for (k = 0; k < 3; k++) {
            v[k] = m->m[k][0] * s16(q) + m->m[k][1] * s16(q + 2) + m->m[k][2] * s16(q + 4);
        }
        if (!found || v[1] > low[1]) {
            memcpy(low, v, sizeof v), found = 1;
        }
    }
    return found;
}

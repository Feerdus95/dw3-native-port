/* The UI documents' moving parts (ui_doc_int.h): an element's bindings, transition and animations, and the states that change it. */
#include <SDL3/SDL.h>
#include <string.h>
#include "ui_doc_int.h"

int doc_expr(Ctx *c, Json *v, const char *k) {
    char buf[512], err[160];
    const char *s;
    int e;

    v = doc_val(c, v);
    if (v == NULL) return -1;
    if (v->type == 'n' || v->type == 'b') {
        SDL_snprintf(buf, sizeof buf, "%g", v->num);
        s = buf;
    } else if ((s = doc_gstr(c, v, buf, sizeof buf)) == NULL) {
        ERR(c, "%s: %s: %s: a binding or condition expected", c->file, c->path, k);
        return -2;
    }
    e = ui_expr_parse(c->t, s, err, sizeof err);
    if (e < 0) ERR(c, "%s: %s: %s: %s", c->file, c->path, k, err);
    return e < 0 ? -2 : e;
}

/* the node with id under root (itself for ""), nearest first */
int doc_find_in(UiTheme *t, int root, const char *id) {
    int q[512], h = 0, n = 0;

    if (id[0] == 0) return root;
    q[n++] = root;
    while (h < n) {
        int i = q[h++], ch;

        if (i != root && strcmp(t->node[i].id, id) == 0) return i;
        for (ch = t->node[i].child; ch >= 0 && n < 512; ch = t->node[ch].next) q[n++] = ch;
    }
    return -1;
}

/* A state: its set's properties over a copy of each target's base, the changed bytes kept */
int doc_state(Ctx *c, int root, const char *cond_src, int cond, Json *set, int whole) {
    Json *m;
    int ok = 1;

    for (m = whole ? NULL : set->child; whole || m != NULL; m = m->next) {
        int target = whole ? root : doc_find_in(c->t, root, m->key);
        Json *obj = whole ? set : doc_val(c, m);
        UiState *s;
        const uint8_t *a, *b;
        size_t i, n = sizeof(UiProps);

        if (target < 0) {
            ERR(c, "%s: %s: states: '%s' is no element of this one", c->file, c->path, m->key);
            ok = 0;
        } else if (obj == NULL || obj->type != '{') {
            ERR(c, "%s: %s: states: the properties to set are an object", c->file, c->path);
            ok = 0;
        } else if (c->t->nstate >= UI_MAX_STATES) {
            ERR(c, "%s: more than %d states", c->file, UI_MAX_STATES);
            return 0;
        } else {
            s = &c->t->state[c->t->nstate];
            SDL_memset(s, 0, sizeof *s);
            s->node = target, s->cond = cond;
            s->patched = c->t->node[target].base;
            if (doc_props(c, obj, c->t->node[target].type, &s->patched)) {
                a = (const uint8_t *)&c->t->node[target].base, b = (const uint8_t *)&s->patched;
                for (i = 0; i < n;) {
                    size_t j;

                    if (a[i] == b[i]) {
                        i++;
                        continue;
                    }
                    for (j = i; j < n && (a[j] != b[j] || (j + 1 < n && a[j + 1] != b[j + 1]) || (j + 2 < n && a[j + 2] != b[j + 2])); j++) {
                    }
                    if (s->nr >= 24) {
                        WARN(c, "%s: %s: state '%s' changes too much; part of it is left out", c->file, c->path, cond_src);
                        break;
                    }
                    s->r[s->nr].off = (uint16_t)i, s->r[s->nr].len = (uint16_t)(j - i), s->nr++;
                    i = j;
                }
                c->t->nstate++;
            } else ok = 0;
        }
        if (whole) break;
    }
    return ok;
}

static const char *const EASES[] = {"linear", "sine", "cubic", "back", NULL};
static const char *const CHANNELS[] = {"x", "y", "opacity", "scale", "value", NULL};

int doc_extras(Ctx *c, Json *e, int id) {
    UiNode *n = &c->t->node[id];
    Json *v;
    int ok = 1;

    if ((v = doc_get(c, e, "visible")) != NULL && v->type == 's') ok &= (n->vis_expr = doc_expr(c, v, "visible")) != -2;
    if ((v = doc_get(c, e, "frame")) != NULL && v->type == 's') ok &= (n->frame_expr = doc_expr(c, v, "frame")) != -2;
    if ((v = doc_get(c, e, "x_bind")) != NULL) ok &= (n->xb_expr = doc_expr(c, v, "x_bind")) != -2;
    if ((v = doc_get(c, e, "y_bind")) != NULL) ok &= (n->yb_expr = doc_expr(c, v, "y_bind")) != -2;
    if ((v = doc_get(c, e, "bind")) != NULL) {
        if (n->type == N_IMAGE) ok &= (n->img_expr = doc_expr(c, v, "bind")) != -2;
        else ok &= (n->val_expr = doc_expr(c, v, "bind")) != -2;
    }
    if ((v = doc_get(c, e, "max")) != NULL) ok &= (n->max_expr = doc_expr(c, v, "max")) != -2;
    if ((v = doc_get(c, e, "text")) != NULL) {
        char buf[512], err[160];
        const char *s = doc_gstr(c, v, buf, sizeof buf);

        if (s == NULL) ok = 0, ERR(c, "%s: %s: text: a string expected", c->file, c->path);
        else if (ui_format_parse(c->t, s, &n->seg0, &n->nseg, err, sizeof err) < 0) ok = 0, ERR(c, "%s: %s: text: %s", c->file, c->path, err);
    }
    if ((v = doc_get(c, e, "transition")) != NULL) {
        Json *pr = doc_get(c, v, "props");
        uint8_t b;
        int i;

        n->trans_dur = 0.25f;
        doc_num(c, doc_get(c, v, "dur"), "transition", &n->trans_dur, NULL);
        if (doc_get(c, v, "ease") != NULL) ok &= doc_pick(c, doc_get(c, v, "ease"), "transition.ease", EASES, &b), n->trans_ease = b;
        else n->trans_ease = 1;
        for (i = 0; pr != NULL && i < json_len(pr); i++) {
            if (doc_pick(c, json_at(pr, i), "transition.props", CHANNELS, &b)) n->trans_mask |= 1 << b;
            else ok = 0;
        }
    }
    if ((v = doc_get(c, e, "anim")) != NULL) {
        int i;

        for (i = 0; i < json_len(v); i++) {
            Json *a = doc_val(c, json_at(v, i)), *keys;
            UiAnim *an;
            uint8_t b;
            static const char *const ON[] = {"always", "show", "hide", "when", "change", NULL};
            int k;

            if (c->t->nanim >= UI_MAX_ANIMS) {
                ERR(c, "%s: more than %d animations", c->file, UI_MAX_ANIMS);
                return 0;
            }
            an = &c->t->anim[c->t->nanim];
            SDL_memset(an, 0, sizeof *an);
            an->node = id, an->dur = 1, an->expr = -1, an->ease = 0;
            if (a == NULL || a->type != '{') {
                ok = 0;
                continue;
            }
            if (doc_get(c, a, "on") != NULL && doc_pick(c, doc_get(c, a, "on"), "anim.on", ON, &b)) an->trigger = b;
            if (an->trigger == TR_WHEN || an->trigger == TR_CHANGE) {
                an->expr = doc_expr(c, doc_get(c, a, an->trigger == TR_WHEN ? "when" : "change"), "anim");
                if (an->expr < 0) {
                    ERR(c, "%s: %s: anim: on %s needs '%s'", c->file, c->path, ON[an->trigger], an->trigger == TR_WHEN ? "when" : "change");
                    ok = 0;
                    continue;
                }
            }
            if (doc_get(c, a, "loop") != NULL) {
                uint8_t lp;
                doc_boolv(c, doc_get(c, a, "loop"), "anim.loop", &lp);
                an->loop = lp;
            } else an->loop = an->trigger == TR_ALWAYS || an->trigger == TR_WHEN;
            doc_num(c, doc_get(c, a, "dur"), "anim.dur", &an->dur, NULL);
            doc_num(c, doc_get(c, a, "out"), "anim.out", &an->out, NULL);
            if (doc_get(c, a, "ease") != NULL && doc_pick(c, doc_get(c, a, "ease"), "anim.ease", EASES, &b)) an->ease = b;
            keys = doc_get(c, a, "keys");
            for (k = 0; keys != NULL && k < json_len(keys) && k < 8; k++) {
                Json *kk = doc_val(c, json_at(keys, k));

                if (kk == NULL || kk->type != '{') continue;
                doc_num(c, doc_get(c, kk, "t"), "anim.t", &an->k[k].t, NULL);
                if (doc_num(c, doc_get(c, kk, "dx"), "anim.dx", &an->k[k].dx, NULL)) an->k[k].mask |= 1;
                if (doc_num(c, doc_get(c, kk, "dy"), "anim.dy", &an->k[k].dy, NULL)) an->k[k].mask |= 2;
                if (doc_num(c, doc_get(c, kk, "opacity"), "anim.opacity", &an->k[k].opacity, NULL)) an->k[k].mask |= 4;
                if (doc_num(c, doc_get(c, kk, "scale"), "anim.scale", &an->k[k].scale, NULL)) an->k[k].mask |= 8;
                if (doc_num(c, doc_get(c, kk, "rot"), "anim.rot", &an->k[k].rot, NULL)) an->k[k].mask |= 16;
                if (doc_num(c, doc_get(c, kk, "sx"), "anim.sx", &an->k[k].sx, NULL)) an->k[k].mask |= 32;
                if (doc_num(c, doc_get(c, kk, "sy"), "anim.sy", &an->k[k].sy, NULL)) an->k[k].mask |= 64;
            }
            an->nk = k;
            if (an->nk < 2) {
                ERR(c, "%s: %s: anim: at least 2 keys", c->file, c->path);
                ok = 0;
                continue;
            }
            c->t->nanim++;
        }
    }
    return ok;
}

int doc_own_states(Ctx *c, Json *e, int id) {
    Json *v = doc_get(c, e, "states"), *s;
    int ok = 1;

    if (v == NULL) return 1;
    if (v->type != '[') {
        ERR(c, "%s: %s: states: a list of {when, set}", c->file, c->path);
        return 0;
    }
    for (s = v->child; s != NULL; s = s->next) {
        Json *w = doc_get(c, s, "when"), *set = doc_get(c, s, "set");
        int cond = doc_expr(c, w, "states.when");
        char buf[128];

        if (cond < 0 || set == NULL || set->type != '{') {
            if (cond == -1) ERR(c, "%s: %s: states: each needs 'when' and 'set'", c->file, c->path);
            ok = 0;
            continue;
        }
        ok &= doc_state(c, id, doc_gstr(c, w, buf, sizeof buf) ? buf : "?", cond, set, 1);
    }
    return ok;
}

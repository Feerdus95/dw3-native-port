/* The UI documents' elements (ui_doc_int.h): each one made into a node, a "use" into its component's tree, a "repeat" into one a row. */
#include <SDL3/SDL.h>
#include <string.h>
#include "ui_doc_int.h"

static void defaults(UiProps *p, int type) {
    SDL_memset(p, 0, sizeof *p);
    p->visible = 1, p->opacity = 1, p->scale[0] = p->scale[1] = 1, p->pivot[0] = p->pivot[1] = 0.5f;
    p->tint = p->color = 0xFFFFFFFFu, p->size = 10, p->line_sp = 1, p->line_w = 1, p->thick = 4, p->a1 = 360;
    if (type == N_GROUP || type == N_RECT || type == N_SHAPE || type == N_NINE || type == N_BAR || type == N_ARC || type >= N_COUNT) {
        p->w = p->h = 100, p->wpct = p->hpct = 1;
    }
    if (type == N_BAR) p->fill.kind = 1, p->fill.n = 1, p->fill.s[0].c = 0xFF3EC800u;
    if (type == N_ARC) p->fill.kind = 1, p->fill.n = 1, p->fill.s[0].c = 0xFFFFFFFFu, p->a0 = -90, p->a1 = 270;
}

int doc_new_node(Ctx *c, int type, const char *id, int parent) {
    UiTheme *t = c->t;
    UiNode *n;

    if (t->nnode >= UI_MAX_NODES || ++c->nodes_in_screen > 2048) {
        ERR(c, "%s: more than %d elements", c->file, t->nnode >= UI_MAX_NODES ? UI_MAX_NODES : 2048);
        return -1;
    }
    n = &t->node[t->nnode];
    SDL_memset(n, 0, sizeof *n);
    n->type = type, n->parent = parent, n->child = n->next = -1, n->screen = c->screen;
    n->vis_expr = n->val_expr = n->max_expr = n->frame_expr = n->img_expr = n->xb_expr = n->yb_expr = -1;
    n->depth = parent >= 0 ? t->node[parent].depth + 1 : 0;
    SDL_strlcpy(n->id, id, sizeof n->id);
    defaults(&n->base, type);
    if (parent >= 0) { /* last among its siblings */
        int *at = &t->node[parent].child;

        while (*at >= 0) at = &t->node[*at].next;
        *at = t->nnode;
    }
    return t->nnode++;
}

static Json *component(Ctx *c, const char *name) {
    int i;

    for (i = c->ncomp - 1; i >= 0; i--) {
        if (strcmp(c->comp[i].name, name) == 0) return c->comp[i].j;
    }
    return NULL;
}

static int params_push(Ctx *c, Json *decl, Json *given, const char *comp) {
    Json *m;
    int ok = 1;

    for (m = given != NULL ? given->child : NULL; m != NULL; m = m->next) {
        if (decl == NULL || json_get(decl, m->key) == NULL) {
            ERR(c, "%s: %s: params: '%s' is not a parameter of %s", c->file, c->path, m->key, comp);
            ok = 0;
        }
    }
    for (m = decl != NULL ? decl->child : NULL; m != NULL; m = m->next) {
        Json *v = given != NULL ? json_get(given, m->key) : NULL;

        if (c->npar >= MAX_PARAM) {
            ERR(c, "%s: %s: too many parameters", c->file, c->path);
            return 0;
        }
        if (v == NULL) v = json_get(m, "default");
        if (v == NULL) {
            ERR(c, "%s: %s: %s needs the parameter '%s'", c->file, c->path, comp, m->key);
            ok = 0;
        }
        c->par[c->npar].name = m->key;
        c->par[c->npar].v = doc_val(c, v);
        c->npar++;
    }
    return ok;
}

/* "use": the component's tree under a group that takes the use's own placement */
static int use(Ctx *c, Json *e, int parent, const char *name, Json *extra_params, int index, const char *item) {
    Json *comp = component(c, name), *size, *states, *ov, *m;
    char idbuf[48];
    int id, i, save = c->npar, ok = 1;

    if (comp == NULL) {
        ERR(c, "%s: %s: component: no component '%s'", c->file, c->path, name);
        return 0;
    }
    for (i = 0; i < c->nstack; i++) {
        if (strcmp(c->stack[i], name) == 0) {
            ERR(c, "%s: %s: component '%s' uses itself", c->file, c->path, name);
            return 0;
        }
    }
    if (c->nstack >= 16) {
        ERR(c, "%s: %s: components nested deeper than 16", c->file, c->path);
        return 0;
    }
    {
        char b2[48];
        const char *eid = doc_gstr(c, json_get(e, "id"), b2, sizeof b2);

        if (index >= 0) SDL_snprintf(idbuf, sizeof idbuf, "%s%d", eid ? eid : "item", index);
        else SDL_strlcpy(idbuf, eid ? eid : name, sizeof idbuf);
    }
    id = doc_new_node(c, N_GROUP, idbuf, parent);
    if (id < 0) return 0;
    if ((size = json_get(comp, "size")) != NULL) {
        float s[2];

        if (doc_nums(c, size, "size", s, 2, 0)) c->t->node[id].base.w = s[0], c->t->node[id].base.h = s[1], c->t->node[id].base.wpct = c->t->node[id].base.hpct = 0;
    }
    if (index < 0) { /* a repeat's items are placed by its layout */
        Json tmp = *e;

        tmp.child = NULL;
        for (m = e->child; m != NULL; m = m->next) {
            if (strcmp(m->key, "component") && strcmp(m->key, "params") && strcmp(m->key, "override") && strcmp(m->key, "type") && strcmp(m->key, "id") &&
                strcmp(m->key, "states") && strcmp(m->key, "transition") && strcmp(m->key, "anim") && strcmp(m->key, "comment")) {
                Json one = *m;

                one.next = NULL;
                tmp.child = &one;
                ok &= doc_props(c, &tmp, N_GROUP, &c->t->node[id].base);
            }
        }
    }
    /* the parameters: index and item first, so the given ones can use them */
    if (index >= 0) {
        c->par[c->npar].name = "index";
        SDL_memset(&c->par[c->npar].tmp, 0, sizeof(Json));
        c->par[c->npar].tmp.type = 'n', c->par[c->npar].tmp.num = index;
        c->par[c->npar].v = &c->par[c->npar].tmp;
        c->npar++;
        c->par[c->npar].name = "item";
        SDL_strlcpy(c->par[c->npar].str, item, sizeof c->par[0].str);
        SDL_memset(&c->par[c->npar].tmp, 0, sizeof(Json));
        c->par[c->npar].tmp.type = 's', c->par[c->npar].tmp.str = c->par[c->npar].str;
        c->par[c->npar].v = &c->par[c->npar].tmp;
        c->npar++;
    }
    {
        int base = c->npar;

        ok &= params_push(c, json_get(comp, "params"), extra_params, name);
        (void)base;
    }
    c->stack[c->nstack++] = name;
    ok &= doc_elements(c, json_get(comp, "elements"), id);
    /* the component's states, by its elements' ids */
    if ((states = json_get(comp, "states")) != NULL) {
        for (m = states->child; m != NULL; m = m->next) {
            Json *w = doc_get(c, m, "when"), *set = doc_get(c, m, "set");
            int cond = doc_expr(c, w, "states.when");

            if (cond < 0 || set == NULL || set->type != '{') {
                ERR(c, "%s: %s: state '%s' needs 'when' and 'set'", c->file, c->path, m->key ? m->key : "?");
                ok = 0;
                continue;
            }
            ok &= doc_state(c, id, m->key, cond, set, 0);
        }
    }
    c->nstack--;
    c->npar = save;
    /* the user's overrides of the instance's elements */
    if (index < 0 && (ov = doc_get(c, e, "override")) != NULL) {
        for (m = ov->child; m != NULL; m = m->next) {
            int target = doc_find_in(c->t, id, m->key);
            Json *o = doc_val(c, m);

            if (target < 0 || o == NULL || o->type != '{') {
                ERR(c, "%s: %s: override: '%s' is no element of %s", c->file, c->path, m->key, name);
                ok = 0;
            } else ok &= doc_props(c, o, c->t->node[target].type, &c->t->node[target].base);
        }
    }
    if (index < 0) {
        ok &= doc_extras(c, e, id);
        ok &= doc_own_states(c, e, id);
    }
    return ok;
}

static int element(Ctx *c, Json *e, int parent) {
    char idb[48], tb[24], pathsave[256];
    const char *id, *ty;
    int type, n, ok = 1;

    e = doc_val(c, e);
    if (e == NULL || e->type != '{') {
        ERR(c, "%s: %s: an element is an object", c->file, c->path);
        return 0;
    }
    ty = doc_gstr(c, json_get(e, "type"), tb, sizeof tb);
    id = doc_gstr(c, json_get(e, "id"), idb, sizeof idb);
    for (type = 0; ty != NULL && UI_TYPES[type] != NULL && strcmp(UI_TYPES[type], ty) != 0; type++) {
    }
    SDL_strlcpy(pathsave, c->path, sizeof pathsave);
    if (strlen(c->path) + (id ? strlen(id) : 1) + 2 < sizeof c->path) {
        if (c->path[0]) SDL_strlcat(c->path, "/", sizeof c->path);
        SDL_strlcat(c->path, id ? id : "?", sizeof c->path);
    }
    if (ty == NULL || UI_TYPES[type] == NULL) {
        ERR(c, "%s: %s: type: '%s' is not one of the element types", c->file, c->path, ty ? ty : "(none)");
        ok = 0;
    } else if (id == NULL || id[0] == 0) {
        ERR(c, "%s: %s: an element needs an id", c->file, c->path);
        ok = 0;
    } else if (parent >= 0 && c->t->node[parent].depth + 1 > UI_MAX_DEPTH) {
        ERR(c, "%s: %s: nested deeper than %d", c->file, c->path, UI_MAX_DEPTH);
        ok = 0;
    } else {
        int sib;

        for (sib = parent >= 0 ? c->t->node[parent].child : -1; sib >= 0; sib = c->t->node[sib].next) {
            if (strcmp(c->t->node[sib].id, id) == 0) {
                ERR(c, "%s: %s: the id '%s' is used twice here", c->file, c->path, id);
                ok = 0;
                break;
            }
        }
    }
    if (ok && type == T_USE) {
        char cb[48];
        const char *cn = doc_gstr(c, json_get(e, "component"), cb, sizeof cb);
        Json *m;

        for (m = e->child; m != NULL; m = m->next) {
            if (!doc_in_keys(doc_keys[T_USE], m->key)) ERR(c, "%s: %s: unknown property '%s' for a use", c->file, c->path, m->key), ok = 0;
        }
        ok = ok && cn != NULL && use(c, e, parent, cn, doc_get(c, e, "params"), -1, NULL);
    } else if (ok && type == T_REPEAT) {
        char lb[96], cb[48];
        const char *list = doc_gstr(c, json_get(e, "list"), lb, sizeof lb), *cn = doc_gstr(c, json_get(e, "component"), cb, sizeof cb);
        float max = 16;
        int g, i, idx[2];
        Json tmp = *e, *m, *keep = NULL, **at = &keep;

        doc_num(c, doc_get(c, e, "max"), "max", &max, NULL);
        if (list == NULL || cn == NULL || ui_binding_parse(&c->t->prov, list, idx) < 0 || c->t->prov.defs[ui_binding_parse(&c->t->prov, list, idx)].type != UI_T_LIST) {
            ERR(c, "%s: %s: repeat needs 'list' (a list binding) and 'component'", c->file, c->path);
            ok = 0;
        } else if (max < 1 || max > 128) {
            ERR(c, "%s: %s: max: 1 to 128", c->file, c->path);
            ok = 0;
        } else if ((g = doc_new_node(c, N_GROUP, id, parent)) >= 0) {
            Json copies[24];
            int nc = 0;

            for (m = e->child; m != NULL && nc < 24; m = m->next) { /* its own placement and layout, as a group's */
                if (doc_in_keys(doc_keys[N_GROUP], m->key) && strcmp(m->key, "type") && strcmp(m->key, "id") && strcmp(m->key, "states") && strcmp(m->key, "transition") &&
                    strcmp(m->key, "anim") && strcmp(m->key, "visible")) {
                    copies[nc] = *m, copies[nc].next = NULL;
                    *at = &copies[nc], at = &copies[nc].next, nc++;
                }
            }
            tmp.child = keep;
            ok &= doc_props(c, &tmp, N_GROUP, &c->t->node[g].base);
            if (c->t->node[g].base.layout == 0) c->t->node[g].base.layout = 2;
            for (i = 0; i < (int)max && ok; i++) {
                char item[96], cond[128];
                int inst;

                SDL_snprintf(item, sizeof item, "%s[%d]", list, i);
                ok &= use(c, e, g, cn, doc_get(c, e, "params"), i, item);
                inst = c->t->nnode - 1;
                while (inst >= 0 && c->t->node[inst].parent != g) inst = c->t->node[inst].parent;
                if (inst >= 0) {
                    char err[120];

                    SDL_snprintf(cond, sizeof cond, "%s > %d", list, i);
                    c->t->node[inst].vis_expr = ui_expr_parse(c->t, cond, err, sizeof err);
                }
            }
            ok &= doc_extras(c, e, g);
            ok &= doc_own_states(c, e, g);
        }
    } else if (ok) {
        n = doc_new_node(c, type, id, parent);
        if (n < 0) ok = 0;
        else {
            ok &= doc_props(c, e, type, &c->t->node[n].base);
            if (type == N_IMAGE && c->t->node[n].base.img == NULL && json_get(e, "bind") == NULL) {
                ERR(c, "%s: %s: an image needs 'src' or 'bind'", c->file, c->path);
                ok = 0;
            }
            if (type == N_NINE && c->t->node[n].base.img == NULL) ERR(c, "%s: %s: a nine needs 'src'", c->file, c->path), ok = 0;
            if ((type == N_BAR || type == N_ARC || type == N_NUMBER) && json_get(e, "bind") == NULL) ERR(c, "%s: %s: a %s needs 'bind'", c->file, c->path, ty), ok = 0;
            if (!c->t->node[n].base.wpct && json_get(e, "w") != NULL && (c->t->node[n].base.w < 0 || c->t->node[n].base.w > c->cw * 4)) ERR(c, "%s: %s: w: out of range", c->file, c->path), ok = 0;
            if (!c->t->node[n].base.hpct && json_get(e, "h") != NULL && (c->t->node[n].base.h < 0 || c->t->node[n].base.h > c->ch * 4)) ERR(c, "%s: %s: h: out of range", c->file, c->path), ok = 0;
            ok &= doc_extras(c, e, n);
            if (json_get(e, "children") != NULL) ok &= doc_elements(c, json_get(e, "children"), n);
            ok &= doc_own_states(c, e, n);
        }
    }
    SDL_strlcpy(c->path, pathsave, sizeof c->path);
    return ok;
}

int doc_elements(Ctx *c, Json *list, int parent) {
    Json *e;
    int ok = 1;

    list = doc_val(c, list);
    if (list == NULL) return 1;
    if (list->type != '[') {
        ERR(c, "%s: %s: elements: a list expected", c->file, c->path);
        return 0;
    }
    for (e = list->child; e != NULL; e = e->next) ok &= element(c, e, parent);
    return ok;
}

/* The fields of a Digimon mod's manifest, each read and checked, and what is wrong with them */
#include <math.h>
#include "digimon_mods_int.h"

static const char *what(Check *c, const char *key) {
    static char buf[64];

    SDL_snprintf(buf, sizeof buf, "%s%s", c->ctx, key);
    return buf;
}

void mod_reject(Check *c, const char *fmt, ...) {
    va_list ap;

    if (c->e->reason[0] == 0) {
        va_start(ap, fmt);
        SDL_vsnprintf(c->e->reason, sizeof c->e->reason, fmt, ap);
        va_end(ap);
    }
}

void mod_warn(Check *c, const char *fmt, ...) {
    size_t n = SDL_strlen(c->e->warn);
    va_list ap;

    if (n > 0 && n + 2 < sizeof c->e->warn) {
        SDL_memcpy(c->e->warn + n, "; ", 3), n += 2;
    }
    va_start(ap, fmt);
    SDL_vsnprintf(c->e->warn + n, sizeof c->e->warn - n, fmt, ap);
    va_end(ap);
}

/* A whole number of KEY in LO..HI into *out (DEF when it isn't there, which a REQUIRED one doesn't allow) */
int mod_whole(Check *c, Json *o, const char *key, long lo, long hi, long def, int required, int *out) {
    Json *j = json_get(o, key);

    *out = (int)def;
    if (BAD(c)) {
        return 0;
    }
    if (j == NULL) {
        if (required) {
            mod_reject(c, "%s is missing", what(c, key));
        }
        return 0;
    }
    if (j->type != 'n') {
        mod_reject(c, "%s must be a number", what(c, key));
    } else if (j->num != floor(j->num)) {
        mod_reject(c, "%s must be a whole number, it is %g", what(c, key), j->num);
    } else if (j->num < lo || j->num > hi) {
        mod_reject(c, "%s is %.0f, but it can be %ld to %ld", what(c, key), j->num, lo, hi);
    } else {
        *out = (int)j->num;
        return 1;
    }
    return 0;
}

/* The list KEY of whole numbers in LO..HI into out[0..n-1]; how many it had */
int mod_list(Check *c, Json *o, const char *key, int *out, int n, long lo, long hi, int length) {
    Json *a = json_get(o, key);
    int len = 0;

    if (a == NULL || BAD(c)) {
        return 0;
    }
    if (a->type != '[') {
        mod_reject(c, "%s must be a list", what(c, key));
        return 0;
    }
    len = json_len(a);
    if (len != n && (length == EXACT || (length == UP_TO && len > n))) {
        mod_reject(c, "%s has %d values, it needs %s%d", what(c, key), len, length == UP_TO ? "up to " : "", n);
        return len;
    }
    if (len != n && length == ABOUT) {
        mod_warn(c, "%s has %d values of %d (%s)", what(c, key), len, n, len < n ? "the rest are 0" : "the rest are ignored");
    }
    for (int i = 0; i < len && i < n; i++) {
        Json *v = json_at(a, i);

        if (v->type != 'n' || v->num != floor(v->num) || v->num < lo || v->num > hi) {
            mod_reject(c, "%s[%d] must be a whole number from %ld to %ld", what(c, key), i, lo, hi);
            return len;
        }
        out[i] = (int)v->num;
    }
    return len;
}

/* A text of KEY into out[size]: ASCII, which is all the game's font has */
void mod_text(Check *c, Json *o, const char *key, char *out, int size, int required) {
    Json *j = json_get(o, key);

    if (BAD(c)) {
        return;
    }
    if (j == NULL) {
        if (required) {
            mod_reject(c, "%s is missing", what(c, key));
        }
        return;
    }
    if (j->type != 's') {
        mod_reject(c, "%s must be a text", what(c, key));
    } else if ((int)SDL_strlen(j->str) >= size) {
        mod_reject(c, "%s has %d characters, it can have %d", what(c, key), (int)SDL_strlen(j->str), size - 1);
    } else {
        for (const char *s = j->str; *s; s++) {
            if ((unsigned char)*s < 0x20 || (unsigned char)*s > 0x7E) {
                mod_reject(c, "%s has characters the game's font doesn't have, it can use only plain ASCII (0x20 to 0x7E)", what(c, key));
                return;
            }
        }
        SDL_strlcpy(out, j->str, size);
    }
}

/* true, false, 0 or 1 */
int mod_flag(Check *c, Json *o, const char *key, int def) {
    Json *j = json_get(o, key);

    if (j == NULL || BAD(c)) {
        return def;
    }
    if (j->type == 'b' || (j->type == 'n' && (j->num == 0 || j->num == 1))) {
        return j->num != 0;
    }
    mod_reject(c, "%s must be true, false, 0 or 1", what(c, key));
    return def;
}

/* the keys an object has that are not KNOWN: one warning */
void mod_unknown_keys(Check *c, Json *o, const char *const *known, int n) {
    char names[96] = "";
    int count = 0;

    for (Json *k = o != NULL ? o->child : NULL; k != NULL; k = k->next) {
        int i = 0;

        while (i < n && SDL_strcmp(k->key, known[i]) != 0) {
            i++;
        }
        if (i == n && count++ < 3) {
            SDL_snprintf(names + SDL_strlen(names), sizeof names - SDL_strlen(names), "%s%s", count > 1 ? ", " : "", k->key);
        }
    }
    if (count > 0) {
        mod_warn(c, "%sunknown key%s: %s%s", c->ctx, count > 1 ? "s" : "", names, count > 3 ? ", ..." : "");
    }
}

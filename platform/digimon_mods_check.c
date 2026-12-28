/* --- one manifest, checked --- */
#include <math.h>
#include <stdlib.h>
#include "platform.h"
#include "bytes.h"
#include "digimon_mods_int.h"

static void check_techs(Check *c, Json *techs) {
    static const char *const LANGS[5] = {"en", "fr", "it", "de", "es"};
    static const char *const KEYS[] = {"name", "help", "from", "mp", "power", "element_power", "element", "script"};

    if (techs == NULL || techs->type != '[' || json_len(techs) != 6) {
        mod_reject(c, "techs needs a list of six techniques%s", techs != NULL && techs->type == '[' ? "" : ", it is missing or isn't a list");
        return;
    }
    for (int i = 0; i < 6 && !BAD(c); i++) {
        Json *t = json_at(techs, i), *help;
        NativeModTech *x = &c->m->techs[i];

        SDL_snprintf(c->ctx, sizeof c->ctx, "techs[%d].", i);
        if (t->type != '{') {
            mod_reject(c, "techs[%d] must be an object", i);
            break;
        }
        mod_whole(c, t, "from", 1, NATIVE_MOD_TECH - 1, 61, 0, &x->from); /* a technique of the game's: the mods' own aren't made yet */
        mod_whole(c, t, "mp", 0, 65535, 10, 0, &x->mp);
        mod_whole(c, t, "power", 0, 65535, 100, 0, &x->power);
        mod_whole(c, t, "element_power", 0, 255, 1, 0, &x->element_power);
        mod_whole(c, t, "element", 0, 255, x->element_power > 1 ? 2 : 1, 0, &x->element);
        mod_whole(c, t, "script", 0, 255, 0, 0, &x->script);
        if (x->script == 5 || x->script == 12) {
            mod_warn(c, "techs[%d].script %d is one of the game's special scripts", i, x->script);
        }
        mod_text(c, t, "name", x->name, sizeof x->name, 0);
        if (x->name[0] == 0 && !BAD(c)) {
            mod_warn(c, "techs[%d] has no name", i);
        }
        if ((help = json_get(t, "help")) != NULL && help->type != '{') {
            mod_reject(c, "techs[%d].help must be an object", i);
        }
        for (int l = 0; l < 5 && !BAD(c); l++) { /* a language without its own line takes the English */
            mod_text(c, help, LANGS[l], x->help[l], sizeof x->help[l], 0);
            if (x->help[l][0] == 0) {
                SDL_strlcpy(x->help[l], x->help[0], sizeof x->help[l]);
            }
        }
        if (x->help[0][0] == 0 && !BAD(c)) {
            mod_reject(c, "techs[%d].help.en is missing or empty (the other languages use it when they have no line)", i);
        }
        mod_unknown_keys(c, t, KEYS, 8);
    }
    c->ctx[0] = 0;
}

static void check_pair(Check *c, Json *pair) {
    static const char *const KEYS[] = {"ids", "element", "element_power", "shift", "scripts", "motions"};
    NativeMod *m = c->m;
    int ids[2] = {0, 0};

    if (pair->type != '{') {
        mod_reject(c, "pair must be an object");
        return;
    }
    SDL_strlcpy(c->ctx, "pair.", sizeof c->ctx);
    if (json_get(pair, "ids") == NULL) {
        mod_reject(c, "pair.ids is missing");
    }
    mod_list(c, pair, "ids", ids, 2, 1, 65535, EXACT);
    m->pair[0] = ids[0], m->pair[1] = ids[1];
    if (!BAD(c) && ids[0] == ids[1]) {
        mod_reject(c, "pair.ids names the same Digimon (%d) twice", ids[0]);
    } else if (!BAD(c) && (ids[0] == m->id || ids[1] == m->id)) {
        mod_reject(c, "pair.ids names the mod itself (%d): nothing can fuse into it", m->id);
    }
    mod_whole(c, pair, "element", 0, 255, 2, 0, &m->pair_element);
    mod_whole(c, pair, "element_power", 0, 255, 48, 0, &m->pair_element_power);
    mod_whole(c, pair, "shift", -32768, 32767, 0, 0, &m->pair_shift);
    mod_list(c, pair, "scripts", m->dna_scripts, 3, 0, 32767, ABOUT);
    mod_list(c, pair, "motions", m->dna_motions, 3, 0, 32767, ABOUT);
    mod_unknown_keys(c, pair, KEYS, 6);
    c->ctx[0] = 0;
}

static void check_effects(Check *c, Json *fx) {
    NativeMod *m = c->m;

    if (fx->type != '[' || json_len(fx) > 16) {
        mod_reject(c, "effects must be a list of up to 16 pairs");
        return;
    }
    for (Json *e = fx->child; e != NULL && !BAD(c); e = e->next) {
        Json *id = json_at(e, 0), *fid = json_at(e, 1);

        if (e->type != '[' || json_len(e) != 2 || id->type != 'n' || fid->type != 'n' || id->num != floor(id->num) || fid->num != floor(fid->num) ||
            id->num < 1 || id->num > 65535 || fid->num < 1 || fid->num >= NATIVE_MAX_FIDS) {
            mod_reject(c, "effects[%d] must be [effect id 1 to 65535, file 1 to %d]", m->fx_n, NATIVE_MAX_FIDS - 1);
            return;
        }
        for (int i = 0; i < m->fx_n; i++) {
            if (m->fx[i][0] == (int)id->num) {
                mod_reject(c, "effect id %d is in effects twice", (int)id->num);
                return;
            }
        }
        m->fx[m->fx_n][0] = (int)id->num, m->fx[m->fx_n][1] = (int)fid->num;
        m->fx_n++;
    }
}

/* The model's file in its place, readable as the game reads it (a table of offsets, the entries subs asks for inside the file, the scripts
   pair asks for among its scripts), and no file of the game's disc replaced by it. Enabled mods only */
static void check_files(Check *c) {
    NativeMod *m = c->m;
    char path[1200];
    uint8_t *f;
    size_t size;
    uint32_t first, off;
    char missing[96] = "";
    int count;

    if (native_disc_file(m->fid)) {
        mod_reject(c, "fid %d is a file of the game's disc: data/mods/%04d.bin would replace it in the whole game", m->fid, m->fid);
        return;
    }
    SDL_snprintf(path, sizeof path, "%s/mods/%04d.bin", data_dir(), m->fid);
    if ((f = SDL_LoadFile(path, &size)) == NULL) {
        mod_reject(c, "the model data/mods/%04d.bin isn't there", m->fid);
        return;
    }
    first = size >= 4 ? rd32(f) : 0; /* the first offset is where the entries start: the table before it has first / 4 of them */
    if (size < 4 || first < 4 || first % 4 != 0 || first > size) {
        mod_reject(c, "the model data/mods/%04d.bin isn't a model file (its table of entries starts at %u, in a file of %u bytes)", m->fid, (unsigned)first,
                   (unsigned)size);
        SDL_free(f);
        return;
    }
    count = (int)(first / 4);
    for (int i = 0; i < 3; i++) {
        if (m->subs[i] >= count) {
            mod_reject(c, "subs[%d] is %d, but the model has %d entries", i, m->subs[i], count);
            break;
        }
        off = rd32(f + 4 * m->subs[i]); /* an entry starts after the table and has at least its first word (every entry the game reads is one) */
        if (off < first || (uint64_t)off + 4 > size) {
            mod_reject(c, "subs[%d] (entry %d) starts at %u, outside the model's data (%u to %u)", i, m->subs[i], (unsigned)off, (unsigned)first, (unsigned)size);
            break;
        }
    }
    if (!BAD(c) && m->pair[0] > 0) { /* the scripts finale() reads, by the same rules it reads them with */
        const char *why = "";
        int scripts = 0;

        for (int i = 0; i < 3 && !BAD(c); i++) {
            uint32_t from, to;

            switch (native_mod_script_at(f, size, m->dna_scripts[i], &from, &to, &scripts, &why)) {
            case MOD_SCRIPT_NONE:
                mod_warn(c, "the model has no scripts' archive (entry 41): the fusion plays only its motions");
                i = 3;
                break;
            case MOD_SCRIPT_BAD:
                mod_reject(c, "pair.scripts[%d] (script %d): %s", i, m->dna_scripts[i], why);
                break;
            default:
                break;
            }
        }
    }
    SDL_free(f);
    if (!BAD(c)) { /* the partner whose record (cameras, face, distance) the mod's is made from; no fighters' file to look in: nothing to say */
        uint8_t *fighters = NULL;
        long n = native_read_raw(NATIVE_FIGHTERS_FILE, &fighters);

        if (n > 0 && !native_fighter_has_record(fighters, n, m->like)) {
            mod_reject(c, "like %d isn't a partner of the game's fighters' file (259 is ExVeemon's)", m->like);
        }
        free(fighters); /* calloc'd by native_read_raw: not SDL's heap */
    }
    if (BAD(c)) {
        return;
    }
    for (int i = 0; i < m->fx_n; i++) { /* a technique's model that isn't there just plays without it */
        if (!native_disk_file(m->fx[i][1])) {
            SDL_snprintf(missing + SDL_strlen(missing), sizeof missing - SDL_strlen(missing), "%s%04d.bin", missing[0] ? ", " : "", m->fx[i][1]);
        }
    }
    if (missing[0]) {
        mod_warn(c, "the effect models %s aren't there", missing);
    }
}

/* A new mod's identity: 0x80000000 | FNV-1a 32 of its uid (native.h) */
unsigned native_uid_identity(const char *uid) {
    unsigned h = 2166136261u;

    for (; *uid; uid++) {
        h = (h ^ (unsigned char)*uid) * 16777619u;
    }
    return 0x80000000u | h;
}

/* The manifest ROOT of folder E into a NativeMod, or the reason it can't be one */
void mod_check(Entry *e, Json *root, NativeMod *m) {
    static const char *const KEYS[] = {"schema_version", "author", "version", "enabled", "id", "uid", "fid", "name", "like", "subs", "template",
                                       "hp_permille", "mp_permille", "stats", "resists", "status", "learn", "known", "needs", "techs",
                                       "signatures", "tired", "portrait_dz", "face", "pair", "effects"};
    Check chk = {e, m, 1, ""}, *c = &chk;
    Json *j;
    int v;

    if (root->type != '{') {
        mod_reject(c, "digimon.json must hold an object");
        return;
    }
    if ((j = json_get(root, "schema_version")) != NULL) {
        if (mod_whole(c, root, "schema_version", 1, 1000000, 1, 0, &v) && v > NATIVE_MOD_SCHEMA) {
            mod_reject(c, "schema_version %d is for a newer port (this one reads up to %d)", v, NATIVE_MOD_SCHEMA);
        }
    }
    for (const char *const *k = KEYS + 1; k < KEYS + 3; k++) {
        if ((j = json_get(root, *k)) != NULL && j->type != 's') {
            mod_warn(c, "%s should be a text", *k);
        }
    }
    c->enabled = mod_flag(c, root, "enabled", 1);
    if (mod_whole(c, root, "id", -2147483647L, 2147483647L, 0, 0, &v)) { /* only the four ids of the mods from before uid are kept */
        if (v >= NATIVE_MOD_FIRST_ID && v <= NATIVE_MOD_LEGACY_LAST) {
            m->id = v;
        } else {
            mod_warn(c, "id %d is ignored: only 472 to 475, the ids of the first mods, are kept (uid names a mod)", v);
        }
    }
    mod_text(c, root, "uid", m->uid, sizeof m->uid, 0);
    for (char *u = m->uid; *u && !BAD(c); u++) {
        if (!SDL_isalnum((unsigned char)*u) && *u != '.' && *u != '_' && *u != '/' && *u != '-') {
            mod_reject(c, "uid can have only letters, digits and . _ / -");
        }
        *u = (char)SDL_tolower((unsigned char)*u);
    }
    if (m->uid[0] != 0 && SDL_strlen(m->uid) < 3) {
        mod_reject(c, "uid has %d characters, it needs 3 to 63", (int)SDL_strlen(m->uid));
    }
    mod_whole(c, root, "fid", 1, NATIVE_MAX_FIDS - 1, 0, 1, &m->fid);
    e->id = m->id, e->fid = m->fid;
    mod_text(c, root, "name", m->name, sizeof m->name, 0);
    if (m->name[0] == 0 && !BAD(c)) { /* the folder's name, as long as the name can be */
        SDL_strlcpy(m->name, e->folder, sizeof m->name);
        if (SDL_strlen(e->folder) >= sizeof m->name) {
            mod_warn(c, "name is missing and the folder's is cut to %d characters", (int)sizeof m->name - 1);
        }
    }
    SDL_strlcpy(e->name, m->name, sizeof e->name);
    if (!BAD(c) && m->uid[0] == 0 && m->id == 0) { /* author/name, lower case, spaces as - */
        const char *author = (j = json_get(root, "author")) != NULL && j->type == 's' && j->str[0] ? j->str : "unknown";

        SDL_snprintf(m->uid, sizeof m->uid, "%s/%s", author, m->name);
        for (char *u = m->uid; *u; u++) {
            *u = *u == ' ' ? '-' : (char)SDL_tolower((unsigned char)*u);
        }
        mod_warn(c, "uid is missing, it is made from author and name (%s): changing either makes it another Digimon in the saves", m->uid);
    }
    m->identity = m->id != 0 ? (unsigned)m->id : native_uid_identity(m->uid);
    e->identity = m->identity;
    SDL_strlcpy(e->uid, m->uid, sizeof e->uid);
    mod_whole(c, root, "like", 1, 65535, 259, 0, &m->like);
    mod_whole(c, root, "template", 0, NATIVE_MOD_DATA - 1, 40, 0, &m->template); /* the game's entries: the mods' own are made after it */
    if (m->template == 52 || m->template == 54) {
        mod_warn(c, "template %d is one of the game's empty placeholder entries", m->template);
    }
    mod_whole(c, root, "hp_permille", 1, 2000, 1000, 0, &m->hp_permille);
    mod_whole(c, root, "mp_permille", 1, 2000, 1000, 0, &m->mp_permille);
    if (json_get(root, "subs") == NULL) {
        mod_warn(c, "subs is missing, [0, 0, 0] is used");
    }
    mod_list(c, root, "subs", m->subs, 3, 0, 65535, EXACT);
    mod_list(c, root, "stats", m->stats, 5, 0, 65535, ABOUT);
    mod_list(c, root, "resists", m->resists, 7, 0, 65535, ABOUT);
    mod_list(c, root, "status", m->status, 5, 0, 255, ABOUT);
    mod_list(c, root, "learn", m->learn, 6, 0, 255, ABOUT);
    mod_list(c, root, "known", m->known, 5, 0, 255, ABOUT);
    for (int i = 0; i < 6 && !BAD(c); i++) {
        if (m->learn[i] > 99 || (i < 5 && m->known[i] > 99)) {
            mod_warn(c, "learn and known levels go up to 99");
            break;
        }
    }
    if (json_get(root, "needs") != NULL) {
        mod_list(c, root, "needs", m->needs, 4, 0, 99, EXACT);
        for (int i = 0; i < 4 && !BAD(c); i += 2) {
            if (m->needs[i] > NATIVE_MOD_DATA) {
                mod_reject(c, "needs[%d] is %d: the Digimon are the game's entries, 1 to %d (or 0 for none)", i, m->needs[i], NATIVE_MOD_DATA);
            } else if (m->needs[i] > 0 && m->needs[i + 1] < 1) {
                mod_reject(c, "needs[%d] is the level of Digimon %d, it can be 1 to 99", i + 1, m->needs[i]);
            }
        }
        if (!BAD(c) && (m->needs[0] > 0) != (m->needs[2] > 0)) {
            mod_warn(c, "needs does nothing unless both Digimon (1st and 3rd value) are set");
        }
    }
    check_techs(c, json_get(root, "techs"));
    mod_whole(c, root, "signatures", -1000000, 1000000, 1, 0, &v);
    m->signatures = SDL_clamp(v, 1, 6);
    if (v != m->signatures && !BAD(c)) {
        mod_warn(c, "signatures %d is brought to %d (1 to 6)", v, m->signatures);
    }
    m->tired = mod_flag(c, root, "tired", 0);
    mod_whole(c, root, "portrait_dz", -32768, 32767, 0, 0, &m->portrait_dz);
    if (json_get(root, "face") != NULL) {
        int face[19] = {0};

        v = mod_list(c, root, "face", face, 19, 0, 254, UP_TO); /* 255 ends the table */
        for (int i = 0; i < v && i < 19; i++) {
            m->face[i] = (unsigned char)face[i], m->face_n = i + 1;
        }
        if (!BAD(c) && v % 2 != 0) {
            mod_warn(c, "face has an odd number of values (part, frames, ...)");
        }
    }
    if ((j = json_get(root, "pair")) != NULL) {
        check_pair(c, j);
    }
    if ((j = json_get(root, "effects")) != NULL) {
        check_effects(c, j);
    }
    mod_unknown_keys(c, root, KEYS, (int)SDL_arraysize(KEYS));
    if (!BAD(c) && c->enabled) {
        check_files(c);
    }
    e->status = BAD(c) ? NATIVE_MOD_REJECTED : c->enabled ? NATIVE_MOD_LOADED : NATIVE_MOD_DISABLED;
}

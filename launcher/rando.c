/* The randomizer's run (rando_page.c is its page): its seed (native.ini's rando_seed, eight hexadecimal digits) and the names of its files.
   The run is the seed, the categories and the ranges (include/native_rando.h); while the randomizer is on, the Saves page and
   the home's team are of its own card, saves/rando-<seed>-<id>.mcd. */
#include "launcher.h"
#include "../include/native_rando.h"

enum { HISTORY = 32 };
static Uint32 s_seed[HISTORY]; /* the seeds seen since the settings were read: Left goes back to one passed by mistake */
static int s_count, s_at;      /* 0: there is no seed yet */
static bool s_dirty;
static char s_text[12];

/* exactly eight hexadecimal digits, with blanks around them or not */
static bool parse_seed(const char *s, Uint32 *seed)
{
    Uint32 v = 0;
    int n = 0;
    while (SDL_isspace((unsigned char)*s)) {
        s++;
    }
    for (; SDL_isxdigit((unsigned char)*s); s++, n++) {
        v = v << 4 | (Uint32)(SDL_isdigit((unsigned char)*s) ? *s - '0' : SDL_toupper((unsigned char)*s) - 'A' + 10);
    }
    while (SDL_isspace((unsigned char)*s)) {
        s++;
    }
    if (n != 8 || *s) {
        return false;
    }
    *seed = v;
    return true;
}

static void set_seed(Uint32 seed)
{
    if (s_count == HISTORY) {
        SDL_memmove(s_seed, s_seed + 1, sizeof s_seed - sizeof s_seed[0]);
        s_count--;
    }
    s_seed[s_count++] = seed;
    s_at = s_count - 1;
    s_dirty = true;
}

void rando_load(void)
{
    char v[32];
    s_count = s_at = 0;
    s_dirty = false;
    if (ini_get("native.ini", "rando_seed", v, sizeof v)) { /* read as the game does, whatever was typed there */
        s_seed[s_count++] = (Uint32)SDL_strtoul(v, NULL, 16);
    }
}

bool rando_edit(IniEdit *edit)
{
    if (s_dirty) {
        SDL_snprintf(s_text, sizeof s_text, "%08X", (unsigned)s_seed[s_at]);
        *edit = (IniEdit){"rando_seed", s_text, false};
    }
    return s_dirty;
}

void rando_saved(void) { s_dirty = false; }

void rando_need_seed(void)
{
    if (!s_count) {
        rando_step(1);
    }
}

void rando_step(int dir)
{
    if (dir < 0 || s_at + 1 < s_count) {
        s_dirty |= s_at + dir >= 0 && s_count;
        s_at = SDL_max(s_at + dir, 0);
    } else {
        SDL_Time now = 0;
        SDL_GetCurrentTime(&now);
        set_seed(SDL_rand_bits() ^ (Uint32)now ^ (Uint32)(now >> 32));
    }
}

void rando_value(char *out, int size)
{
    if (s_count) {
        SDL_snprintf(out, size, "%08X", (unsigned)s_seed[s_at]);
    } else {
        SDL_strlcpy(out, "-", size);
    }
}

const char *rando_card(void)
{
    static char base[32];
    if (!option_int(O_RANDOMIZER)) {
        return "card1";
    }
    const Uint32 seed = s_count ? s_seed[s_at] : 0;
    unsigned cats = 0;
#define CATEGORY(up, low) cats |= option_int(O_RANDO_##up) ? 1u << RC_##up : 0;
#define RANGE(up, low, usual, readers) option_int(O_RANDO_##up),
    RANDO_CATEGORIES(CATEGORY)
    int range[RR_COUNT] = {RANDO_RANGES(RANGE)};
#undef CATEGORY
#undef RANGE
    native_rando_order(range);
    native_rando_base(base, seed, native_rando_id(seed, cats, range));
    return base;
}

static void open_spoiler(void)
{
    char path[1300];
    SDL_snprintf(path, sizeof path, "%s/../saves/%s.spoiler.txt", path_data(), rando_card());
    if (!option_int(O_RANDOMIZER) || !SDL_GetPathInfo(path, NULL)) {
        g_app.note = L->s[S_RN_NO_SPOILER];
    } else {
        SDL_OpenURL(path);
    }
}

void rando_activate(int id)
{
    char v[16];
    if (id == S_RN_COPY) {
        rando_need_seed();
        rando_value(v, sizeof v);
        g_app.note = SDL_SetClipboardText(v) ? L->s[S_RN_COPIED] : NULL;
    } else if (id == S_RN_PASTE) {
        char *text = SDL_GetClipboardText();
        Uint32 seed;
        const bool ok = text && parse_seed(text, &seed);
        if (ok) {
            set_seed(seed);
        }
        g_app.note = L->s[ok ? S_RN_PASTED : S_RN_BAD];
        SDL_free(text);
    } else if (id == S_RN_PREV || id == S_RN_NEW) {
        rando_step(id == S_RN_NEW ? 1 : -1);
    } else if (id == S_RN_SPOILER) {
        open_spoiler();
    } else if (id == S_RN_RESET) {
        options_reset_rando();
    }
}

/* the seeds typed or pasted, Left and Right over them, and the card's name; the settings read are put back after */
int rando_selftest(void)
{
    static const char *const BAD[] = {"", "1234567", "123456789", "1234567G", "1234 5678", "0x123456"};
    char v[16];
    Uint32 seed = 0;
    int bad = !parse_seed(" 1a2B3c4D\r\n", &seed) || seed != 0x1A2B3C4D;
    for (int i = 0; i < (int)SDL_arraysize(BAD); i++) {
        bad += parse_seed(BAD[i], &seed);
    }
    s_count = s_at = 0;
    rando_value(v, sizeof v);
    bad += SDL_strcmp(v, "-") != 0;
    rando_step(-1); /* nothing to go back to */
    bad += s_count || s_dirty;
    for (Uint32 i = 0; i < HISTORY + 3; i++) {
        set_seed(i);
    }
    bad += s_count != HISTORY || s_seed[s_at] != HISTORY + 2;
    rando_step(-1);
    bad += s_seed[s_at] != HISTORY + 1;
    rando_step(1);
    bad += s_seed[s_at] != HISTORY + 2 || s_count != HISTORY;
    IniEdit e = {0};
    bad += !rando_edit(&e) || SDL_strcmp(e.key, "rando_seed") || SDL_strcmp(e.value, "00000022");
    set_seed(0x1A2B3C4D);
    options_reset_rando();
    bad += SDL_strcmp(rando_card(), "card1") != 0;
    option_step(O_RANDOMIZER, 1);
    char first[32];
    SDL_strlcpy(first, rando_card(), sizeof first);
    bad += SDL_strncmp(first, "rando-1A2B3C4D-", 15) || SDL_strlen(first) != 23;
    option_step(O_RANDO_EXP, 1); /* the EXP isn't part of a run, nor are the other tabs' defaults */
    options_reset();
    bad += SDL_strcmp(first, rando_card()) != 0;
    option_step(O_RANDO_MUSIC, 1);
    bad += SDL_strcmp(first, rando_card()) == 0;
    option_step(O_RANDO_MUSIC, 1);
    option_step(O_RANDO_HP_MIN, 1); /* a range is part of it while something reads it */
    bad += SDL_strcmp(first, rando_card()) == 0;
    option_step(O_RANDO_VITALS, 1);
    SDL_strlcpy(first, rando_card(), sizeof first);
    option_step(O_RANDO_HP_MIN, 1);
    bad += SDL_strcmp(first, rando_card()) != 0;
    options_reset_rando();
    set_seed(0xA78F8B44); /* the first version's run with these options keeps its card */
    option_step(O_RANDOMIZER, 1);
    bad += SDL_strcmp(rando_card(), "rando-A78F8B44-36F7A7CA") != 0;
    options_load();
    if (bad) {
        SDL_Log("randomizer: %d wrong", bad);
    }
    return bad;
}

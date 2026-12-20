/* Native port: the field menu's screens tell the interface theme what they show (native_ui_field.h, platform/ui_field_menu.c). Included by the
   patched screens after the game's headers (it needs its types); every function is static inline, and a screen the theme does not draw is
   left to the game (nufBegin gives 0 and nothing else here is called). */
#ifndef NATIVE_FIELD_UI_H
#define NATIVE_FIELD_UI_H

/* A window's text as UTF-8, empty when it holds none or is hidden (the lines of a text of two lines are spaced) */
static inline void nufText(TextWindow *w, char *out, s32 cap) {
    const unsigned char *sub[6];
    int sublen[6];
    s32 j;

    out[0] = 0;
    if (w == NULL || !w->visible || w->text[0].data == NULL) {
        return;
    }
    for (j = 0; j < 6; j++) {
        sub[j] = w->text[j].data;
        sublen[j] = w->text[j].len;
    }
    native_ui_text_sub(w->text[0].data + w->start, sub, sublen, out, cap);
}

/* The same for a window of two lines, each in its own string */
static inline void nufLines(TextWindow *w, char *l1, char *l2, s32 cap) {
    const unsigned char *sub[6];
    int sublen[6];
    s32 j;

    l1[0] = l2[0] = 0;
    if (w == NULL || !w->visible || w->text[0].data == NULL) {
        return;
    }
    for (j = 0; j < 6; j++) {
        sub[j] = w->text[j].data;
        sublen[j] = w->text[j].len;
    }
    native_ui_field_lines(w->text[0].data + w->start, sub, sublen, l1, l2, cap);
}

/* String ID of text file FILE as UTF-8, up to its first control code */
static inline void nufString(s32 file, s32 id, char *out, s32 cap) {
    TextTools tools;
    char *text;
    char *str;

    out[0] = 0;
    initTextTools(&tools);
    text = FILE_CACHE.load(TEXT_FILE(file));
    if (text != NULL && (str = tools.getString(text, id)) != NULL) {
        native_ui_utf8((const u8 *)str, out, cap);
    }
}

/* A string of the menu's text file */
static inline void nufLabel(s32 id, char *out, s32 cap) {
    nufString(TEXT_STATUS, id, out, cap);
}

/* Starts a push: 0 when the theme does not draw the screen (kind NUF_MENU: "field_menu", NUF_LIST: "field_list", NUF_INN: "field_inn");
   else f is cleared and given the game's words */
static inline s32 nufBegin(NativeUiField *f, s32 kind) {
    if (!native_ui_hides(kind == NUF_LIST ? "field_list" : kind == NUF_INN ? "field_inn" : "field_menu")) {
        return 0;
    }
    __builtin_memset(f, 0, sizeof *f);
    f->kind = kind;
    f->sel = f->first = f->item_sel = -1;
    nufLabel(2, f->hp_label, sizeof f->hp_label);
    nufLabel(3, f->mp_label, sizeof f->mp_label);
    nufLabel(1, f->level_label, sizeof f->level_label);
    return 1;
}

/* Card I of the party: its page is in when NAME (its name's window) is showing; its numbers are the game's own totals, as of now */
static inline void nufCard(NativeUiField *f, s32 i, TextWindow *name) {
    PartnerTotals stats;
    PartnerStats *info;
    s16 slots[4];
    s32 partner = GAME.funcs.getPartyMember(i);
    s32 digimon;
    s32 who[7];
    DigimonData *data;

    if (partner < 0) {
        return;
    }
    info = GAME.funcs.getPartnerStats(partner);
    GAME.funcs.computeStats(partner, &stats);
    f->ncards = i + 1 > f->ncards ? i + 1 : f->ncards;
    f->card[i].on = name != NULL && name->visible;
    native_ui_utf8((const u8 *)info->name, f->card[i].name, sizeof f->card[i].name);
    f->card[i].partner = partner;
    f->card[i].level = stats.stats[STAT_LEVEL];
    f->card[i].hp = stats.stats[STAT_HP];
    f->card[i].max_hp = stats.stats[STAT_MAX_HP];
    f->card[i].mp = stats.stats[STAT_MP];
    f->card[i].max_mp = stats.stats[STAT_MAX_MP];
    f->card[i].health = f->card[i].hp <= 0 ? 2 : f->card[i].hp < f->card[i].max_hp;
    /* the Digimon the battle starts it as (its own unless the lab picked another), whose tags the HUD shows */
    digimon = DIGIMON_DATA[partner].id;
    if (GAME.funcs.getPartnerSlots(partner, slots) > 0 && GAME.partners[partner].battleDigivolve != 0) {
        digimon = GAME.partners[partner].battleDigivolve;
    }
    data = GET_DIGIMON(digimon);
    native_ui_who(who, data != NULL ? data->nameId : 0, f->card[i].level, 0);
    f->card[i].species = who[0];
    f->card[i].element = who[2];
    f->card[i].attribute = who[3];
}

/* The title band and the help band (its lines: HELP the window of the first, HELP2 of the second, either may be NULL) */
static inline void nufBands(NativeUiField *f, TextWindow *title, TextWindow *help, TextWindow *help2) {
    char l1[160];
    char l2[160];

    nufText(title, f->title, sizeof f->title);
    nufLines(help, f->help[0], l1, sizeof f->help[0]);
    nufText(help2, l2, sizeof l2);
    if (l1[0] != 0) {
        __builtin_memcpy(f->help[1], l1, sizeof l1);
    }
    if (l2[0] != 0) {
        __builtin_memcpy(f->help[1], l2, sizeof l2);
    }
    f->help_lines = f->help[1][0] != 0 ? 2 : f->help[0][0] != 0 ? 1 : 0;
}

/* Appends " " and TAIL to the string in DST (of CAP bytes) */
static inline void nufJoin(char *dst, s32 cap, const char *tail) {
    s32 n = 0;

    while (dst[n] != 0) {
        n++;
    }
    if (n > 0 && n + 1 < cap) {
        dst[n++] = ' ';
    }
    while (*tail != 0 && n + 1 < cap) {
        dst[n++] = *tail++;
    }
    dst[n] = 0;
}

/* The BIT panel, while the money's window is showing */
static inline void nufMoney(NativeUiField *f, TextWindow *money) {
    f->money = GAME.money;
    f->money_on = money != NULL && money->visible;
    nufLabel(5, f->money_label, sizeof f->money_label);
}

/* Ends a push: the theme draws, and no text window of the game is */
static inline void nufEnd(NativeUiField *f) {
    native_ui_field(f);
    native_ui_field_hide_windows();
}

#endif

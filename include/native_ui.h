/* Native port: what the patched game sources tell the interface theme (platform/ui_game.c, ui_battle.c) and ask it. Plain types only:
   the platform never includes the decomp's headers. Included by native.h. */
#ifndef NATIVE_UI_H
#define NATIVE_UI_H

/* Whether a screen of the active theme takes the place of the game's own drawing of it ("battle_hud"...): 1 = skip drawing the original */
int native_ui_hides(const char *screen);
/* A text window of a hidden screen: its text still runs (control codes, paging) but nothing of it is drawn. Called every frame the screen is up;
   the mark lapses on its own a moment after the calls stop */
void native_ui_hide_window(const void *window);
int native_ui_window_hidden(const void *window);
/* The game fades the screen to black (level 0..255, every frame of the fade): the theme, drawn above it, goes dark with it. At the end its
   screens go without their closing animations: they must not come back over the black */
void native_ui_dim(int level);
/* Diagnostics (DW3_UI_DEBUG=1 writes ui_debug.log next to the exe): native_ui_sample() is 1 for the frames that are logged (one in 30) */
int native_ui_sample(void);
void native_ui_log(const char *fmt, ...);
/* 1 when the field menu's screens are drawn on the theme's 16:9 canvas (widescreen on, a window as wide as 16:9, the theme has "field_map"): the map shows whole in width */
int native_ui_map_wide(void);
/* The game's text bytes as UTF-8 (names for the theme); stops at the end or a control code */
void native_ui_utf8(const unsigned char *raw, char *out, int cap);
/* Where a booster's own part of its NAME, in the game's bytes, starts: its number ("Booster 02a"), in Japanese, without one, what follows "Bo." */
static inline int native_booster_number(const unsigned char *name) {
    int dot = 0, i;

    for (i = 0; name[i] != 0; i += name[i] == 1 && name[i + 1] != 0 ? 2 : 1) {
        if (name[i] >= 0x04 && name[i] <= 0x0D) {
            return i;
        }
        if (name[i] == 1 && name[i + 1] == 5) { /* '.' */
            dot = i + 2;
        }
    }
    return dot;
}
/* The same for a text of several lines (descriptions): line breaks and page breaks become spaces */
void native_ui_text(const unsigned char *raw, char *out, int cap);

/* The same with the text buffers a window fills in (control code 02 05 nn): sub[n] and its length, n = 0..5 */
void native_ui_text_sub(const unsigned char *raw, const unsigned char *const sub[6], const int sublen[6], char *out, int cap);
void native_ui_text_lines(const unsigned char *raw, const unsigned char *const sub[6], const int sublen[6], char *out, int cap); /* its line breaks kept */

/* The area name banner (FIELDSTG_updateBanner), every frame it draws: how far its three bands reach over and under y 87, where they open from
   ([0] the bright line, [1] the lighter band, [2] the dark one), and its thin line's 1 or 0. For the sides of the 16:9 window (platform/ui_banner.c) */
typedef struct {
    int up[3], down[3], thin;
} NativeUiBanner;
void native_ui_banner(const NativeUiBanner *b);

/* The battle HUD (FIGHTSTG_drawHud, every frame it draws) */
typedef struct {
    int hp[2], hp_max[2];       /* [0] the partner's, [1] the enemy's; hp is the eased value on screen */
    int mp[2], mp_max[2];       /* the same for MP; -1 for a temporary Digimon, which spends none */
    int gauge;                  /* the technique gauge, 0..1000 */
    char name[2][32];           /* UTF-8 */
    int slots[2][3];            /* -1 nobody, 0 well, 1 hurt, 2 down, 3 with a status */
    int party_health[2][3];     /* by number: [0] the Digimon in front, then the others in slot order (as the switch menu lists them); -1 nobody, 0 well, 1 hurt, 2 down */
    int flags[2];               /* BattleFighter.flags of the Digimon in front (poison 1, paralysis 2, confusion 4, sleep 8, no switch 0x10, no digivolve 0x20); 0 when down */
    int active[2];              /* the slot in front */
    int level[2];               /* the Digimon's level in front */
    int tags[2];                /* 2: its species is known (native_ui_species), 0 not */
    char attribute[2][24], element[2][24];
    int element_id[2];          /* 1..10 as the strings; 1..7 have an icon among the menu sprites; 0 unknown */
    int attribute_id[2];        /* 1 vaccine, 2 data, 3 virus, 4 free, 5 variable; 0 unknown */
    int species[2];             /* the game's nameId (native_ui_species), 0 unknown */
    int weaks[2];               /* how many elements it is weak to */
    char weak[2][64];           /* their names */
    char weak_label[24];
    int matchup;                /* the partner against the enemy: 0 unknown, 1 advantage, 2 even, 3 disadvantage */
    char matchup_label[24];
    int weak_elems;             /* the enemy in front's elements a magic hit does over x1 to (resistance under 100), from its battle table entry */
    int weak_elem[7];           /* the element, 1..7 as the resistances (the menu sprites' icon 42 + it) */
    char hp_label[16], mp_label[16]; /* the game's own words for HP and MP (its battle menu's texts 14 and 13) */
} NativeUiBattle;
void native_ui_battle(const NativeUiBattle *b);
/* The button of the player's blast by its gauge (blast_manual), every frame the HUD is up, whichever theme: 0 none, 1 the gauge is full, 2 and the button starts it now */
void native_ui_blast(int button);
/* The next turns (turn_order), every frame the turn's menu is up, whichever theme: whose species and whether it is the enemy's, as the command under the cursor would leave them; a change of order slides (turns[].shift) */
#define NUI_TURNS 4
void native_ui_turns(const int species[NUI_TURNS], const int foe[NUI_TURNS]);
/* Fills a side's species tags from the game's nameId, in the game's language (platform/ui_digimon.c) */
void native_ui_species(NativeUiBattle *b, int side, int name_id, int language);
void native_ui_matchup(NativeUiBattle *b, int name_id, int foe_id, int language);

/* The partner's picture beside the command menu (FIGHTSTG_drawPartnerViewFrame), every frame its frame is drawn: the theme's screen "battle_view" frames it */
void native_ui_view(void);

/* A list menu of the battle (command, techniques...), every frame it is up: the rows as the game's own windows hold them */
enum { NUI_MENU_COMMANDS, NUI_MENU_TECHS, NUI_MENU_ITEMS, NUI_MENU_SWITCH, NUI_MENU_CONFUSED, NUI_MENU_DIGIVOLVE, NUI_MENU_SWITCHIN, NUI_MENU_PAIR, NUI_MENU_MESSAGE, NUI_MENU_COUNT };
#define NUI_MENU_ROWS 8
typedef struct {
    int count, sel, locked;        /* the page's rows, the one the cursor is on, a pick made */
    int page, pages;               /* techniques and items: the page shown and how many there are */
    char label[NUI_MENU_ROWS][48]; /* UTF-8 */
    int enabled[NUI_MENU_ROWS];    /* 0: greyed out */
    int kind[NUI_MENU_ROWS];       /* techniques: 0 plain, 2 the signature one, 3 passed on; switch: 1 has a pair technique */
    int val[NUI_MENU_ROWS][4];     /* techniques: MP cost, the edge against the enemy in front (1 over x1, -1 under, 0 even or no damage),
                                      its multiplier in hundredths (0 no damage) and its element (1..7 as the resistances, 0 none);
                                      items: how many; switch: HP, max HP, MP, max MP */
    int who[NUI_MENU_ROWS][7];     /* switch, switch-in, digivolve: the row's Digimon, its species (the game's nameId, 0 unknown), level
                                      (-1 none), element and attribute ids (as NativeUiBattle's) and, switch, its state (as slots) main status (native_ui_status) and health (0 well, 1 hurt, 2 down, whatever its status);
                                      pair: [0] the Digimon coming in */
    int info[2];                   /* techniques: the fighter's MP and max MP (-1 for a temporary Digimon) */
    char desc[192];                /* techniques and items: the text of the one under the cursor */
    char power[48];                /* techniques: the power of the one under the cursor (tech_power); empty none */
    int icon[NUI_MENU_ROWS];       /* techniques and items: the original's icon, a frame of the menu sprites */
    char tag[2][16];               /* the game's own short words on the menu: techniques and pair "MP"; items the count's; switch "HP", "MP" */
} NativeUiMenu;
void native_ui_menu(int menu, const NativeUiMenu *m);
/* Fills a row's who[] (NativeUiMenu) from the game's nameId: species, level, element and attribute ids, state (platform/ui_digimon.c) */
void native_ui_who(int who[7], int name_id, int level, int state);
/* The main status of a fighter's BattleFighter.flags as the HUD shows it: 0 none, 1 poison, 2 paralysis, 3 confusion, 4 sleep, 5 can't switch
   or run, 6 can't digivolve; the one that costs the player most first (sleep, paralysis, confusion, poison, then the two restrictions) */
int native_ui_status(int flags);

/* The partner info beside the digivolve and switch-in menus: one of its three pages, every frame it is up */
typedef struct {
    int page;                 /* 0 the stats, 1 the Digimon's techniques, 2 those the others can pass on */
    int level;                /* techniques pages: -1 for none */
    int stat[13];             /* strength, defense, spirit, wisdom, speed, charisma, then the seven resistances (up to 999) */
    int cut[3];               /* 1: strength, defense or speed is reduced (the original's purple) */
    int tech_count;
    char tech[6][32];         /* UTF-8 */
    int tech_kind[6];         /* 2 the Digimon's own, 3 one passed on */
    int tech_icon[6];         /* the original's icon, a frame of the menu sprites; 0 none */
    char level_label[16];     /* techniques pages: the game's word for level */
} NativeUiInfo;
void native_ui_partner_info(const NativeUiInfo *i);

/* The text a message window has typed on its page, split in its lines (control code 02 01), with the window's text buffers put in: fills m->count and m->label */
void native_ui_message_page(const unsigned char *text, int start, int end, const unsigned char *const sub[6], const int sublen[6], NativeUiMenu *m);

/* The battle report (FightReport and its partners' panels), every frame it is up */
typedef struct {
    int header, footer;            /* how far the header and footer bands are faded in, 0..1000 */
    int gain, gain_on;             /* the exp the partner on show gets, while it is shown */
    char exp_label[16], lv_label[16]; /* the game's own words for them */
    char dv_gain[16];              /* the DV exp that partner's Digimon get, while the header is up: "10", "10 / 50" when they differ; empty none */
} NativeUiReport;
void native_ui_report(const NativeUiReport *r);
typedef struct {
    int fade;                      /* the panel, 0..1000: 0 not there yet */
    int level_blink, selected, slot_sel; /* the level's flash step, 1..11, 0 none; the cursor is on this panel; the slot under it, -1 none */
    char name[24], level[8], exp[12];    /* UTF-8; the exp is the number as it rolls */
    char slot_name[3][24], slot_level[3][8];
    int slot_on[3], slot_blink[3]; /* the Digimon is there; its level's flash step, 1..11, 0 none */
    int portrait;                  /* the partner's picture now, a frame of the report's sprites */
    char slot_dv_left[3][8];       /* the DV exp left to the Digimon's next level; empty none (level 99) */
    int slot_dv_fill[3];           /* that level's progress, 0..1000 */
    int slot_dv_gain[3];           /* 1: this report gives the slot's Digimon DV exp */
    int slot_dv_next[3];           /* how far that gain, still to come, takes the progress, 0..1000; 0 none */
} NativeUiReportPartner;
void native_ui_report_partner(int index, const NativeUiReportPartner *p);
/* The battle's Scan panel (screen "battle_scan", scan_enemy): the enemy in front, read live from the battle, every frame the panel is up */
#define NUI_SCAN_STATS 5
#define NUI_SCAN_RESISTS 12 /* room for more elements than the game's seven */
typedef struct {
    char name[32];                 /* UTF-8 */
    int level;
    char family[24];               /* empty: the game has no name for its families */
    int attribute_id, element_id;  /* as NativeUiBattle's; 0 unknown (native_ui_scan_tags) */
    char attribute[24], element[24];
    int stat_icon[NUI_SCAN_STATS]; /* a frame of the menu sprites */
    int stat[NUI_SCAN_STATS];      /* attack, defense, spirit, wisdom, speed as the battle works them out */
    int resists;                   /* the rows of resist */
    int resist_icon[NUI_SCAN_RESISTS], resist_element[NUI_SCAN_RESISTS], resist[NUI_SCAN_RESISTS]; /* icon 0: none */
    int has_drop;
    int drop_odds;                 /* the chance it leaves the item when the battle is won, in 10000ths: one roll a battle among the enemies
                                      holding items; 10000 for a tree's prize, which takes its place */
    char drop[48];                 /* the item's name */
    int has_steal;                 /* the partner has a technique that steals (Picking or Snapping Claw) and there is something to steal */
    int steal_odds, steal_bonus;   /* the chance a landed hit of the best of them steals, in 10000ths; steal_bonus: steal_pity's part of it */
    char stats_label[24], elements_label[24], weak_label[24], resist_label[24], drop_label[24], back_label[24], steal_label[24];
} NativeUiScan;
void native_ui_scan(const NativeUiScan *s);
/* Fills the attribute, the element and the labels in the game's language from the game's nameId (platform/ui_digimon.c) */
void native_ui_scan_tags(NativeUiScan *s, int name_id, int language);

/* The field menu's Status screen and the two panels it opens (screens "field_status": its choice, "field_digivolve", "field_equip"; platform/ui_field_status.c),
   pushed every frame one of them is up. The texts are the game's own windows' (its language), the numbers its data. */
#define NUI_ST_STATS 16 /* the 6 stats, the 7 resistances of the game, then 3 more elements the game has no value for yet (-1) */
typedef struct {
    int mode;                      /* 1 the choice (Digivolution or Equipment), 2 the digivolution panel, 3 the equipment panel */
    int state;                     /* mode 2: 1 the partner's own entry, 2 a slot, 3 the question about a slot, 4 its answer, 5 its techniques;
                                      mode 3: 1 the equipment slots, 2 the items for one */
    int partner;                   /* the party member's id (GAME.partners): its portrait */
    int sel;                       /* the row the cursor is on in the list being asked; -1 none */
    int sel2;                      /* the row chosen before it (the slot whose techniques or question it is; the equipment slot whose items), -1 none */
    char title[40];
    char help[2][100];             /* the help band's two lines */
    char name[24];                 /* the partner's name */
    int name_id, level, hp, hp_max, mp, mp_max;
    int exp, tp;
    char exp_label[16], tp_label[16];
    int stat[NUI_ST_STATS];        /* strength, defense, spirit, wisdom, speed, charisma, 7 resistances (up to 999), 3 more: -1 none */
    int after[NUI_ST_STATS];       /* equipment: the same with the item under the cursor */
    int dir[NUI_ST_STATS];         /* equipment: -1 lower with it, 0 the same, 1 higher */
    int cut[NUI_ST_STATS];         /* 1: reduced (the original's purple) */
    char entry[24];                /* digivolution: the Digimon whose stats and techniques are shown */
    char level_label[16];
    int entry_level;               /* its level; -1 none (the partner's own entry) */
    char slot[3][24];              /* the partner's Digimon: name */
    int slot_level[3], slot_on[3], slot_active[3]; /* its level, it is there, it is the one the partner starts battles as */
    char option[2][32];            /* the choice's or the question's rows */
    char tech[6][32];              /* the shown Digimon's techniques */
    int tech_icon[6], tech_kind[6], tech_on[6]; /* a frame of the menu sprites; 0 white, 1 yellow (its own), 2 green (passed on) */
    char mp_label[16];
    int mp_cost;                   /* the technique under the cursor; -1 none */
    char eq[6][32];                /* the six equipment slots: what they hold, or their name when empty */
    int eq_icon[6], eq_empty[6], eq_grey[6]; /* icon; 1 empty; 1 held by a two-handed weapon */
    char slot_label[16], slot_name[24], slot_item[32];      /* equipment items: the slot's word and what it holds */
    int slot_item_icon;
    char item[8][32];              /* equipment items: the 8 rows shown ("none" first) */
    int item_icon[8], item_qty[8], item_ok[8], item_none[8]; /* qty owned; 0 the partner can't equip it; 1 the row takes the item off */
    int item_count, more_up, more_down;
} NativeUiStatus;
void native_ui_fstatus(const NativeUiStatus *s);

extern int g_dv_indicator; /* dv_indicator: the DV exp display a theme is asked for, 0 number and bar, 1 bar, 2 number (mods.c) */

#endif

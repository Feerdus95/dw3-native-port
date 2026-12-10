/* Native port: what the patched game sources tell the HD interface (platform/ui_game.c, ui_battle.c) and ask it. Plain types only:
   the platform never includes the decomp's headers. Included by native.h. */
#ifndef NATIVE_UI_H
#define NATIVE_UI_H

/* Whether a screen of the active HD theme takes the place of the game's own drawing of it ("battle_hud"...): 1 = skip drawing the original */
int native_ui_hides(const char *screen);
/* A text window of a hidden screen: its text still runs (control codes, paging) but nothing of it is drawn. Called every frame the screen is up;
   the mark lapses on its own a moment after the calls stop */
void native_ui_hide_window(const void *window);
int native_ui_window_hidden(const void *window);
/* Diagnostics (DW3_UI_DEBUG=1 writes ui_debug.log next to the exe): native_ui_sample() is 1 for the frames that are logged (one in 30) */
int native_ui_sample(void);
void native_ui_log(const char *fmt, ...);
/* The game's text bytes as UTF-8 (names for the theme); stops at the end or a control code */
void native_ui_utf8(const unsigned char *raw, char *out, int cap);
/* The same for a text of several lines (descriptions): line breaks and page breaks become spaces */
void native_ui_text(const unsigned char *raw, char *out, int cap);

/* The same with the text buffers a window fills in (control code 02 05 nn): sub[n] and its length, n = 0..5 */
void native_ui_text_sub(const unsigned char *raw, const unsigned char *const sub[6], const int sublen[6], char *out, int cap);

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
    int drop_chance;               /* the battle table's itemChance: in 1024ths, less one */
    char drop[48];                 /* the item's name */
    char stats_label[24], elements_label[24], weak_label[24], resist_label[24], drop_label[24], back_label[24];
} NativeUiScan;
void native_ui_scan(const NativeUiScan *s);
/* Fills the attribute, the element and the labels in the game's language from the game's nameId (platform/ui_digimon.c) */
void native_ui_scan_tags(NativeUiScan *s, int name_id, int language);

extern int g_dv_indicator; /* dv_indicator: the DV exp display a theme is asked for, 0 number and bar, 1 bar, 2 number (mods.c) */

#endif

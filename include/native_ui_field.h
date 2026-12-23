/* Native port: what the field menu's screens tell the interface theme (platform/ui_field_menu.c). Plain types only: the platform never
   includes the decomp's headers. Included by native.h. The patched screens (patches/src/engine/menu/field_menu.c and, in patches/src/menus/field_menu,
   item_screen, item_list, sort_screen, tech_screen, card_screen) push one NativeUiField every frame they are up; a theme screen shows
   while they keep coming. Docs: docs/ui-field-menu.md. */
#ifndef NATIVE_UI_FIELD_H
#define NATIVE_UI_FIELD_H

#define NUF_CARDS 3  /* the party's cards */
#define NUF_ROWS 10  /* a panel's rows: the field menu's nine at most */
#define NUF_PAGE 16  /* the item list's page: 8 rows of two */

/* Which theme screen takes the place of the game's drawing: "field_menu" (cards and a panel beside them, the title and help bands),
   "field_list" (the item list's panel and its band), "field_inn" (the inn: the cards, the money, the question and its price) */
enum { NUF_NONE, NUF_MENU, NUF_LIST, NUF_INN, NUF_KINDS };

/* What stands beside the cards (NUF_MENU) */
enum { NUF_PANEL_NONE, NUF_PANEL_ROWS, NUF_PANEL_TECHS, NUF_PANEL_ITEM, NUF_PANEL_CHOICE };

typedef struct {
    int kind;                      /* NUF_MENU, NUF_LIST or NUF_INN */
    int panel;                     /* NUF_PANEL_*: rows (the field menu, the item lists, the quit question), techniques, the item in use, a two-way choice */
    char title[64];                /* the title band: UTF-8, the game's text */
    char help[2][160];             /* the help band's lines */
    char note[48];                 /* the band's second line, right: a technique's MP */
    int help_lines;                /* 0 no band, 1, 2 */

    int ncards;                    /* the party's size */
    struct {
        int on;                    /* its page is in */
        char name[32];             /* UTF-8 */
        int partner;               /* 0..7: the picture */
        int species;               /* the game's nameId, for the tags; 0 unknown */
        int level, hp, max_hp, mp, max_mp;
        int element, attribute;    /* as the battle HUD's: 1..10, 1..5; 0 unknown */
        int health;                /* 0 well, 1 hurt, 2 down */
    } card[NUF_CARDS];
    int sel;                       /* the card the cursor is on, -1 none */
    int first;                     /* the order screen: the card picked first, -1 none */
    int arrow;                     /* the order screen's swap arrow: 0 none, 1 between cards 1 and 2, 2 between 2 and 3, 3 between 1 and 3 */

    int nrows, row_sel, row_locked;/* the panel's rows, the one under the cursor, a pick made (the cursor greys) */
    char row_title[48];            /* techniques, the choice: the panel's heading */
    char row[NUF_ROWS][40];
    int row_enabled[NUF_ROWS];     /* 0: greyed out */
    int row_cost[NUF_ROWS];        /* techniques: the MP */
    int row_icon[NUF_ROWS];        /* techniques: a frame of the menu sprites, 0 none */

    int money, money_on;
    char money_label[16];
    char hp_label[16], mp_label[16], level_label[16]; /* the game's words */

    int nitems, item_sel;          /* the list's page: its items and the one under the cursor, -1 none */
    int page, pages;               /* from 1 */
    int has_prev, has_next;
    char item_name[NUF_PAGE][40];
    int item_icon[NUF_PAGE];       /* a frame of the menu sprites, 72..99 */
    int item_count[NUF_PAGE];
    char chosen[40];               /* the item in use: its name */
    int chosen_icon, equipped, owned; /* its category icon and how many are equipped and owned */
    char equipped_label[16], owned_label[16];
    int ask;                       /* the list's band asks a question (the answers are the rows) */
    int price;                     /* the inn: a night for each Digimon */
    char price_label[40];          /* its words */
} NativeUiField;

void native_ui_field(const NativeUiField *f);
/* A replaced screen's text windows are not drawn (the text still runs): called every frame the screen is up, lapses on its own */
void native_ui_field_hide_windows(void);
/* STSTATUS_drawBackground, each frame the mode (not the field menu's first opening over the field) is up: the backdrop's scroll, 0..95 */
void native_ui_field_bg(int scroll);
int native_ui_field_windows_hidden(void);
/* The text of a window of up to two lines (control code 02 01), the window's text buffers put in: UTF-8 in l1 and l2 */
void native_ui_field_lines(const unsigned char *raw, const unsigned char *const sub[6], const int sublen[6], char *l1, char *l2, int cap);

/* DIGILOG, the journal (patches/src/menus/field_menu/item_list.c, platform/ui_field_journal.c): theme screen "field_journal", pushed every frame
   it is up; the game's own panels are not drawn while the theme has it */
#define NUJ_ROWS 8 /* a page's entries */

typedef struct {
    int tab;                         /* 0 active, 1 done */
    char title[24];                  /* "DIGILOG" */
    char tab_label[32];              /* "< ACTIVE >": the game's own text, with its arrows */
    char list_label[32];             /* the list's heading */
    int count, page, pages;          /* the tab's entries, the page shown from 1 */
    int has_prev, has_next;
    int nrows, sel;                  /* the page's entries, the one under the cursor (-1 none) */
    char row[NUJ_ROWS][48];          /* a story step's title or a side quest's reward */
    int row_main[NUJ_ROWS];          /* 1: a story step still to do (blue) */
    int has_entry;                   /* the chosen entry's parts: */
    int kind;                        /* 0 story, 1 side quest, 2 done */
    char kind_label[24];
    char name[48];
    char place[40];                  /* its field's name, empty: none */
    int mode, has_picture;           /* its field and whether the field's picture (postcards.c) is there */
    int status;                      /* 0 in progress, 1 done, 2 needs an item */
    char record_label[40];           /* the status's heading */
    char status_label[40];           /* "In progress.", "Completed.", "NEEDS" */
    char need[40];
    char reward[40], reward_label[24];
    int reward_icon;                 /* its category's icon, a frame of the menu sprites 72..99 */
    char help[2][160];               /* the entry's text, up to two lines */
    int can_map;                     /* cross shows its area on the map */
    char l1[8], r1[8];               /* the keys or buttons that turn the page (L1 / R1 on a pad) */
    char hint[4][40];                /* the foot's keys: select, the tabs, back, the map */
} NativeUiJournal;
void native_ui_journal(const NativeUiJournal *j);

/* The Tamer's screen (theme screen "field_tamer", include/native_tamer_menu.h pushes it, platform/ui_field_tamer.c shows it): the summary and a
   page for each branch of the skill tree (native_tamer_tree.h). The branch's nodes are in the tree's order. Unlike the others it has no
   drawing of the game's to fall back on: the original interface shows it with the theme "classic" */
#define NUT_NODES 11
#define NUT_NEEDS 4
#define NUT_FEATS 9 /* of the 15, those on the list at once */
enum { NUT_LOCKED, NUT_NEEDED, NUT_OPEN, NUT_LEARNT, NUT_FULL }; /* a node: closed, missing a skill before it, to buy, with a rank, with all */
typedef struct NativeUiTamer {
    int page; /* 0 the summary, 1.. the branches */
    char title[24], page_name[32], page_points[16]; /* page_points: spent in the branch / in all it takes */
    char points_label[24];
    int points; /* free */
    char help[200];
    int ask, answer; /* 1: it asks, and the answer under the cursor (0 yes) */
    int refuse; /* 1: it says there are no points for it */
    char yes[16], no[16];
    int can_upgrade, can_respec;
    char hint_upgrade[24], hint_respec[24], hint_back[24]; /* cross (also what it does while it asks), square, triangle */
    char arrows[16], hint_move[24]; /* the directions' icons and what they do; empty: nothing */
    /* a branch */
    int tiers; /* open */
    char tier[4][24];
    int nnodes, sel;
    int node_id[NUT_NODES], node_state[NUT_NODES], node_rank[NUT_NODES], node_lit[NUT_NODES][2]; /* node_lit: the line from its first / second need */
    char name[48], rank_label[24], rank[8];
    char now_label[24], next_label[24], now[16], next[16]; /* now, next: empty without it */
    int nneeds, need_ok[NUT_NEEDS];
    char need[NUT_NEEDS][64], need_short[NUT_NEEDS][64]; /* need_short: the 4:3 layout's */
    int full;
    char full_label[32], cost_label[24];
    int cost, can_pay;
    /* the summary */
    char rank_name[24], level[16], next_level_label[32], next_level[16];
    int progress; /* of the level, 0..1000 */
    char count_label[4][32];
    int count[4]; /* the points from levels and from achievements, those spent and those free */
    int badges;
    char badge[4][16];
    char prize_label[32], prize[16];
    char feats_label[32], feats[8];
    int feat_first;
    char feat[NUT_FEATS][40];
    int feat_got[NUT_FEATS];
    /* filled in by ui_field_tamer.c, for the 16:9 layout and the 4:3 one: how far the parts under them are pushed */
    int name_h[2], values_h, need_y[NUT_NEEDS][2], move_x, has_move[2], upgrade_x[2], respec_x[2];
    /* and where the branch's skills are (native_tamer_look.h): the tier, the row in quarters, the ranks and the icon; the lines to them, by how
       many tiers they cross (0 none) and how many rows up or down they come from; the first row of the last tier's two, and the rows between */
    int node_tier[NUT_NODES], node_row[NUT_NODES], node_ranks[NUT_NODES], node_icon[NUT_NODES], line_tiers[NUT_NODES][2], line_rows[NUT_NODES][2];
    int choice_row, choice_rows;
} NativeUiTamer;
void native_ui_tamer(const NativeUiTamer *t);

#endif

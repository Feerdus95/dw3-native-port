/* Native port: what the patched game sources (native/patches) call in the
   platform layer. Force-included into every game file (-include native.h). */
#ifndef NATIVE_H
#define NATIVE_H
#include "native_forms.h"
#include "native_tamer.h"
#include "native_cards.h"

/* The heap arena (platform/memory.c); the PSX had 0x800AB800-0x801FF000, ~1.3 MB.
   Bigger on purpose: room for mods and expansions. The file cache, which on the
   PSX freed old files only when an allocation failed, also evicts when its
   slots run out (patches/src/engine/file/file_cache.c) */
#define NATIVE_HEAP_SIZE (6 * 1024 * 1024)

/* A PSX heap address the game hard-codes, at the same offset in the arena */
#define NATIVE_PSX_HEAP_BASE 0x800AB800
#define NATIVE_PSX_HEAP(addr) ((u32)((u8 *)HEAP_BASE + ((addr) - NATIVE_PSX_HEAP_BASE)))

/* getFileSector's fake disc position of a file: fid * span + sector */
#define NATIVE_FILE_SECTOR_SPAN 0x10000

int native_file_exists(int fid);
int native_file_sectors(int fid);
void native_read_file(int fid, int sector, int count, void *dst);
void native_read_start(int fid, int sector, int count, void *dst); /* the same, but done later: native_read_done() says when (files.c) */
int native_read_done(void);
void native_file_keep(int fid); /* this file whole in memory from its next read on, so the others are done at once (files.c) */

/* Waits for the next vsync and runs what an interrupt would have (platform/etc.c) */
void native_wait_vblank(void);
/* 0 for a vsync fast forward adds (the game's ticks between frames shown) */
int native_real_vsync(void);
int native_next_real(void); /* what the game draws now will be shown (fast forward draws only that; etc.c) */
void native_ff_plan(void);  /* drawFrame, before the layers' callbacks: whether the frame they build will be drawn */
int native_ff_built(void);  /* 0 in a fight's frame that fast forward won't draw: its meshes aren't made (model_mesh.c) */
int native_real_time(void); /* the vsyncs shown, as the game counts time (etc.c) */
extern int g_fix_equip_stacking; /* fix_equip_stacking = 1: Search and Counter Crest work beside special weapons (mods.c; FIGHTSTG stats.c patch) */
extern int g_fix_original_bugs; /* fix_original_bugs = 1: the original's bugs put right (mods.c; STFGTREP growth.c, FIGHTSTG events.c, rolls.c, tech_action.c, first_tech.c, action_events.c, battle_camera.c, WFIGHTMN menu.c, CARDGAME battle.c, STITSHOP info.c and FIELDSTG camera.c patches) */
/* rules (mods.c; platform/rebalance.c): the Battle tab's one choice of battle rules, read at start. Two sets, alone or together:
   the elements (extra_elements, below) and the rebalance, whose numbers the game's code reads here: the game's own while it is off */
enum { NATIVE_RULES_DEFAULT, NATIVE_RULES_REBALANCE, NATIVE_RULES_DEFAULT_ELEMENTS, NATIVE_RULES_REBALANCE_ELEMENTS };
extern int g_rules;
extern int native_rebalance_active;
void native_rules_start(void);
void native_rebalance_setup(void); /* the game's engine/game/digimon.c (patched): its techniques */
typedef struct NativeRebalanceTech {
    short tech, dcb, slot; /* the game's technique while row DCB of native_dcb.h is on, or with 0 that row's SLOT-th */
    const char *mod;       /* or a Digimon mod's, by its name */
    short mp, power, element_power, effect_chance; /* -1: as it is */
} NativeRebalanceTech;
int native_rebalance_techs(void);
const NativeRebalanceTech *native_rebalance_tech(int i);
int native_rebalance_id(const NativeRebalanceTech *x);                  /* its technique, 0 while there is none */
int native_rebalance_power(const NativeRebalanceTech *x, int elements); /* its power, less what the elements' table cuts */
#define NATIVE_TURN_LEAST (native_rebalance_active ? 816 : 707)   /* a turn's wait: the faster side acts 1.5 times to 1 at most, not 2 */
#define NATIVE_TURN_MOST (native_rebalance_active ? 1225 : 1414)
#define NATIVE_HIT_SPEED (native_rebalance_active ? 16 : 8)       /* speed over the target's for a point of accuracy in 128 */
#define NATIVE_SPIRIT_SHARE (native_rebalance_active ? 75 : 50)   /* magic: power x (SHARE x spirit / the target's + FIXED) / 100 */
#define NATIVE_SPIRIT_FIXED (native_rebalance_active ? 25 : 50)
#define NATIVE_TAMER_SPEED 2 /* % a rank of the Tamer's Speed skill with the rebalance: 3 without */
/* extra_elements (rules with the elements; mods.c; platform/elements.c): earth, light and nature, the species mod's, as elements of battle: 9, 10 and 11
   as a technique has them (TechData.element). A fighter's resistances to them are kept beside its stats, which have no room: the
   game's code reads a resistance with NATIVE_RESIST and an element's look with NATIVE_LOOK, which are the game's own while it is off */
extern int g_extra_elements;
extern int native_elements_active; /* the option, with a species mod that names elements */
void native_elements_start(void);
void native_elements_setup(void); /* the game's engine/game/digimon.c (patched): the techniques that are of them */
typedef struct NativeElementSwap {
    short tech, dcb, slot; /* the technique: the game's number, or with 0 the SLOT-th of native_dcb.h's row DCB */
    unsigned char element, element_power;
    short power, effect_power; /* 0: as it is */
    signed char impact; /* with effect_recipes, the game's effect whose place its element's impact takes beside the hit (recipes.json's
                             "instead"): 4 slabs, rays or leaves, 5 boulders, columns or vines; 0: the plain hit, in its colours; -1: nor those */
} NativeElementSwap;
int native_elements_swaps(void);
const NativeElementSwap *native_elements_swap(int i);
int native_elements_impact(int tech);     /* its row's, 0 for any other technique */
int native_elements_look(int element);    /* the game's element a hit of it looks as */
int native_elements_opposed(int element); /* the one whose boost of the field weakens it */
int native_elements_enemy(const void *stats, int name_id, int level, const short *resist); /* returns its resistance to dark */
void native_elements_partner(const void *stats, int name_id, int level, int form_name_id, int stage, int more);
int native_elements_stage(int entry, int name_id);
int native_elements_dark(int name_id, int level, int trained, int form_name_id, int form_dark); /* what one of light loses to dark */
int native_elements_resist(const void *stats, int element);
void native_elements_hold(int restore);
#define NATIVE_ELEMENT_NEW(e) (native_elements_active && (e) >= 9 && (e) <= 11)
#define NATIVE_RESIST(s, e) (NATIVE_ELEMENT_NEW(e) ? native_elements_resist((s), (e)) : (s)->resist[(e) - ELEMENT_FIRST])
#define NATIVE_LOOK(e) (NATIVE_ELEMENT_NEW(e) ? native_elements_look(e) : (e))
extern int g_effect_recipes; /* the impacts drawn as they play (platform/fxrecipe.c) */
extern int g_enemy_ai; /* enemy_ai = 1: the enemies pick the action worth the most now (mods.c; battle/battle_mode/enemy_turn.c) */
#define NATIVE_LAST_COPY 440 /* the last enemy's attack: the technique it copied (WFIGHTMN_bringLastEnemy) */
#define NATIVE_LAST_OWN 443  /* and what that is made from: its attack when it copied none */
extern int g_gym_roulette; /* the gym's roulette: 1 shows the game's roll, 2 decides by where it is stopped (menus/gym/result.c) */
void native_gym_roulette_play(void); /* actor.c's: a try begins... */
int native_gym_roulette_holds(void); /* ...whether it still waits for the roulette... */
int native_gym_roulette_worked(int worked); /* ...and its result */
int native_gym_roulette_zoom(void);         /* actor.c's: the frozen partner's scale, 0 if unchanged */
int native_gym_roulette_slow(void);         /* sprite.c's: how much longer the frames last */
int native_gym_roulette_act(int approach, int left, int layerId, int depth); /* actor.c's: each frame, the partner's move */
#define NATIVE_ROULETTE_TEXT 564 /* in native_packs_text: its stop key */
extern int g_encounter_rate, g_always_drop, g_gym_always_works, g_dv_exp_uncapped, g_exp_rate, g_bit_rate, g_proxy_percent, g_card_auto_win, g_card_random_hands, g_card_fair_draw, g_card_rebalance; /* the Difficulty tab (mods.c) */
const void *native_card_rivals(const void *opponent, int entry); /* card_rivals.c */
extern int g_drop_more[2]; /* always_drop: the further items the report gives */
int native_rate(int value, int rate);
static inline int native_min(int a, int b) {
    return a < b ? a : b;
}
extern int g_tamer_level; /* tamer_level = 1: stats past the original's limits (mods.c; native_tamer.h, main/game/stats.c) */
extern int native_stats_wide; /* GAME has them now (main/game/stats.c) */
/* the skill tree (native_tamer_tree.h; main/game/stats.c). native_tamer: what skill NTS_* gives at its rank, 0 with the option off */
int native_tamer(int skill);
int native_tamer_level(void);
int native_tamer_exp(void);          /* the partners' together: the level's */
int native_tamer_feat(int i);        /* one of the 15 achievements, the badges' first (tools/packs_text's NTT_FEAT): whether it is done */
int native_tamer_points(void);       /* in all, spent or not */
const unsigned char *native_tamer_ranks(void); /* the skills', by NTS_* */
int native_tamer_check(int skill);   /* NTC_*: whether it can go up a rank */
int native_tamer_learn(int skill);
int native_tamer_respec_price(void);
int native_tamer_respec(void);       /* 0 when the BIT isn't enough */
int native_tamer_reset_price(int skill); /* the same for one skill, all its ranks */
int native_tamer_reset(int skill);   /* 0 when the BIT isn't enough, or another skill needs it */
int native_tamer_vital(int max);     /* a partner's max HP or MP, with VITALITY */
#define NATIVE_GAUGES (0x10 + native_tamer(NTS_PATIENCE)) /* a pond's tries */
int native_tamer_drop(int chance);   /* an item's chance, in 1024ths, to be left at the end... */
int native_tamer_steal(int chance);  /* ...and to be stolen */
int native_tamer_price(int price);   /* what a shop asks for something... */
int native_tamer_sale(int price);    /* ...and pays for it */
int native_tamer_gain(int gained);   /* the gym's raise of a stat */
extern int FIELDSTG_perfectCast;     /* PERFECT_CAST: the cursor stopped in the middle of the yellow, for the prize of the battle it starts */
int native_tamer_mp(int cost);       /* a technique's MP, with MP_SAVER */
void native_tamer_won(void);         /* a battle was won: the streak */
void native_tamer_rested(void);      /* the inn ends it */
int native_tamer_streak(void);
/* what the battle's report has to tell of the Tamer, the first thing first (report.c): a level gained since FROM (it is moved on), a rank
   the story gave, a prize (given here). 0 when there is nothing left */
enum { NATIVE_NEWS_NONE, NATIVE_NEWS_LEVEL, NATIVE_NEWS_RANK, NATIVE_NEWS_PRIZE };
typedef struct NativeTamerNews {
    int value; /* the level, the rank (1 to 4) or which prize */
    int points, item, count;
} NativeTamerNews;
int native_tamer_news(int *from, NativeTamerNews *news);
void native_tamer_load(const NativeTamerSave *in); /* NULL: nothing kept */
void native_tamer_save(NativeTamerSave *out);
/* in a battle (normal_battle/setup.c, techs.c): the skills that work once in each, and what FINISHING and LAST_BREATH make of
   the damage of HITS hits of SIDE's */
enum { NATIVE_USED_BREATH = 1, NATIVE_USED_OPENING = 2, NATIVE_USED_STEAL = 4 };
extern int WFIGHTMN_tamerUsed;
int WFIGHTMN_finishing(unsigned char side, int damage);
int WFIGHTMN_lastBreath(unsigned char side, int damage, int hits);
void native_tamer_given(unsigned char *ranks); /* --tamer's, a development aid (platform/state.c) */
int native_encounter_step(int rate, int faster);
#define NATIVE_DV_UNCAPPED (g_dv_exp_uncapped || g_exp_rate > 100) /* an EXP multiplier lifts the cap too */
extern int g_fishing_precise; /* fishing_precise = 1: X stops the fishing gauge at once (mods.c; field_mode/gauge.c patch) */
extern int g_steal_pity; /* steal_pity = 1: each failed steal against a species adds 1% to the next against it (mods.c; FIGHTSTG rolls.c patch) */
#define NATIVE_STEAL_IDS 512 /* the battle table's ids are under it */
#define NATIVE_STEAL_UNBLOCKED 65 /* Train Chip V: stealable even in the battles that block stealing (rolls.c, the Scan) */
extern unsigned short g_steal_misses[NATIVE_STEAL_IDS];
extern int g_technique_visuals; /* technique_visuals = 1: mapped player technique effects (mods.c; WFIGHTMN techs.c patch) */
extern int g_sober_disk_shops; /* sober_disk_shops = 1: Wizardmon sells Sober Disk and confused partners can use items */
extern int g_battle_form_name; /* battle_form_name = 1: the battle HUD names the partner's current form (mods.c; STFIGHT hud.c patch) */
/* battle_quick_messages = 1: "Attack!", "Evade!" and the partner's technique aren't shown, damage and healing are numbers over the fighter, and the battle's and the fight report's messages close
   after NATIVE_QUICK_WAIT frames (cross still closes them at once); the ones for a new technique or an item
   wait, as in the original. After Flawe's Mod */
#define NATIVE_QUICK_WAIT 45
/* and damage and healing aren't told: a number over the fighter (platform/numbers.c), its packet {2 words: NATIVE_PRIM_NUMBER
   << 24 | value | colour << 14 | age << 16, its middle's x | top's y << 16} */
#define NATIVE_PRIM_NUMBER 0x19
/* widescreen on the field: the pixels shown past each side of the 320, 0 elsewhere (platform/gte.c) */
int native_field_margin(void);
/* a map tile past the VRAM's 12 (platform/field_tiles.c): its image kept by the port, its sprites drawn by the packet
   {4 words: NATIVE_PRIM_TILE << 24 | rgb, x | y << 16, u | v << 8 | slot << 16, w | h << 16} */
#define NATIVE_PRIM_TILE 0x18
/* the title screen's remastered pictures (platform/title_hd.c): the picture that stands for a sheet's frame, -1
   none; drawn by the packet {3 words: NATIVE_PRIM_TITLE << 24 | id, x | y << 16, w | h << 16} */
/* the save screen's pages (platform/memcard.c): each memory card slot has NATIVE_CARD_PAGES card files of three saves each.
   g_card_step is the side the player left the three slots by (-1, 1) */
#include "native_cardname.h"
extern int g_card_step;
void native_card_open(int port);
void native_card_step(int port, int dir);
int native_card_page(int port);

#define NATIVE_PRIM_TITLE 0x17
#define NATIVE_TITLE_BG_FILE 0x887
int native_title_hd(int file, int frame, int row);
void native_field_tile_load(int slot, const unsigned short *clut, const unsigned char *pix, int w, int h);
void field_tile_draw(unsigned rgb, int slot, float x0, float y0, float x1, float y1, int u, int v, float w, float h, int cx1,
                     int cy1, int cx2, int cy2);
extern int g_ff_speed;
#define NATIVE_NUMBER_TICKS 54  /* a number's life, its age counted in real time: the game's ticks over g_ff_speed */
#define NATIVE_NUMBER_NEXT 8    /* between a technique's hits */
#define NATIVE_NUMBER_HEIGHT 1200 /* over the fighter's feet, in the stage's units */
#define NATIVE_NUMBERS 12         /* alive at once */
/* and they show on the hit (platform/hits.c); a side is 0 the partner's, 1 the enemy's */
typedef struct {
    int used, side, value, colour, place, since; /* place: how many its side had up as it came */
} NativeNumber;
void native_number_add(int side, int value, int colour, int since);
const NativeNumber *native_number_get(int i, int now, int *age); /* NULL: none there now */
void native_hits_expect(int side, int n, const int *amount);     /* what each hit on side will do */
void native_hits_land(int side, int last, int index, int hp, int now);
int native_hits_hp(int side, int index, int hp); /* the HP to show */
int native_hits_told(int side, int now);         /* at the message: 1 if the hits showed it */
extern int g_battle_quick_messages;
extern int g_battle_cursor_memory; /* battle_cursor_memory = 1: the command menu opens on the last turn's command (mods.c; FIGHTSTG player_turn.c patch) */
extern int g_menu_wrap; /* menu_wrap = 1: a menu's cursor goes round at its ends (mods.c; the menus' patches) */
/* A list's cursor that went nowhere at its first or last row (old == now: the game's clamp held it)
   goes to the other end. dir: -1 up, 1 down; last: the last row */
static inline int native_wrap_list(int old, int now, int dir, int last) {
    if (g_menu_wrap && old == now && last > 0) {
        return dir < 0 && now == 0 ? last : dir > 0 && now == last ? 0 : now;
    }
    return now;
}
/* The same for a page of two columns (the item lists): from the top row up to the column's last row,
   from its last row down to the top. Elsewhere the game's own move stands */
static inline int native_wrap_grid(int old, int now, int first, int last, int dir) {
    int col = (old - first) & 1, bottom = ((last - first) & 1) == col ? last : last - 1;

    if (!g_menu_wrap) {
        return now;
    }
    if (bottom < first) {
        bottom = first;
    }
    if (dir < 0 && old - first < 2) {
        return bottom;
    }
    return dir > 0 && old == bottom ? (first + col <= last ? first + col : first) : now;
}
extern int g_ff_menu_speed; /* ff_menu_speed = 1: a held button repeats at its normal pace in fast forward (pad/port.c) */

/* Overlay variables back to their initial values: the mode overlays (sub 0)
   or the stages and WFIGHTMN/TS (sub 1) (platform/memory.c) */
void native_reset_overlays(int sub);

/* After a stage's setup: the field editor's changes to its tables, from
   data/mods/stages/<stage>.json (platform/stagemods.c) */
void native_apply_stage_mod(void);
/* a new field of the field editor's for a mode no stage has: 1 once
   FIELDSTG_state has its template's code (FIELDSTG's pickStage) */
int native_pick_new_field(int mode);
/* the banner's names of a new field's mode, 1 if it is one */
int native_field_names(int mode, int *area, int *place);
/* --event ID: the event FIELDSTG starts once the field runs, then 0 */
extern int g_field_event;
/* a character of the field editor's, past the game's table (CHARACTERS):
   1 with its animation file entry and width (data/mods/characters.json) */
int native_character(int id, int *file, int *width);
int native_sprite_skin_changed(int key);
void native_sprite_skin(int key, unsigned int frame, int ix, int iy, int cx, int cy); /* sprite_skins.c */

/* The port's own options (native.ini, the options menu), mods of the game
   that were byte patches for the PSX:
   fast text: the text boxes take X held as well as pressed, outside battles
   (FIGHTSTG, 6) and card games (CARDGAME, 7), where X confirms commands;
   held a third of a second first, so a tap shows the page whole as the
   game's own press does, and the next goes on (mods.c).
   Based on Dmw2003FastText by markisha64 (MIT) */
extern int g_fast_text;
int native_long_held(int held);
#define NATIVE_TEXT_BUTTONS()                                                                  \
    (PAD.getPressed(0) |                                                                       \
     (g_fast_text && OVERLAY_LOADER.mode != 6 && OVERLAY_LOADER.mode != 7 ? native_long_held(PAD.getHeld(0)) : 0))
#define NATIVE_TEXT_PRESSED(button) ((NATIVE_TEXT_BUTTONS() >> PAD.getButtonBit(0, button)) & 1)

/* Extra starter packs (platform/packs.c): DRAGON, TACTICAL and MYSTIC, 3-5
   after the game's three. The choice offers them while g_extra_packs is on;
   a game started with one plays as the pack it takes after in the lobby
   (NATIVE_PACK_SCENE: 1, Powerful), with its own partners there */
extern int g_extra_packs;
extern const int NATIVE_EXTRA_PACKS[3][3]; /* their partners */
/* their texts, a text file as the game's in its language (LANGUAGE): 1-3 the
   names, 4-6 the labels D-F, 7-9 the packs' texts, 10 Veemon's, 11 its
   greeting, 12-13 the word of the intro and the one replacing it; and the
   port's other texts: 14 fast travel's question */
const void *native_packs_text(int language);
const void *native_cnty_bank(const void *bank); /* CNTY_SEL's sprites with Japanese and RETRAD rows (platform/language.c) */
void native_cnty_upload(void); /* RETRAD's flag and the list's arrows into VRAM, after the screen's images (platform/language.c) */
void native_cnty_select(int selection); /* CNTY_SEL's list scrolls to the highlighted option (platform/language.c) */
void native_set_retrad(int on); /* RETRAD chosen: Spanish text files from data/retrad/<fid>.bin first (platform/files.c) */
int native_retrad(void); /* 1 with RETRAD chosen (text_window.c condenses a line too wide for the screen) */
/* RETRAD's menu layout (data/retrad/layout.txt, platform/layout.c): the id's x and y replace *x and *y (1 if it has them);
   the width of a panel's background in percent, or pct when the file gives none */
int native_lay(const char *id, int *x, int *y);
int native_lay_w(const char *id, int pct);
int native_lay_n(const char *id, int n, int *x, int *y); /* the same for an id with a number (a list's row; -1 for none) */
int native_lay_size(const char *id); /* a text's size in percent, 0 when the file gives none */
int native_lay_size_n(const char *id, int n);
void native_text_size(void *window, int pct); /* text_window.c: scales a text window by it */
int native_text_width(void *window); /* text_window.c: how wide its text is drawn, in pixels */
#ifdef MENU_EDITOR
int native_file_of(const void *p, long *size); /* files.c: the file a buffer was read from, -1 if unknown */
int native_text_hook(void *window, char **text, int *id); /* textedit.c: called by setString; 1 when the editor's text replaces it */
void native_text_set(void *window, char *raw); /* text_window.c: shows a raw string in the window */
int native_text_measure(void *window, char *raw, int len); /* text_window.c: the width of the first len bytes in its font */
#endif
#ifdef MENU_EDITOR
void native_lay_bind_n(const char *id, int n, void *window);
/* The menu editor (platform/menuedit.c): the box each element is drawn in. A sprite's: its id around the draws,
   spriteDrawerDraw gives the boxes. A text window's: bound to its id, textWindowDraw gives the box */
void native_lay_begin(const char *id);
void native_lay_begin_n(const char *id, int n); /* the same for an id with a number */
void native_lay_box(int x0, int y0, int x1, int y1);
void native_lay_end(void);
void native_lay_bind(const char *id, void *window);
void native_lay_text(void *window, int x, int y, int w, int h);
#else
#define native_lay_begin(id) ((void)0)
#define native_lay_begin_n(id, n) ((void)0)
#define native_lay_box(x0, y0, x1, y1) ((void)0)
#define native_lay_end() ((void)0)
#define native_lay_bind(id, window) ((void)0)
#define native_lay_bind_n(id, n, window) ((void)0)
#define native_lay_text(window, x, y, w, h) ((void)0)
#endif
int native_game_language(void); /* -1 = unset (show selector), or LANGUAGE (0 for Japanese, 2..6; RETRAD is Spanish with its files turned on) when game_language is set */
/* The journal's picture of a field (data/postcards, tools/postcards.py): whether there is one. It is drawn by a
   primitive of its own, three words: 0x1B000000 | mode, the place (y << 16 | x) and the size (h << 16 | w) */
int native_postcard(int mode);
void native_quit(void); /* the field menu's Quit: saves the options menu's changes, then exits as closing the window does */
#define NATIVE_PACK_SCENE(pack) ((pack) >= 3 ? 1 : (pack))

/* BladeGarurumon as a partner's Digimon: model 471 and the texts of its
   signature (made by platform/bladegaru.c), DIGIMON_DATA[53] made its own
   and its signature Solar Laser a technique of its own, 444
   (native_bladegarurumon_setup, main/game/digimon.c), a 45th entry past
   each partner's 44 (main/game/partner.c) that partners learn while
   g_bladegarurumon is on (stfgtrep/growth.c) */
#define NATIVE_BLADEGARURUMON 471
#define NATIVE_BLADEGARURUMON_DATA 53
#define NATIVE_BLADEGARURUMON_NODES 35 /* model 471's bones past the control block */
#define NATIVE_BLADEGARURUMON_FILE 1
/* Agunimon and AncientGreymon (platform/dnaforms.c): the files made for their models, ids the game doesn't use */
#define NATIVE_AGUNIMON_FILE 8310
#define NATIVE_ANCIENTGREYMON_FILE 8311   /* the file model 471 is (bladegaru.c) */
/* how far BladeGarurumon's legs are under the floor in a pose the engine blended (model_mesh.c lifts the body that much):
   each bone's position, rotation and scale */
int native_bladegarurumon_depth(const int (*pose)[3][3], int count);
#define NATIVE_SOLAR_LASER 444 /* its signature: a technique past the game's 443 */
extern int g_bladegarurumon;
void native_bladegarurumon_setup(void);
void native_bladegarurumon_prepare(void); /* its files, made at start (bladegaru.c) */
/* Full EXP Share: battle-end eligibility and the option frozen for this report
   (platform/mods.c; WFIGHTMN and STFGTREP patches). */
extern int g_full_exp_share;
extern int g_scan_enemy; /* scan_enemy = 1: a Scan row in the battle command menu, when the theme draws battle_scan (mods.c) */
extern int g_f3d_tag, g_f3d_capture; /* field_model3d: its texture is the port's own (f3d.c) */
extern int g_field_model3d, g_f3d_scale, g_f3d_pitch, g_f3d_yaw, g_f3d_ground; /* field_model3d and its view (mods.c) */
#define NATIVE_F3D_BATTLE_FID 499 /* the Agumon fighter file */
#define NATIVE_F3D_FID 8300       /* the field model's own file: data/custom/0499-field.bin (custom_models.c) */
extern int g_field_npc3d;         /* npc3d: NPCs drawn as the player's own 3D models (data/custom/8180.bin on, tools/dw2_npc.py) */
int native_npc3d_fid(int key1);   /* the file of the model of a field character, or 0: none, or the option is off */
int native_f3d_fid(void);         /* the file the field's 3D Agumon is made from, or 0: the player has none */
extern int g_skip_press_start; /* skip_press_start = 1: the title has no PRESS START (STDWTITL menu.c) */
/* skip_scenes = 1: square held about two thirds of a second skips an event's script to its end
   (FIELDSTG event.c) and the welcome before the name (STPLNMET welcome.c) */
extern int g_skip_scenes;
int native_skip_held(int held); /* 1 while a skip is under way, which a hold starts */
void native_skip_stop(void);    /* the name screen, a battle */
int native_skip_running(void);  /* a skip under way, which keeps it going (the movies: STDWTITL movie.c) */
void native_skip_free(void);    /* the player's control (FIELDSTG actor_control.c) */
int native_skip_banner(void);   /* 1: a skip under way skips the area banner (FIELDSTG banner.c) */
int native_skip_waiting(int idle); /* 1 while the skipped banner waits for the skip to end (FIELDSTG banner.c) */
#define NATIVE_SKIP_HELD() native_skip_held(PAD_HELD(PAD_SQUARE))
extern void *g_wide_sheet;     /* the name entry's arrow keys a pixel wider (engine/gfx sprite_drawer.c) */
extern int g_wide_frames[2], g_wide_moved, g_wide_shift;
extern int g_heal_on_levelup; /* heal_on_levelup = 1: a partner that levels up is healed (STFGTREP growth.c) */
extern int g_save_anywhere;
extern int g_save_from_menu;
extern int g_full_exp_eligible[3];
extern int g_blast_per_turn;
extern int g_blast_manual;
extern int g_dv_exp_share;
extern int g_dv_share[3];
extern int g_full_exp_report;
/* Digimon mods (platform/digimon_mods.c): a folder data/mods/digimon/<name>/digimon.json makes one more Digimon a partner can digivolve into
   (Flamedramon is the first). Its model is the file FID of data/mods; the mod is on only while that file is there and "enabled" isn't 0.
   A mod's identity is what the saves keep of it: the id of the first mods (472 to 475, from before uid), else 0x80000000 | FNV-1a 32 of its
   uid. Its places are given as the mods load, mod k in the order of their folders: its DIGIMON_DATA entry (55 + k), its name's string
   (251 + k), its seven techniques (445 + 7k: six of its own, the pair's fusion last) and its game id (the kept id, else 476 on, in the same
   order), the Digimon's id the game's bytes hold. Up to NATIVE_MODS_MAX at once; the fields are in the README's Digimon mods */
#define NATIVE_MODS_MAX 1000 /* a sane bound: techniques are 13 bits in a partner's entry (445 + 7k < 8192) */
#define NATIVE_MOD_FIRST_ID 472
#define NATIVE_MOD_LEGACY_LAST 475
#define NATIVE_ID_DYN_FIRST 476
#define NATIVE_MOD_DATA 55
#define NATIVE_MOD_NAME 251
#define NATIVE_MOD_TECH 445
/* DIGIMON_DATA (the game's 55, then the mods') and TECHS (the game's 443, Solar Laser, then the mods') made big enough for MODS
   (main/game/digimon.c, patched), from platform/main.c once the mods are read */
void native_tables_alloc(int mods);
void *native_zalloc(int count, int size); /* zeroed memory the game can't go without (a failure ends it) */
typedef struct NativeModTech {
    int from, mp, power, element_power, element, script; /* the technique it is made from (sprites, sounds), its own cost, power, element, script (0: the model's) */
    char name[24];
    char help[5][100]; /* English, French, Italian, German, Spanish: no accents, the glyphs of those are the game's to find */
} NativeModTech;
typedef struct NativeMod {
    int id, slot, name_id, tech, fid;
    int like;        /* a model whose partner record gives the cameras and face (ExVeemon's, 259) */
    int template;    /* the DIGIMON_DATA entry it starts from: the growth tables of that Digimon */
    int fight;       /* its plain attack, a technique of the game (0: the common one, 13) */
    int hp_permille, mp_permille;
    int signatures;  /* how many of its last skills are signatures */
    int tired;       /* its eyes stay shut in the weak idle */
    int portrait_dz; /* the portrait cameras move this far along the facing (the model's head is level where the record's leans back) */
    int subs[3];     /* its skeleton, motions and effects in its file */
    int stats[5], resists[7], status[5], learn[6], known[5];
    int needs[4];    /* learnt with DIGIMON_DATA entries needs[0] and needs[2] (1-based) at levels needs[1] and needs[3] */
    int needs2[4];   /* or with these (a built-in's second pair) */
    int builtin;     /* 0: a folder's; 1, 2: Agunimon, AncientGreymon (platform/dnaforms.c) */
    NativeModTech techs[6];
    int pair[2], pair_element, pair_element_power, pair_shift; /* a pair that fuses into it (none while 0): both ids, the fusion's element, how much farther the second flies */
    int dna_scripts[3], dna_motions[3]; /* the fusion's finale: a script of its file and its motion, one of three at random */
    int face_n;
    unsigned char face[20]; /* its eyes (the record's face table: part, frames) when the record's own would paint over it */
    int fx[16][2], fx_n; /* effect id -> a file of data/mods, for its techniques' own models */
    char name[24], folder[40];
    unsigned identity; /* NATIVE_MOD_FIRST_ID.. for a kept id, else 0x80000000 | FNV-1a 32 of uid */
    char uid[64];      /* lower case; empty for a kept id given without one */
    unsigned char *fin; /* its file, read for the fusion's finale (digimon_mods.c) */
    long fin_size;
} NativeMod;
/* platform/dnaforms.c: how far a posed Agunimon or AncientGreymon (its model's file FID) is under the floor */
int native_dnaforms_depth(int fid, const int (*pose)[3][3], int count);
int native_dnaforms_on(int builtin); /* its option on and its model made */
void native_dnaforms_register(void);
int native_mods_append(const NativeMod *m); /* a built-in mod after the folders' (digimon_mods.c): its DIGIMON_DATA entry */
unsigned native_uid_identity(const char *uid);
/* What the loader made of each folder of data/mods/digimon, in the order of their names (native_mods_report) */
enum { NATIVE_MOD_LOADED, NATIVE_MOD_DISABLED, NATIVE_MOD_REJECTED, NATIVE_MOD_SKIPPED /* no digimon.json in it */ };
#define NATIVE_MOD_REPORTS 256 /* the report's room: the folders past it are read all the same, only left out of it (dropped) */
typedef struct NativeModReport {
    char folder[64], name[24];
    int id, fid, status; /* id: its game id once loaded (the kept id before) */
    unsigned identity;
    char uid[64];
    char reason[192];   /* why it is not loaded: the first thing wrong with it, or what it clashes with */
    char warnings[192]; /* what is unusual in it, separated by "; " */
} NativeModReport;
#define NATIVE_MOD_SCHEMA 1 /* the manifest's "schema_version" this port reads; a manifest without one is 1 */
void native_mods_load(void);
const NativeModReport *native_mods_report(int *count, int *dropped);
const NativeMod *native_mod_at(int k);       /* mod k (0 to native_mods_count() - 1) or NULL */
int native_tech_base(int id);                /* the game's technique a mod's technique ID was copied from, else ID */
const NativeMod *native_mod_by_id(int id);   /* by game id, or NULL */
unsigned native_uid_identity(const char *uid); /* 0x80000000 | FNV-1a 32 of the (lower case) uid */
const NativeMod *native_mod_for_effect(int id, int *fid); /* the mod with an effect model of its own */
void native_mods_setup(void);                /* the game's main/game/digimon.c (patched): DIGIMON_DATA and TECHS */
int native_mods_count(void);
int native_extra_forms(void); /* BladeGarurumon and the mods: 1 + native_mods_count() */
int native_form_id(int i);    /* an extra form's game id by position (0 is BladeGarurumon, then the mods'), 0 where there is none */
int native_form_index(int id); /* the position of an extra form's game id, or -1 */
int native_form_slot(int id); /* the DIGIMON_DATA entry of an extra form's game id, or -1 */
unsigned native_form_identity(int id); /* the identity of an extra form's game id (471 BladeGarurumon's), 0 for any other Digimon */
int native_form_game_id(unsigned identity); /* the game id of an identity now, 0 when its mod isn't loaded */
const char *native_form_name(unsigned identity); /* its name, NULL when its mod isn't loaded */
/* room the game's code keeps past an overlay's load, zeroed: the digimon lab's lists (NATIVE_ROOM_SLOTS, NATIVE_ROOM_ENTRIES: the
   ids, then a page of zeros the lists read past them) and the battle report's forms (NATIVE_ROOM_GROWTH) */
enum { NATIVE_ROOM_SLOTS, NATIVE_ROOM_ENTRIES, NATIVE_ROOM_GROWTH, NATIVE_ROOMS };
void *native_room(int which, int bytes);
/* how many of a form's last skills are signatures (SKILL_LAST) */
static int __attribute__((unused)) native_form_signatures(int id) {
    const NativeMod *m = native_mod_by_id(id);
    return m != 0 ? m->signatures : 1;
}
/* Pair techniques (the Tag menu) past the game's one pairPartner/pairTech a form has. A pair that a mod fuses into (its "pair") gets
   the mod's fusion technique, tech + 6, in the menu (both pay it) */
extern int g_dna_other;
int native_dna_begin(int pair_tech, int active); /* the other partner's id when PAIR_TECH is a fusion (g_dna_other's), else 0 */
short *native_dna_script(const short *pc, int other, unsigned rnd);
int native_pair_tech(int active, int partner);
/* an effect model of the port's (Flaming Rocket's rocket, 450, and the dome of flames, 451: data/mods/7101.bin, 7102.bin, made by
   dw2-extractor) as FIGHTSTG_effectModels' entry: 1 with its model's file and index and its motions' (fightstg/effect_model.c) */
int native_effect_model(int id, int *file, int *motionFile);
/* ... and what Digital Card Battle's fire needs besides (452-458): the VRAM page its image goes to, and its texture scrolling (SUG_scrollTexture), begun
   when the model is made and ticked while it runs; every other effect model is left as it is */
int native_effect_texture_x(int id);
void native_effect_scroll_begin(int id);
void native_effect_scroll(int id, int x, int y);
void native_vram_roll(int x, int y, int w, int h, int dx, int dy);
/* Digital Card Battle attacks on the game's own Digimon (platform/dcb_attacks.c), a row of native_dcb.h's table each (K: 0 WarGreymon,
   1 Phoenixmon, then the other seven): its files are there, and on (wargreymon_attacks, phoenixmon_attacks...); its effect models
   (460-462, 463-468, then six a row up to 510) and their scrolling textures. The new techniques are past the mods', a row's after the
   row before it */
extern int g_wargreymon_attacks, g_phoenixmon_attacks;
extern int g_imperialdramon_attacks, g_omnimon_attacks, g_metalgarurumon_attacks, g_seraphimon_attacks, g_rosemon_attacks, g_grankuwagamon_attacks, g_diaboromon_attacks;
int native_dcb_ready(int k);
int native_dcb_on(int k);
void native_dcb_refresh(void); /* once a frame: what a fight will keep */
int native_dcb_form(int id);   /* the row of Digimon ID while it is on, else -1 */
int native_dcb_model(int fid); /* FID is the battle model of a row that is on */
int native_dcb_effect(int id, int *fid);
int native_dcb_struck(int id); /* effect ID plays over what is hit, fitted to it: the target's height it is made for, else 0 */
int native_dcb_scroll_begin(int id);
int native_dcb_scroll(int id, int x, int y);
int native_dcb_tech(int k); /* row K's first technique, the others the next ones (digimon_mods_lookup.c) */
void native_dcb_setup(void); /* their TECHS entries (engine/game/digimon.c, patched) */
long native_dcb_read_disc(int fid, unsigned char **out); /* native_read_raw, never a row's model in the disc's place (dcb_attacks.c) */
int native_wargreymon_tech(void); /* native_dcb_tech(0): Dramon Cutter's id */
int native_wargreymon_dramon(int name_id); /* a -dramon the game gives another family than the dragons' (platform/wargreymon.c) */
extern const char *g_give_tamer; /* --tamer SKILL=RANK,... (native_tamer_given) */
extern int g_give_form; /* --give ID: the form is given to every partner on a load (a development aid) */
/* listPartnerEntries into room for max ids, BladeGarurumon included when there is */
void controls_shoulder_text(int bit, char *out, int size); /* the label of L1 (10) / R1 (11) for the keys or pad in use, as the game's text */
int native_list_partner_entries(int partner, unsigned short *out, int max);

/* Fast travel (fast_travel, the options menu): X on a visited area of the
   map screen (ststatus/map_screen.c) asks, and yes fades to its field,
   through one of the game's doors into it, and only from where the player
   could walk out to another area now. The ways out: every exit, warp and
   launch out of the European stages, with the mode it is in, read before
   the game runs (platform/mods.c) */
typedef struct NativeExit {
    short from, to, x, y, dir; /* to: the mode it leaves for; x, y in pixels there */
    unsigned short place, placeArg, conditions[2][2];
    short door; /* an exit (SLOT_EXIT), what fast travel arrives through */
    short extra; /* of the extra chapter's stage of its mode (FIELDSTG_extraStages) */
} NativeExit;
extern int g_fast_travel;
/* Objective on map (map_objective, the options menu): the map screen blinks
   the area where the story's next step happens */
extern int g_map_objective;
/* Journal (journal, the options menu): a last row of the field menu, a list
   of the story's entries in the item list's panels (ststatus/item_list.c) */
extern int native_field_rows; /* the port's rows the open field menu has: its options may be switched while it is up */
#define NATIVE_ROW_JOURNAL 1
#define NATIVE_ROW_TAMER 2
#define NATIVE_ROW_SAVE 4
extern int g_journal;
extern int g_auction_alert;           /* auction_alert = 1 (mods.c) */
void *native_auction_alert(int n);    /* auction N's message, its line 0 (rando_chests.c) */
int native_auction_item(int item);    /* what is auctioned in the game's ITEM's place: it, or the randomizer's */
void native_fast_travel_setup(void);
const NativeExit *native_exits(int *count);
/* where MODE's stage starts the player (x, y in 256ths of a pixel), 0 without one */
int native_stage_start(int mode, int *x, int *y, int *dir);
int native_exit_live(const NativeExit *e); /* of the stage its mode runs now */

/* The post-game (GAME.progress STORY_EXTRA, the European extra chapter): the
   stages it has no stage of its own for are at their last story state to the
   story's conditions (engine/game/events.c); the card keeps STORY_EXTRA */
int native_pick_extra(int mode); /* FIELDSTG_pickStage: MODE runs its extra stage (the underground's remembered) */
int native_extra_now(int mode); /* MODE runs its extra stage now */
int native_pick_kept(void); /* which copy of the underground, for the side file: 0 not known, 1 normal, 2 extra */
void native_pick_restore(int kept); /* a save has loaded with that */
int native_story_progress(void); /* GAME.progress as the field's conditions see it */
extern int native_story_at; /* not 0: the conditions are asked at this state of the story (a talk's older lines, field_mode/actor_control.c) */
int native_story_world(void); /* the same for the world out of a field (the journal) */
int native_battles_count(const void *list); /* a stage's FieldBattles list's length, 30 for another list (stagemods.c) */
/* The servers are switched at their Login Rooms (WSTAG225 and WSTAG226, in the
   extra chapter WSTAG925): with fast travel on, once the player has been to the
   other one, the four pads show the triggers' balloon, cross asks
   (FIELDSTG_runChoice) and the first login's beam takes the player there
   (field_mode/choice.c) */
#define NATIVE_LOGIN_ASUKA 519
#define NATIVE_LOGIN_AMATERASU 630
#define NATIVE_SERVER_EVENT 7999 /* no stage's: FIELDSTG_startEvent's own (field_mode/event.c): the question, */
#define NATIVE_SERVER_LEAVE 7998 /* leaving */
#define NATIVE_SERVER_ARRIVE 7997 /* and arriving */
#define NATIVE_CHOICE_SERVER 16 /* past FIELDSTG_choices */
#define NATIVE_CARD_DRAW_TEXT 562 /* in native_packs_text: card_fair_draw's drawn round */
#define NATIVE_AUCTION_TEXT 554 /* in native_packs_text: auction_alert's message */
#define NATIVE_SERVER_TEXTS 276 /* in native_packs_text: the questions (to Amaterasu, to Asuka), then yes and no */
void *FIELDSTG_askServer(void);
void *FIELDSTG_leaveServer(void);
void *FIELDSTG_enterServer(void);
struct Actor;
int native_server_pad(struct Actor *player); /* the player's control: 1 when a pad asks */

/* Soft shadows (soft_shadows, the options menu): the field's actors' shadow
   subtracted from the ground rather than a grey disc over it, and on the
   card (gl.c) a smooth ellipse rather than the 32x16 sprite's pixels. The
   flag rides in the sprite's height, a bit the PSX GPU never reads */
extern int g_soft_shadows;
#define NATIVE_SOFT_SHADOW 0x8000

/* Battle shadows (battle_shadows, the options menu): each fighter's model
   cast on the ground (fightstg/fightstg.c), drawn by the graphics card alone
   as GP0 1C triangles (flat, 4 words: the code, three points), which the PSX
   GPU doesn't have. They need Sub-pixel 3D and the Depth buffer */
extern int g_battle_shadows;

/* Effects' own images (platform/effects.c): PNGs in data/mods/effects/<id>/
   (a critical hit's in critical/ there; a stage's in rookie/, champion/,
   ultimate/ or mega/, with a critical/ of its own) drawn in a battle's 2D
   effect's place, as their effect.json times them, by the graphics card alone
   as GP0 1D packets (2 words: the code with the images << 12 | the tick, the
   effect's point). Returns its images, -1 without, and their ticks. STAGE is
   native_fighter_stage's: without images, the nearest lower stage's play */
int native_effect_images(int effect, int critical, int stage, int *ticks);
/* An impact made by recipe (platform/fxrecipe.c, effect_recipes), over the effect's own images: the same number to draw it by, or -1
   without one. WITH is the technique's effect that plays beside it (the hit, 2, takes its colours), 0 none; ELEMENT the technique's
   (TechData.element), or its user's for what is only coloured by it, 0 none; FIGHTER the attacker's, EDGE 1 with the advantage over its
   target, -1 against it, 0 even */
int native_effect_recipe(int effect, int with, int element, int fighter, int critical, int edge, int *ticks);
/* The effect models that every element shares (the wave of an attack from afar, the magic's ball), with effect_recipes: the tint MODEL takes,
   0 none, and its size in *SCALE (0x1000 its file's), left alone for any other; then its texture's colours, N of them as VRAM has them */
int native_effect_tint(int model, int element, int fighter, int edge, int *scale);
void native_vram_tint(int tint, int x, int y, int n);
int native_species(int name_id, int *attribute, int *element, int *weak); /* the species mod's tags of a nameId (ELEMENT 0 none, 1 fire and on: TechData.element less one), 1 when it has any (ui_digimon.c) */
/* How far BELOW its middle, in screen pixels, the ground under its target is, as the camera has it now: its fire stands there; ABOVE: how
   far over the middle a target that flies is, 0 one that stands */
void native_effect_ground(int set, int below, int above);
/* attack_lights: a 2D effect of a fight, EFFECT, whose task is ID, is shown at (SX, SY) of the layer's screen, as deep as AT in the world; SET and TICK
   what it is drawn from, or -1, the game's own sprites (platform/scene_lamp.c) */
void native_effect_light(const void *id, int effect, int set, int tick, int element, int sx, int sy, const int at[3]);
/* --render-sounds (platform/soundrender.c), run by main.c's boot after it starts the sound: the battle sound index I of
   the list or -1, a sound's capture (begin, a frame of the SPU's mix at a time while 1, end writes its WAV) and done exits */
extern int g_render_sounds;
int native_render_next(int i);
void native_render_begin(int index);
int native_render_frame(void);
void native_render_end(int index);
void native_render_done(void);
/* 1 when the effect (for that critical hit and stage) has a sound of its own that plays (g_custom_sounds on): the attack script
   leaves the game's hit sound out then */
int native_effect_has_sound(int effect, int critical, int stage);
/* the sound library's WAV plays in place of the game's battle sound INDEX (data/mods/sounds): 1 if so, and the game's is left out */
int native_sound_replace(int index);
/* the words of fighter FIGHTER's battle script INDEX from data/mods/scripts when a mod has a valid one and Custom scripts is on, else NULL */
const short *native_script_mod(int fighter, int index);
/* FIGHTER's stage in data/mods/effects/stages.json: 1 rookie, 2 champion,
   3 ultimate, 4 mega, 0 for one it doesn't list */
int native_fighter_stage(int fighter);
/* the layer whose ordering table is drawn (main/gfx/display.c's drawFrame),
   for widescreen battles' menus (platform/gpu_draw.c) */
extern int g_draw_layer;
/* display_fps (platform/tween.c), from drawFrame: the layers about to be drawn into the buffer BACK (a DISPENV) shows, with FRONT
   on the screen; each one's id and scroll (8.8); all sent. And an actor's packets, FROM up to TO, drawn at (x, y): what they
   move between two ticks is the actor's step */
void native_tween_begin(const void *front, const void *back);
void native_tween_layer(int id, int x, int y);
void native_tween_end(void);
void native_tween_object(const void *id, const void *from, const void *to, int x, int y);
/* the next ordering table drawn belongs to a menu against the left (0) or
   right (320) edge, in a widescreen battle (the cursor's bar, fightstg/cursor.c) */
void native_wide_side(int edge);
/* the vsyncs so far, a new value for each frame (platform/etc.c) */
unsigned native_frame(void);

/* printf to stderr, for probes (platform/main.c) */
void native_log(const char *fmt, ...);
/* the game's memory is full (engine/system/heap.c): SIZE bytes of TAG don't fit, USED is each tag's bytes (MEM_*, the free ones first)
   and BIGGEST the biggest free piece. Says so and ends (platform/memory.c) */
void native_heap_full(int size, int tag, const int *used, int biggest);
/* The PSX's fixed limits, raised. Going past one is said in the log, once each (platform/memory.c), and what doesn't fit is left out */
void native_limit(const char *what, int limit);
#define NATIVE_FIELD_NPCS 64 /* characters of a map (FieldChildren.npcs): the PSX's 15 */
#define NATIVE_SOUND_HEAD (256 * 1024) /* a sound bank's header, each of the three (56, 40 and 40 KB, which the disc fills) */
extern int native_sound_heads[3][NATIVE_SOUND_HEAD / 4]; /* platform/memory.c */
int native_rlen_size(const void *packed); /* the bytes a packed file (RLEN) really unpacks to, or its header's if they are more */

/* Equipment's effects, in the items' records (engine/game/items.c), where the original's code asked for the items by number. What
   data/mods/equipment changes of them: platform/equipment.c */
#define NATIVE_ITEMS 402
enum { NWE_NONE = 1, NWE_POISON, NWE_PARALYSIS, NWE_CONFUSION, NWE_KNOCK_OUT = 6, NWE_DRAIN = 8, NWE_CRITICAL = 11 }; /* WeaponData.hitEffect */
enum { /* AccessoryData.group */
    NAE_NONE, NAE_TRIPLE_HIT, NAE_CRITICAL, NAE_COUNTER, NAE_RUN_GUARD, NAE_RECOVERY, NAE_EXP, NAE_BITS, NAE_MP, NAE_DAMAGE_CUT, NAE_STEAL,
    NAE_GAUGE, NAE_ACCURACY, NAE_EVASION, NAE_RUN, NAE_TRAINING, NAE_ELEMENT, NAE_COUNT
};
int native_accessory_effect(int id); /* NAE_*, NAE_NONE for what isn't an accessory */
int native_accessory_power(int id);
int native_accessory_element(int id); /* NAE_ELEMENT's, from 2 */
int native_worn(const short *equip, int effect); /* the power of the accessory with EFFECT among PartnerStats.equip, 0 without one */
enum { NEQ_WEAPON, NEQ_ARMOR, NEQ_ACCESSORY };
enum {
    NEQ_PRICE, NEQ_SELL, NEQ_CHARISMA, NEQ_PARTNERS, NEQ_ATTACK, NEQ_DEFENSE, NEQ_ACCURACY, NEQ_EVASION, NEQ_EFFECT, NEQ_CHANCE,
    NEQ_POWER, NEQ_ELEMENT, NEQ_STAT1, NEQ_AMOUNT1, NEQ_STAT2, NEQ_AMOUNT2, NEQ_FIELDS
};
typedef struct {
    int kind; /* NEQ_WEAPON, ... */
    int v[NEQ_FIELDS];
} NativeEquip;
void native_equipment_start(void); /* what the original had only in its code, into the records; once, before anything reads them */
int native_equip_get(int id, NativeEquip *e); /* 0 when ID isn't equipment */
void native_equip_set(int id, const NativeEquip *e);
/* visual_random = 1: what is only seen (blinks, the battle's camera shots, the title) takes its random numbers from here and not from
   RANDOM, so a change to it leaves the fights' rolls as they were (platform/trace.c) */
extern int g_visual_random;
int native_visual_random(void); /* 0 to RANDOM_COUNT - 1 */
#define VISUAL_RANDOM() (g_visual_random ? native_visual_random() : RANDOM.next())

/* Player technique visuals. Omitted values retain the original script value. */
enum {
    NATIVE_VIS_PROJECTILE,
    NATIVE_VIS_LAUNCH_SPRITE,
    NATIVE_VIS_LAUNCH_SOUND,
    NATIVE_VIS_IMPACT_SPRITE,
    NATIVE_VIS_IMPACT_SOUND,
    NATIVE_VIS_STAGE,
    NATIVE_VIS_LAUNCH_SOUND_DURATION,
    NATIVE_VIS_LAUNCH_TIMING,
};
#define NATIVE_LAUNCH_ORIGINAL 0
#define NATIVE_LAUNCH_ALIGNED 1
int native_visual_load(void);
int native_visual_get(int technique, int field, int original);
int native_visual_archive_enabled(int archive); /* selected archive contains prepared launch slots */

/* The randomizer (platform/rando.c and the rando_*.c), for the patches */
#include "native_rando.h"
int native_rando_on(int cat); /* the run draws category CAT (RC_*); -1: there is a run */
/* rando: battle */
extern int g_rando_exp, g_rando_dv_exp, g_rando_bits; /* % of a battle's EXP, digivolution EXP and bits in a run */
/* VALUE, a battle's EXP or bits as its table has it, at PERCENT while a run is on: before it is shared out and the accessories add to it */
static __inline__ int native_rando_rate(int value, int percent) {
    long long v = value;

    if (value <= 0 || percent == 100 || !native_rando_on(-1)) {
        return value;
    }
    v = v * percent / 100;
    return v < 1 ? 1 : v > 9999999 ? 9999999 : (int)v;
}
/* rando: party */
int native_extra_packs(void); /* the choice offers the extra starter packs: extra_packs, and no run */
int native_lobby_look(int set, int character); /* in a run's lobby scene of pack SET, the character that partner's plays as; else the same */
const unsigned char *rando_party_file(int fid, long *size); /* packs_file's: the scenes' texts with the drawn partners' greetings, or NULL */
/* rando: chests */
#define NATIVE_NO_BOOSTER 506 /* in native_packs_text: the album, a card no booster has */
#define NATIVE_FUSE_TEXTS 507 /* in native_packs_text: the album's fusion (NFT_*). {1} the rank, {2} the copies had, {3} the ones it takes; or as said */
#define NATIVE_TRADE_TEXTS 512 /* in native_packs_text: sell_cards and boosters_anywhere (NTC_*) */
enum { NTC_SELL /* the shop's option */, NTC_NONE /* no card to sell */, NTC_ANSWER /* sell {1} */, NTC_OPEN /* the CARDS menu's option */ };
/* boosters_anywhere = 1: the CARDS menu opens the bag's boosters; sell_cards = 1: the card shops buy the spare ones (mods.c) */
extern int g_boosters_anywhere, g_sell_cards;
extern int g_tech_power; /* tech_power = 1: an attack's description says its power (mods.c; engine/game/stats.c's native_tech_help) */
extern int g_turn_order; /* turn_order = 1: the battle shows who acts next (mods.c; battle/battle_mode/player_turn.c) */
#define NATIVE_POWER_TEXT 524 /* in native_packs_text: its word */
/* engine/menu/field_menu.c: SHEET's FRAME as a sheet of its own, ADD px taller: its rows from CUT to CUT + ADD, twice. Good until the next call */
void *native_tall_panel(void *sheet, int frame, int cut, int add);
enum { NFT_HINT, NFT_BUTTON /* with X's picture */, NFT_ASK /* {1} copies into {2} */, NFT_FEW /* it takes {1} */, NFT_DONE /* now it is {1} */,
       NFT_TITLE = 9 /* 516 on, past sell_cards' */, NFT_GO, NFT_MISSING /* {1} more copies */, NFT_USE /* use {1} copies? */, NFT_KEEP, NFT_YES, NFT_NO,
       NFT_TOP,
       NFT_ALL = 49 /* 556 on: fuse all */, NFT_ALL_BUTTON /* with square's picture */, NFT_ALL_CARDS /* {1} of them */, NFT_ALL_ASK /* {1} cards, {2} copies */,
       NFT_ALL_WAS /* it was {1}, now {2} */, NFT_ALL_DONE /* {1} went up */, NFT_ALL_USE /* NFT_USE's text with all their copies */ };
#define NATIVE_RANDO_TEXTS 296 /* in native_packs_text: a chest's item, its bits, an auction's opening and sale, the last auction's */
void *native_rando_talk(int entry); /* a changed chest's text, its line 0; NULL: ENTRY is the game's (rando_chests.c) */
void *native_gain_line(const void *text, int entry, int now); /* line ENTRY of TEXT with its amount of BIT changed to NOW (rando_chests.c) */
void *native_rando_event(int key, void *text); /* TEXT, the events' text KEY (its file << 16, its place), or an auction's with what it sells now */
int native_rando_auction(int n, int item); /* the action that gives auction N's item: ITEM, the game's, when it wasn't drawn */
/* rando: economy */

#ifdef DW3_TESTFIGHT /* build.py --testfight: the test battle's measurements (platform/testmeasure.c) */
int native_measure(void);                                         /* whether DW3_MEASURE's log is open */
int native_measure_get(const char *key, int def);                 /* DW3_M_<KEY>, or DEF */
void native_measure_ev(const char *kind, const char *names, ...); /* a line of the log: NAMES' numbers */
int native_measure_force(int side, int field, int value);         /* a battle stat, forced or as it is */
int native_measure_pop(int type, int time);                       /* an event taken: 1 heal the fighters, 2 the run is over */
int native_measure_seed(void);                                    /* where the random numbers go, or -1 */
void native_measure_end(void);
#endif

#include "native_ui.h"
#include "native_ui_map.h"
#include "native_ui_field.h"
#include "native_ui_minimap.h"
#include "native_ui_cards_deck.h"
/* gpu_models: the 3D models drawn by the graphics card from tables (platform/scene.c). The meshes are handed to it as the layers'
   callbacks run; what it takes isn't projected, lit or made into packets here. Each of its draws is a packet in the layer's table, {2 words:
   NATIVE_PRIM_SCENE << 24 | its draw, its frame << 8 | how many} */
#define NATIVE_PRIM_SCENE 0x16
typedef struct NativeSceneMesh {
    const void *vertices, *normals, *commands; /* as a Mesh has them */
    const void *bones;                         /* a skin's: 4 bones and 4 weights (255ths) for each point; NULL: all of it goes with one */
    const unsigned short *uv;                  /* a hi-res skin's texels */
    const void *id;                            /* whose bones these are, the same from a frame to the next */
    const void *place;                         /* their MATRIXes, COUNT of them */
    const int (*hide)[4];                      /* where a bone's points go when it isn't shown, and whether it isn't; NULL: all are */
    int count;
    int x, y;  /* where its textures are in VRAM */
    int color; /* Model.setColor's, -1 for none */
    int shadow, wire, stage, hires, layer; /* HIRES: its skin's atlas, -1 for none */
    int lamp;  /* attack_lights: 1 a fighter's, lit by the attacks; 2 an effect's, what shines of it gives light */
    int pic;   /* the file of its model when a mod has a picture for it (platform/model_pics.c), or 0 */
} NativeSceneMesh;
unsigned native_model_print(unsigned h, const void *commands);
int native_model_pic_open(int fid, unsigned print, int x, int y);
void native_model_pic_close(int fid, int x, int y);
void native_model_pic_face(int fid, int x, int y, int sx, int sy, int dx, int dy, int w, int h);
int native_scene_start(void); /* a fight or a map begins: whether its models will be drawn so */
int native_scene_on(void);
void native_scene_new(const NativeSceneMesh *mesh); /* converted ahead of its first draw */
void native_scene_begin(void);                      /* drawFrame's, before the callbacks, and after them */
void native_scene_end(void);
int native_scene_mesh(const NativeSceneMesh *mesh, const void *view, int shift); /* 0: the game draws it */
void native_scene_flush(unsigned *ot, int shift, int actor, void *prim, const void *end);
int native_stage_wind(float out[3]);
int native_stage_drift(float *c, float *s);
float native_stage_horizon(void);

#include "native_ui_cards_shop.h"
#include "native_ui_itemshop.h"
#include "native_ui_cards_duel.h"

#endif /* NATIVE_H */

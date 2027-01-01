/* rules = rebalance on the game's own code. tools/test_rebalance_game.py builds and runs it: linked with a build's objects, it runs
   as a constructor, before the game's main, and leaves.

   Every case of tools/test_rebalance_game.inc is what the simulator's engine gives (tools/test_rebalance_gen.js) with the game's
   rules (set 0) and with the rebalance's (set 1): how long a side waits for its turn by both speeds, a physical hit's chance in
   128 by the speeds and levels, and what a magic and a physical hit without an element deal. The game's code must give the same
   whole numbers, with the rebalance off and on. */
#include "battle/battle_mode.h"
#include "native_dcb.h"

extern int g_rules;
void native_tables_alloc(int mods);
void native_rules_apply(int boot);

int printf(const char *fmt, ...);
int fflush(void *);
void _exit(int);

static DigimonData digimon[4];
static TechData techs[8];
static PartnerStats partner;
static BattleTableEntry row;
static s32 roll, failed;
static s32 own[5] = {100, 100, 100, 100, 100}, level = 30; /* the partner's strength, defense, spirit, wisdom and speed */

static s32 next(void) { return roll; }
static PartnerStats *partnerStats(s32 i) { return &partner; }
static s32 partyMember(u32 i) { return 0; }
static DigimonData *digimonOf(s32 id) { return &digimon[0]; }
static BattleTableEntry *tableOf(s32 id) { return &row; }
static ItemData item;
static ItemInfo itemInfo;
static ItemInfo *itemOf(s32 id) { return &itemInfo; }
static void totalsOf(s32 member, PartnerTotals *out) {
    s32 i;

    out->fields.level = level;
    for (i = 0; i < 5; i++) {
        out->fields.battle[i] = own[i];
    }
    for (i = 0; i < 7; i++) {
        out->fields.resist[i] = 100;
    }
}

/* SIDE's fighter (0 the partner) with VALUE in STAT and 100 in the others, at LEVEL */
static void set(s32 side, s32 stat, s32 value, s32 lv) {
    s32 i;

    for (i = 0; i < 5; i++) {
        if (side == 0) {
            own[i] = i == stat ? value : 100;
        } else {
            row.stats[i] = i == stat ? value : 100;
        }
    }
    if (side == 0) {
        level = lv;
    } else {
        BATTLE_SETUP.enemies[0].level = lv;
    }
}

static void check(const char *what, s32 set, s32 a, s32 b, s32 c, s32 got, s32 want) {
    if (got != want) {
        failed++;
        printf("FAIL %s, set %d, %d %d %d: %d, not %d\n", what, (int)set, (int)a, (int)b, (int)c, (int)got, (int)want);
    }
}

static void delay(s32 rules, s32 speed, s32 other, s32 want) {
    native_rebalance_active = rules;
    set(0, BATTLE_STAT_SPEED, speed, 30), set(1, BATTLE_STAT_SPEED, other, 30);
    check("the partner's wait", rules, speed, other, 0, FIGHTSTG_getEventDelay(0, 0), want);
    set(1, BATTLE_STAT_SPEED, speed, 30), set(0, BATTLE_STAT_SPEED, other, 30);
    check("the enemy's wait", rules, speed, other, 0, FIGHTSTG_getEventDelay(SIDE_ENEMY, 0), want);
}

static void chance(s32 rules, s32 side, s32 accuracy, s32 speed, s32 lv, s32 other, s32 otherLv, s32 want) {
    s32 got = 0;

    native_rebalance_active = rules;
    techs[0].icon = TECH_PHYSICAL;
    techs[0].accuracy = accuracy;
    set(side, BATTLE_STAT_SPEED, speed, lv), set(1 - side, BATTLE_STAT_SPEED, other, otherLv);
    for (roll = 0; roll < 128; roll++) {
        got += FIGHTSTG_rollHit(side, 1) != 0;
    }
    check(side == 0 ? "the partner's chance" : "the enemy's chance", rules, accuracy, speed - other, lv - otherLv, got, want);
}

static void damage(s32 rules, s32 magic, s32 side, s32 power, s32 a, s32 d, s32 want) {
    native_rebalance_active = rules;
    techs[0].icon = magic ? TECH_MAGIC : TECH_PHYSICAL;
    techs[0].power = power;
    techs[0].accuracy = 127;
    set(side, magic ? BATTLE_STAT_SPIRIT : BATTLE_STAT_ATTACK, a, 30), set(1 - side, magic ? BATTLE_STAT_SPIRIT : BATTLE_STAT_DEFENSE, d, 30);
    roll = 127; /* no critical hit */
    check(magic ? "magic" : "a physical hit", rules, power, a, d, magic ? FIGHTSTG_computeMagicDamage(side, 1) : FIGHTSTG_computeDamage(side, 1), want);
}

/* a change of rules takes at once, both ways: Double Shot's row, over tables as read */
static void live(void) {
    s32 id;
    TechData *t;

    native_tables_alloc(0);
    id = native_dcb_tech(NATIVE_DCB_OMNIMON) + 1;
    t = &TECHS[id - 1];
    g_rules = NATIVE_RULES_DEFAULT;
    native_rules_apply(1);
    g_rules = NATIVE_RULES_REBALANCE;
    native_rules_apply(0);
    check("live, on", 1, id, 0, 0, t->power, 240);
    g_rules = NATIVE_RULES_DEFAULT;
    native_rules_apply(0);
    check("live, off", 0, id, 0, 0, t->power, 0);
}

__attribute__((constructor)) static void run(void) {
    live();
    DIGIMON_DATA = digimon;
    TECHS = techs;
    RANDOM.next = next;
    GAME.funcs.getPartnerStats = partnerStats;
    GAME.funcs.getPartyMember = partyMember;
    GAME.funcs.computeStats = totalsOf;
    GET_DIGIMON = digimonOf;
    FIGHTSTG_battleTableFunc = tableOf;
    FIGHTSTG_battleFuncs.computeStats = FIGHTSTG_computeStats;
    ITEM_FUNCS.get = itemOf;
    itemInfo.data.record = &item;
    digimon[0].id = 1;
    digimon[0].family = 2;
    FIGHTSTG_battle.state.fighters[0][0].id = 1;
    FIGHTSTG_battle.state.fighters[1][0].id = 300;
    BATTLE_SETUP.enemies[0].strength = 16;
    row.family = 3;
    techs[0].element = 1;
    techs[0].family = 1;
    techs[0].effect = 1;
    techs[0].script = 6;
#define D(rules, speed, other, want) delay(rules, speed, other, want);
#define H(rules, side, accuracy, speed, lv, other, otherLv, want) chance(rules, side, accuracy, speed, lv, other, otherLv, want);
#define M(rules, side, power, a, d, want) damage(rules, 1, side, power, a, d, want);
#define P(rules, side, power, a, d, want) damage(rules, 0, side, power, a, d, want);
#include "test_rebalance_game.inc"
    printf(failed ? "%d failed\n" : "ok\n", (int)failed);
    fflush(0);
    _exit(failed != 0);
}

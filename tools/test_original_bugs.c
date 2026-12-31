/* fix_original_bugs (off, then on), on the game's own code. tools/test_original_bugs.py builds and runs it:
   linked with a build's objects, it runs as a constructor, before the game's main, and leaves. */
#include "battle/report.h"
#include "battle/battle_mode.h"
#include "battle/normal_battle.h"
#include "cardgame/card_battle.h"
#include "field/field_mode.h"
#include "menus/item_shop.h"

int printf(const char *fmt, ...);
int fflush(void *);
void _exit(int);

s32 FIGHTSTG_nativeKillEvents(void);

static DigimonData digimon[8];
static TechData techs[400];
static PartnerStats partner;
static BattleStats sides[2]; /* the player's and the enemy's */
static s32 roll, failed;

static s32 next(void) { return roll; }
static PartnerStats *partnerStats(s32 i) { return &partner; }
static BattleStats *stats(u8 side, s32 attacker, s32 fighter) { return &sides[side != 0]; }

static void check(const char *what, s32 got, s32 want) {
    if (got != want) {
        failed++;
        printf("FAIL %s (option %d): %d, not %d\n", what, (int)g_fix_original_bugs, (int)got, (int)want);
    }
}

/* a stat's or a resistance's total gain over every roll, level 1's row */
static s32 gains(s32 growth, s32 resist) {
    s32 total = 0;

    digimon[0].statGrowth[0] = digimon[0].resistGrowth[0] = growth;
    for (roll = 0; roll < 20; roll++) {
        partner.stats[resist ? 12 : 6] = 0;
        STFGTREP_raiseStats(0, 1);
        total += partner.stats[resist ? 12 : 6];
    }
    roll = 0;
    return total;
}

/* how long what KIND does to SIDE lasts: 0 paralysis, 1 confusion, 2 sleep, else the end of a boost by technique KIND */
static s32 lasts(s32 kind, s32 side) {
    s32 i;

    for (i = 0; i < 20; i++) {
        FIGHTSTG_events.events[i].type = 0;
    }
    if (kind == 0) {
        FIGHTSTG_inflictParalysis(side, 1, 10);
    } else if (kind == 1) {
        FIGHTSTG_inflictConfusion(side, 1, 10);
    } else if (kind == 2) {
        FIGHTSTG_inflictSleep(side, 1, 10);
    } else {
        FIGHTSTG_queueBoostEnd(side, 0, 0, kind);
    }
    return FIGHTSTG_newEvent.delay;
}

static s32 noEvent(void) { return 0; }
static s32 delayOf(u8 side, s32 kind) { return side == SIDE_ENEMY ? 400 : 1000; }
static void setSubstate() {}

/* the enemy's wait when the queue is empty and the player goes first */
static s32 enemyWait(void) {
    static BattleMenu menu;

    FIGHTSTG_events.funcs.pop = noEvent;
    FIGHTSTG_events.funcs.getDelay = delayOf;
    menu.setSubstate = setSubstate;
    menu.substate = 27; /* none of WFIGHTMN_states */
    WFIGHTMN_runTurn(&menu);
    return FIGHTSTG_newEvent.delay;
}

/* the ends queued after fighter 2 uses auto recovery twice */
static s32 recoveryEnds(void) {
    s32 i, n = 0;

    for (i = 0; i < 99; i++) {
        FIGHTSTG_events.events[i].type = 0;
    }
    FIGHTSTG_battle.state.active[0] = 2;
    FIGHTSTG_queueAutoRecoverEnd(0);
    FIGHTSTG_queueAutoRecoverEnd(0);
    FIGHTSTG_battle.state.active[0] = 0;
    for (i = 0; i < 99; i++) {
        n += FIGHTSTG_events.events[i].type == EVENT_AUTO_RECOVER_END;
    }
    return n;
}

static u32 lcg = 1;
static s32 randomNumber(void) { return (lcg = lcg * 1103515245 + 12345) >> 16 & 0x7FFF; }

/* how many of 4000 shuffles of the first 40 cards leave the first one on top (100 when fair), or -1 when a card is lost */
static s32 firstStays(void) {
    static CardBattle battle;
    CardPile *pile = &battle.sides[0].pile;
    s32 i, k, n = 0;

    RANDOM.next = randomNumber;
    for (k = 0; k < 4000; k++) {
        u8 seen[40] = { 0 };

        for (i = 0; i < 40; i++) {
            pile->deck[i] = i;
        }
        CARDGAME_shufflePile(&battle, 0, 40);
        n += pile->deck[0] == 0;
        for (i = 0; i < 40; i++) {
            if (pile->deck[i] < 0 || pile->deck[i] >= 40 || seen[pile->deck[i]]++) {
                return -1;
            }
        }
    }
    for (i = 0; i < 40; i++) {
        pile->deck[i] = i;
    }
    CARDGAME_shufflePile(&battle, 10, 5); /* what was drawn stays where it is */
    for (i = 0; i < 40; i++) {
        if ((i < 10 || i >= 15) && pile->deck[i] != i) {
            return -1;
        }
    }
    RANDOM.next = next;
    return n;
}

static ItemInfo *noItem(s32 id) {
    static s32 record[16];
    static ItemInfo info;

    info.type = 0xFF;
    info.data.record = (void *)record;
    return &info;
}

/* the charisma the shop shows for partner 0 with its whole equipment set */
static s32 shopCharisma(void) {
    StatBlock out;
    s32 i;

    ITEM_FUNCS.get = (void *)noItem;
    GAME.funcs.computeStats = computeStats;
    for (i = 0; i < 4; i++) {
        GAME.partners[0].info.equip[i] = EQUIP_SETS[0].items[i];
    }
    STITSHOP_computeStats(0, &out);
    return out.stats[STAT_CHARISMA];
}

static s32 scrollX, scrollY, passed;
static void setScroll(Layer *layer, s32 x, s32 y) { scrollX = (x >> 8) + 0xA0, scrollY = (y >> 8) + 0x8C; }
static void nothing() {}
static Layer *mapLayer(s32 id) {
    static Layer layer;

    layer.setScroll = (void *)setScroll;
    layer.setKeepView = (void *)nothing;
    return &layer;
}
static s32 frameTime(void) { return 1; }
static void nextStep(Camera *task) { task->step++; }
static void nextSubstate(BattleCamera *task) { passed = 1; }

/* the field camera's longest move in a frame while it pans 400 across and 4 down, to an actor that walks WALK a frame; -1 when it
   doesn't end on it */
static s32 panJump(s32 walk) {
    static Camera camera;
    static Actor actor;
    s32 i, x, most = 0;

    HEAP.zero(&camera, sizeof camera);
    camera.state = TASK_RUN;
    camera.nextStep = nextStep;
    camera.voice = -1;
    camera.hasBounds = 1;
    camera.bounds.x = camera.bounds.y = 4000;
    camera.target = &actor;
    camera.pan.x = camera.pan.y = 1000;
    actor.tile.x = 1400;
    actor.tile.y = 1004;
    for (i = 0, x = 1000; i < 60; i++, x = scrollX) {
        FIELDSTG_updateCamera(&camera);
        if (scrollX - x > most) {
            most = scrollX - x;
        }
        actor.tile.x += walk;
    }
    return camera.step == 2 && scrollX == actor.tile.x - walk && scrollY == 1004 ? most : -1;
}

/* the ticks the battle camera takes for a fade of TIME */
static s32 fadeTicks(s32 time) {
    static BattleCamera camera;
    static CameraView view;
    s32 i;

    camera.setState = setSubstate;
    camera.nextSubstate = nextSubstate;
    FIGHTSTG_fadeBattleCamera(&camera, &view, &view, time);
    camera.state = TASK_RUN;
    camera.substate = 1;
    for (i = passed = 0; !passed && i < 1000; i++) {
        FIGHTSTG_updateBattleCamera(&camera);
    }
    return i;
}

__attribute__((constructor)) static void run(void) {
    s32 on, i, base;

    DIGIMON_DATA = digimon;
    TECHS = techs;
    RANDOM.next = next;
    GAME.funcs.getPartnerStats = partnerStats;
    FIGHTSTG_battleFuncs.computeStats = stats;
    GFX.funcs.getLayer = (void *)mapLayer;
    GFX.funcs.getFrameTime = (void *)frameTime;
    for (i = 0; i < 8; i++) {
        digimon[0].statGrowth[i % 6] = digimon[0].resistGrowth[i % 7] = 1;
    }
    sides[0].stats[BATTLE_STAT_SPIRIT] = 100; /* the player's spirit, over the enemy's */
    sides[1].stats[BATTLE_STAT_SPIRIT] = 20;
    for (i = 0; i < RESIST_COUNT; i++) {
        sides[0].resist[i] = 30;
        sides[1].resist[i] = 5;
    }
    techs[9].effect = TECH_EFFECT_LOWER_ATTACK;
    techs[10].effect = 28; /* lowers the speed */
    techs[11].effect = 22; /* raises the attack */

    techs[12].element = 1;
    techs[12].elementPower = 64;

    for (on = 0; on < 2; on++) {
        g_fix_original_bugs = on;
        check("a growth of 5 over a 4, stats", gains(5, 0) > gains(4, 0), on);
        if (on) {
            check("a growth of 5 over a 4, resistances", gains(5, 1) > gains(4, 1), 1); /* off: it reads past the table */
        }
        /* the player on the enemy, spirit 100 against resistances of 5 each; off, 20 against 30 each */
        base = on ? (100 + 10) * 8 - 10 * 8 : (20 + 10) * 8 - 60 * 8;
        check("paralysis", lasts(0, SIDE_ENEMY), 3000 + base);
        check("confusion", lasts(1, SIDE_ENEMY), 3000 + base);
        check("sleep", lasts(2, SIDE_ENEMY), 1000 + base);
        check("lowered attack", lasts(10, SIDE_ENEMY), on ? 3000 : 2200);
        check("lowered speed", lasts(11, SIDE_ENEMY), on ? 3000 : 2200);
        check("raised attack", lasts(12, SIDE_ENEMY), 2200);
        /* magic of no element against a partner of speed 10: a chance of 4 in 128, or 68 with the speed as its resistance */
        for (i = 6; i < 12; i++) {
            partner.stats[i] = 10;
        }
        roll = 50;
        check("a critical hit with no element", FIGHTSTG_rollMagicCritical(SIDE_ENEMY, 13), !on);
        roll = 3;
        check("its base chance", FIGHTSTG_rollMagicCritical(SIDE_ENEMY, 13), 1);
        roll = 0;

        HEAP.zero(FIGHTSTG_action.effects, sizeof FIGHTSTG_action.effects);
        FIGHTSTG_action.effects[TECH_EFFECT_PARALYSIS] = 9;
        check("a kill with a status alone", FIGHTSTG_nativeKillEvents(), 0);
        FIGHTSTG_action.effects[TECH_EFFECT_STEAL] = 1;
        check("a kill that steals", FIGHTSTG_nativeKillEvents(), on);
        check("its item", FIGHTSTG_action.effects[TECH_EFFECT_STEAL], 1);
        check("its status", FIGHTSTG_action.effects[TECH_EFFECT_PARALYSIS], on ? 0 : 9);

        check("the enemy's first wait", enemyWait(), on ? 200 : 500);
        check("auto recovery's ends", recoveryEnds(), on ? 1 : 2);
        i = firstStays();
        check("a card that stays on top", i >= 60 && i <= 140, on);
        check("no card lost", i >= 0, 1);
        check("the shop's equipment set", shopCharisma(), on ? 20 : 0);
        check("the field camera's pan", panJump(0), on ? 100 : 169);
        check("its pan to one that walks", panJump(2) > 0 && panJump(2) <= 102, on);
        check("a camera of 60 ticks", fadeTicks(60), on ? 60 : 61);
        check("a camera of 300 ticks", fadeTicks(300), on ? 300 : 316);
        check("a camera of 256 ticks", fadeTicks(256), 256);
    }
    printf(failed ? "%d failed\n" : "ok\n", (int)failed);
    fflush(0);
    _exit(failed != 0);
}

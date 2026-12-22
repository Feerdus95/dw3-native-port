/* fix_original_bugs (off, then on), on the game's own code. tools/test_original_bugs.py builds and runs it:
   linked with a build's objects, it runs as a constructor, before the game's main, and leaves. */
#include "battle/report.h"
#include "battle/battle_mode.h"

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

__attribute__((constructor)) static void run(void) {
    s32 on, i, base;

    DIGIMON_DATA = digimon;
    TECHS = techs;
    RANDOM.next = next;
    GAME.funcs.getPartnerStats = partnerStats;
    FIGHTSTG_battleFuncs.computeStats = stats;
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
    }
    printf(failed ? "%d failed\n" : "ok\n", (int)failed);
    fflush(0);
    _exit(failed != 0);
}

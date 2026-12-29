/* extra_elements on the game's own code. tools/test_elements_damage.py builds and runs it: linked with a build's objects, it runs
   as a constructor, before the game's main, and leaves.

   Off, every hit is the game's: GOLDEN is what this same file gave built against the code before the option (--golden, with
   -DELEMENTS_OLD), for the game's elements and none, physical and magic, either side, with and without a critical hit, an
   accessory's element and a boost of the field. On, those stay, and a technique of earth, light or nature reads none of the
   target's status resistances, which lie where the game's code would look for an eighth element: changing them changes nothing. */
#include "battle/battle_mode.h"

int printf(const char *fmt, ...);
int fflush(void *);
void _exit(int);

static DigimonData digimon[4];
static TechData techs[8];
static PartnerStats partner;
static BattleTableEntry row;
static s32 roll, failed;

static s32 next(void) { return roll; }
static PartnerStats *partnerStats(s32 i) { return &partner; }
static s32 partyMember(u32 i) { return 0; }
static DigimonData *digimonOf(s32 id) { return &digimon[0]; }
static BattleTableEntry *tableOf(s32 id) { return &row; }
static void totalsOf(s32 member, PartnerTotals *out) {
    s32 i;

    out->fields.level = 30;
    for (i = 0; i < 6; i++) {
        out->fields.battle[i] = 150 - i * 12;
    }
    for (i = 0; i < 7; i++) {
        out->fields.resist[i] = 70 + i * 45; /* 70 .. 340: all three ranges of the magic's */
    }
}

#ifndef ELEMENTS_OLD
static const s16 GOLDEN[] = {
#include "test_elements_damage.inc"
};
#endif
static s32 at;

/* one hit's damage, checked against the next of GOLDEN (or printed, making it) */
static s32 hit(const char *what, s32 side, s32 magic, s32 element, s32 crit) {
    s32 got;

    techs[0].icon = magic ? TECH_MAGIC : TECH_PHYSICAL;
    techs[0].element = element;
    roll = crit ? 0 : 127;
    got = magic ? FIGHTSTG_computeMagicDamage(side, 1) : FIGHTSTG_computeDamage(side, 1);
#ifdef ELEMENTS_OLD
    printf("%d,%s", (int)got, ++at % 16 ? " " : "\n");
#else
    if (what != 0 && got != GOLDEN[at++]) {
        failed++;
        printf("FAIL %s: side %d, %s, element %d, critical %d: %d, not %d\n", what, (int)side, magic ? "magic" : "physical", (int)element,
               (int)crit, (int)got, (int)GOLDEN[at - 1]);
    }
#endif
    return got;
}

/* every case of the game's elements (0 and 1: none) */
static void game(const char *what) {
    s32 side, magic, element, crit, acc, boost;

    at = 0;
    for (boost = 0; boost < 2; boost++) {
        FIGHTSTG_battle.state.boost.element = boost ? 4 : 0; /* of ice: more for ice, less for fire */
        FIGHTSTG_battle.state.boost.amount = 64;
        for (acc = 0; acc < 2; acc++) {
            partner.equip[4] = acc ? 0x156 : 0; /* Water Power 1 */
            for (side = 0; side < 2; side++) {
                for (magic = 0; magic < 2; magic++) {
                    for (element = 0; element < 9; element++) {
                        for (crit = 0; crit < 2; crit++) {
                            hit(what, side, magic, element, crit);
                        }
                    }
                }
            }
        }
    }
    partner.equip[4] = 0;
    FIGHTSTG_battle.state.boost.element = 0;
}

static ItemData water;
static ItemInfo waterInfo;
static ItemInfo *itemOf(s32 id) { return &waterInfo; }

__attribute__((constructor)) static void run(void) {
    s32 i, side, magic, element, before;

    DIGIMON_DATA = digimon;
    TECHS = techs;
    RANDOM.next = next;
    GAME.funcs.getPartnerStats = partnerStats;
    GAME.funcs.getPartyMember = partyMember;
    GAME.funcs.computeStats = totalsOf;
    GET_DIGIMON = digimonOf;
    FIGHTSTG_battleTableFunc = tableOf;
    ITEM_FUNCS.get = itemOf;
    water.acc.amount = 8;
    waterInfo.data.record = &water;
    digimon[0].id = 1;
    digimon[0].family = 2;
    FIGHTSTG_battle.state.fighters[0][0].id = 1;
    FIGHTSTG_battle.state.fighters[1][0].id = 300;
    BATTLE_SETUP.enemies[0].strength = 24;
    BATTLE_SETUP.enemies[0].level = 30;
    for (i = 0; i < 5; i++) {
        row.stats[i] = 90 + i * 7;
    }
    for (i = 0; i < 7; i++) {
        row.resist[i] = 60 + i * 50; /* 60 .. 360 */
    }
    row.family = 3;
    techs[0].power = 200;
    techs[0].elementPower = 48;
    techs[0].accuracy = 100;
    techs[0].family = 1;
    techs[0].script = 6;
#ifdef ELEMENTS_OLD
    game(0);
    printf("\n");
#else
    if (sizeof GOLDEN / sizeof *GOLDEN != 2 * 2 * 2 * 2 * 9 * 2) {
        failed++;
        printf("FAIL GOLDEN has %d numbers\n", (int)(sizeof GOLDEN / sizeof *GOLDEN));
    }
    native_elements_active = 0;
    game("off");
    native_elements_active = 1;
    game("on, the game's elements");
    for (side = 0; side < 2; side++) {
        for (magic = 0; magic < 2; magic++) {
            for (element = 9; element < 12; element++) {
                const BattleStats *target = &FIGHTSTG_battleFuncs.stats[1];
                s32 want = side == 0 ? 210 : 136; /* the enemy's middle one of 60 .. 360; the partner's 100 and 29 levels of 5 quarters */
                s32 base;

                for (i = RESIST_POISON; i < RESIST_COUNT; i++) {
                    row.resist[i] = 1; /* what a hit of an eighth element would be divided by */
                    digimon[0].statusResists[i - RESIST_POISON] = 1;
                }
                before = hit(0, side, magic, element, 0);
                if (native_elements_resist(target, element) != want) {
                    failed++;
                    printf("FAIL side %d, element %d: resisted by %d, not %d\n", (int)side, (int)element,
                           (int)native_elements_resist(target, element), (int)want);
                }
                /* the hit by hand, from the stats the game left: no critical, family, boost or cut */
                if (magic) {
                    base = side == 0 ? 200 : 200 * 24 / 16;
                    base = base * (FIGHTSTG_battleFuncs.stats[0].stats[BATTLE_STAT_SPIRIT] * 50 / target->stats[BATTLE_STAT_SPIRIT] + 50) / 100;
                    base = base * (125 - want / 4) / 100;
                } else {
                    base = (side == 0 ? 200 : 200 * 24 / 16) * FIGHTSTG_battleFuncs.stats[0].stats[BATTLE_STAT_ATTACK] / target->stats[BATTLE_STAT_DEFENSE];
                    base += base * 48 * 2 / want;
                }
                if (before != base) {
                    failed++;
                    printf("FAIL side %d, %s, element %d: %d, not %d\n", (int)side, magic ? "magic" : "physical", (int)element, (int)before, (int)base);
                }
                for (i = RESIST_POISON; i < RESIST_COUNT; i++) {
                    row.resist[i] = 900;
                    digimon[0].statusResists[i - RESIST_POISON] = 250;
                }
                if (hit(0, side, magic, element, 0) != before) {
                    failed++;
                    printf("FAIL side %d, %s, element %d: the status resistances change the hit\n", (int)side, magic ? "magic" : "physical", (int)element);
                }
            }
        }
    }
    /* a boost of wind on the field takes a quarter of its amount off a hit of earth, and nothing off the others */
    FIGHTSTG_battle.state.boost.element = 5;
    FIGHTSTG_battle.state.boost.amount = 64;
    if (FIGHTSTG_getElementBoost(1000, 9) != -250 || FIGHTSTG_getElementBoost(1000, 10) != 0 || FIGHTSTG_getElementBoost(1000, 11) != 0) {
        failed++;
        printf("FAIL the field's boost against earth: %d\n", (int)FIGHTSTG_getElementBoost(1000, 9));
    }
    FIGHTSTG_battle.state.boost.element = 0;
    printf(failed ? "%d failed\n" : "ok\n", (int)failed);
#endif
    fflush(0);
    _exit(failed != 0);
}

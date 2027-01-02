/* enemy_ai, on the game's own code. tools/test_original_bugs.py enemy_ai builds and runs it: linked with a build's objects, it runs as
   a constructor, before the game's main, and leaves. */
#include "battle/battle_mode.h"
#include "engine/game.h"

int printf(const char *fmt, ...);
int fflush(void *);
void _exit(int);
s32 FIGHTSTG_nativePickAction(s32 row);
s32 FIGHTSTG_nativeLastAttack(s32 copy);
extern s32 FIGHTSTG_nativeEstimate;

static BattleTableEntry entry;
static DigimonData digimon[2];
static PartnerStats stats;
static TechData techs[443];
enum { HIT = 1, STRONG, POISON }; /* made up techniques; the others are by the game's numbers (tech_action.c) */
static s32 draws, failed, fire = 100, wisdom = 200; /* the partner's */
static BattleFighter *enemy = &FIGHTSTG_battle.state.fighters[1][0], *partner = &FIGHTSTG_battle.state.fighters[0][0];

static s32 next(void) { return draws++ * 7 & 0xFFF; }
static BattleTableEntry other; /* enemy 301, which comes in */
static BattleTableEntry *table(s32 id) { return id == 301 ? &other : &entry; }
static s32 member(u32 i) { return 0; }
static PartnerStats *partnerStats(s32 i) { return &stats; }
static DigimonData *anyDigimon(s32 id) { return digimon; }
static void totals(s32 i, PartnerTotals *out) {
    HEAP.zero(out, sizeof *out);
    out->fields.level = 50;
    for (i = 0; i < 12; i++) {
        *(i < 5 ? &out->fields.battle[i] : &out->fields.resist[i - 5]) = i < 5 ? 200 : 100;
    }
    out->fields.battle[BATTLE_STAT_WISDOM] = wisdom;
    out->fields.resist[0] = fire;
}

static void check(const char *what, s32 good) {
    if (!good) {
        failed++;
        printf("FAIL %s\n", what);
    }
}

/* how many of 200 turns whose rules reach ROW are technique TARGET */
static s32 picks(s32 row, s32 target) {
    s32 i, n = 0;

    for (i = 0; i < 200; i++) {
        n += FIGHTSTG_nativePickAction(row) == target;
    }
    return n;
}

/* how many of 200 turns of the last enemy are the technique it copied */
static s32 copies(void) {
    s32 i, n = 0;

    for (i = 0; i < 200; i++) {
        n += FIGHTSTG_nativeLastAttack(NATIVE_LAST_COPY) == NATIVE_LAST_COPY;
    }
    return n;
}

/* technique ID as the enemy's second, which its rules name */
static void second(s32 id) {
    entry.techs[1] = id;
    enemy->hp = enemy->maxHp = 1000, enemy->mp = enemy->maxMp = 500, enemy->charge = 0;
    partner->hp = partner->maxHp = 1000, partner->mp = partner->maxMp = 100, partner->flags = 0;
    HEAP.zero(enemy->boosts, sizeof enemy->boosts);
    HEAP.zero(partner->boosts, sizeof partner->boosts);
    FIGHTSTG_battle.state.kind = BATTLE_KIND_NORMAL;
}

__attribute__((constructor)) static void run(void) {
    s32 i, k, hit = HIT, strong = STRONG, poison = POISON;

    GAME.funcs.getPartyMember = member;
    GAME.funcs.getPartnerStats = partnerStats;
    GET_DIGIMON = anyDigimon;
    GAME.funcs.computeStats = totals;
    DIGIMON_DATA = digimon;
    TECHS = techs;
    for (i = 0; i < 443; i++) { /* (the disc's are not here) */
        TechData plain = { 10, 100, TECH_PHYSICAL, 2, 110, 1, 1, 1, 1, 1, 1 };

        plain.hitCount = 1;
        techs[i] = plain;
        if (i >= 10) {
            techs[i].icon = i + 1 >= 0xB8 && i + 1 <= 0xC5 ? 4 : i + 1 >= 0xC6 && i + 1 <= 0xD4 ? 5 : 2 + i % 5;
            techs[i].effect = i % 36, techs[i].element = i % 9, techs[i].effectPower = 32, techs[i].effectChance = 64;
        }
    }
    techs[HIT - 1].mp = 0;
    techs[STRONG - 1].icon = TECH_MAGIC, techs[STRONG - 1].power = 300;
    techs[POISON - 1].effect = TECH_EFFECT_POISON, techs[POISON - 1].effectChance = techs[POISON - 1].effectPower = 100;
    techs[0xB8 - 1].power = 1, techs[0xBA - 1].power = 20;
    FIGHTSTG_battleTableFunc = table;
    RANDOM.next = next;
    BATTLE_SETUP.enemies[0].level = 50, BATTLE_SETUP.enemies[0].strength = 16;
    enemy->id = 300, partner->id = 200, digimon[0].id = 200;
    for (i = 0; i < RESIST_COUNT; i++) {
        entry.resist[i] = 100, entry.stats[i % 5] = 200;
    }
    entry.id = 300, entry.techs[0] = hit;
    for (i = 0; i <= BATTLE_TABLE_FALLBACK; i++) {
        entry.actions[i].target = i == 0 ? 2 : 1, entry.actions[i].condition = 0;
    }

    second(strong);
    g_enemy_ai = 0;
    check("off: its rule, and no random number", picks(0, strong) == 200 && picks(1, hit) == 200 && draws == 0);
    g_enemy_ai = 1;
    check("the stronger technique", picks(1, strong) == 200);
    enemy->mp = TECHS[strong - 1].mp - 1;
    check("no MP: the plain attack, and the turn isn't lost", picks(0, hit) == 200);
    second(strong);
    FIGHTSTG_battle.state.kind = BATTLE_KIND_UNK2;
    check("the battle that ends by its attack", picks(1, hit) == 200);
    for (k = 12; k <= 18; k += k == 13 ? 5 : 1) {
        second(strong);
        entry.actions[1].condition = k, entry.actions[1].conditionArg = 3;
        check("a scripted rule", picks(1, hit) == 200);
    }
    entry.actions[1].conditionArg = 1;
    check("every turn is no script", picks(1, strong) == 200);
    entry.actions[1].target = 4;
    check("running away", picks(1, -1) == 200);
    entry.actions[1].target = 1, entry.actions[1].condition = 0;

    second(0xBA); /* a heal */
    check("no heal with its life full", picks(0, hit) == 200);
    enemy->hp = 100;
    check("a heal when it needs it", picks(1, 0xBA) > 150);

    second(0xD1); /* a charge */
    enemy->charge = 1;
    check("no charge over another", picks(0, hit) == 200);
    second(0xC6); /* its attack up */
    k = picks(0, 0xC6);
    enemy->boosts[0] = 50;
    check("no boost over another", k > 0 && picks(0, 0xC6) == 0);

    second(poison);
    k = picks(0, poison);
    partner->flags = FIGHTER_POISONED;
    check("less poison over poison", picks(0, poison) <= k);

    second(hit); /* bringing in another: the partner's last technique is strong against this one, and not against that one */
    other = entry, other.id = 301;
    enemy[1].id = 301, enemy[1].hp = enemy[1].maxHp = 1000;
    entry.actions[2].target = 8;
    techs[STRONG - 1].element = 3, entry.resist[1] = 20, other.resist[1] = 100;
    FIGHTSTG_action.side = SIDE_PLAYER, FIGHTSTG_action.tech = STRONG;
    check("a switch to one that stands it", picks(0, -5) > 20);
    other.resist[1] = 20;
    check("no switch to another as weak", picks(0, -5) == 0);
    other.resist[1] = 100, enemy[1].hp = 0;
    check("no switch to a fallen one", picks(0, -5) == 0);
    entry.actions[2].target = 1, entry.resist[1] = 100, enemy[1].id = 0;

    second(hit);
    for (k = 0; k < 443; k++) { /* any technique in any state: an action of its own, and no division by 0 */
        static const s16 hps[] = { 0, 1, 500, 1000 };

        for (i = 0; i < 4; i++) {
            s32 got;

            second(k + 1);
            enemy->hp = hps[i], partner->hp = hps[3 - i];
            if (i == 0) {
                enemy->maxMp = enemy->mp = partner->maxHp = partner->mp = 0;
            }
            FIGHTSTG_action.side = SIDE_PLAYER, FIGHTSTG_action.tech = k + 1;
            got = FIGHTSTG_nativePickAction(k & 1);
            if (got != hit && got != k + 1) {
                check("an action of its own", 0);
            }
        }
    }
    second(hit); /* the last enemy: the fire it copied, or its own attack */
    FIGHTSTG_battle.state.kind = BATTLE_KIND_FINAL_LAST, FIGHTSTG_battle.state.tech = STRONG;
    techs[NATIVE_LAST_OWN - 1] = techs[HIT - 1];
    techs[NATIVE_LAST_OWN - 1].icon = TECH_MAGIC, techs[NATIVE_LAST_OWN - 1].accuracy = 127;
    techs[NATIVE_LAST_COPY - 1] = techs[NATIVE_LAST_OWN - 1];
    techs[NATIVE_LAST_COPY - 1].element = ELEMENT_FIRST;
    partner->hp = partner->maxHp = 9999;
    fire = 999;
    check("the last enemy: not what does nothing", copies() == 0);
    fire = 20;
    check("the last enemy: what the partner is weak to", copies() == 200);
    fire = 100;
    k = copies();
    check("the last enemy: both when they are as good", k > 50 && k < 150);
    techs[NATIVE_LAST_COPY - 1].effect = TECH_EFFECT_SLEEP, techs[NATIVE_LAST_COPY - 1].effectChance = techs[NATIVE_LAST_COPY - 1].effectPower = 127;
    i = copies();
    partner->flags = FIGHTER_ASLEEP;
    check("the last enemy: sleep for one awake", i > k && copies() < i);
    partner->flags = 0, fire = 999;
    FIGHTSTG_battle.state.tech = 0;
    check("the last enemy: it copied none", copies() == 200);
    FIGHTSTG_battle.state.tech = STRONG, wisdom = 3000;
    FIGHTSTG_nativeEstimate = 1;
    check("the last enemy hits 1 in 4 at least", FIGHTSTG_rollMagicHit(SIDE_ENEMY, NATIVE_LAST_COPY) == 0x20 && FIGHTSTG_rollMagicHit(SIDE_ENEMY, NATIVE_LAST_OWN) == 0x20);
    check("and no other technique", FIGHTSTG_rollMagicHit(SIDE_ENEMY, STRONG) < 0x20);
    g_enemy_ai = 0;
    check("off: no least", FIGHTSTG_rollMagicHit(SIDE_ENEMY, NATIVE_LAST_COPY) < 0x20);
    FIGHTSTG_nativeEstimate = 0, k = draws;
    check("off: the copy, and no random number", copies() == 200 && draws == k);
    check("the rolls are the game's again", FIGHTSTG_nativeEstimate == 0);
    printf(failed ? "%d failed\n" : "enemy_ai: all passed\n", (int)failed);
    fflush(0);
    _exit(failed);
}

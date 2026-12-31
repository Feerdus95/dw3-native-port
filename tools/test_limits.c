/* The PSX's limits raised, and equipment's effects read from the items' records, on the game's own code. tools/test_original_bugs.py
   limits builds and runs it: linked with a build's objects, it runs as a constructor, before the game's main, and leaves. */
#include "battle/battle_mode.h"
#include "engine/game.h"
#include "field/field_mode.h"

/* the original's code beside the port's, under other names: every item must do the same in both */
#undef NATIVE
#define FIGHTSTG_computeStats original_computeStats
#define FIGHTSTG_getGaugeGain original_getGaugeGain
#define FIGHTSTG_getTechCost original_getTechCost
#define FIGHTSTG_changeBoost original_changeBoost
#define FIGHTSTG_boostStats original_boostStats
#include "../../dw3_decomp/src/battle/battle_mode/stats.c"
#include "../../dw3_decomp/src/battle/battle_mode/boosts.c"
#undef FIGHTSTG_computeStats
#undef FIGHTSTG_getGaugeGain
#undef FIGHTSTG_getTechCost
#define NATIVE 1

int printf(const char *fmt, ...);
int fflush(void *);
void _exit(int);
int memcmp(const void *a, const void *b, __SIZE_TYPE__ n);
BattleStats *FIGHTSTG_computeStats(u8 side, s32 which, s32 index);
s32 FIGHTSTG_getGaugeGain(s32 damage);
s32 FIGHTSTG_getTechCost(u8 side, s32 id);

static DigimonData digimon[2];
static PartnerStats partner;
static s32 failed;
static struct {
    s32 magic, size;
    u8 data[3 * 1000 + 1];
} packed;
static MotionStep steps[5];
static Task tasks[TASK_REGISTRY_SIZE + 1];
static Actor actors[NATIVE_FIELD_BOXES + 1];
static s32 frames;

static void check(const char *what, s32 got, s32 want) {
    if (got != want) {
        failed++;
        printf("FAIL %s: %d, not %d\n", what, (int)got, (int)want);
    }
}

static s32 member(u32 i) { return 0; }
static PartnerStats *partnerStats(s32 i) { return &partner; }
static void totals(s32 i, PartnerTotals *out) { HEAP.zero(out, sizeof *out); }
static DigimonData *anyDigimon(s32 id) { return digimon; }
static void *entry(s32 file) { return steps; }
static void *archiveEntry(s32 i, void *archive) { return archive; }
static s32 frameCount(void) { return ++frames; }

/* what is worn, by both codes: the battle's stats, the gauge and a technique's cost */
static s32 same(void) {
    BattleStats was = *original_computeStats(0, 0, 0);

    return memcmp(&was, FIGHTSTG_computeStats(0, 0, 0), sizeof was) == 0 && original_getGaugeGain(80) == FIGHTSTG_getGaugeGain(80) &&
           original_getTechCost(0, 1) == FIGHTSTG_getTechCost(0, 1);
}

static void equipment(void) {
    static const s32 HANDS[] = {0, 0x5C, 0x5E, 0x6D, 0x96, 0x97, 0xB4, 0xBF, 0xD2}; /* none, a plain one and one of each effect */
    s32 id, other, h, slot, bad = 0;

    GAME.funcs.getPartyMember = member;
    GAME.funcs.getPartnerStats = partnerStats;
    GAME.funcs.computeStats = totals;
    GET_DIGIMON = anyDigimon;
    DIGIMON_DATA = digimon;
    FIGHTSTG_battle.state.fighters[0][0].maxHp = 100;
    g_fix_equip_stacking = 0;
    g_proxy_percent = 0;
    for (id = 0x5C; id < 0x124; id++) { /* each weapon and armour wherever something is worn */
        for (slot = 0; slot < 4; slot++) {
            HEAP.zero(partner.equip, sizeof partner.equip);
            partner.equip[slot] = id;
            bad += !same();
        }
    }
    check("weapons and armour", bad, 0);
    HEAP.zero(partner.equip, sizeof partner.equip);
    partner.equip[2] = 0x97;
    ITEMS[0x97 - 1].data.weapon->hitEffect = NWE_NONE;
    check("a Venom Fang without its poison", same(), 0);
    ITEMS[0x97 - 1].data.weapon->hitEffect = NWE_POISON;
    for (h = 0; h < 9; h++) { /* each two accessories, beside each kind of weapon */
        HEAP.zero(partner.equip, sizeof partner.equip);
        partner.equip[2] = HANDS[h];
        for (id = 0x124; id <= 0x167; id++) {
            for (other = 0x123; other <= 0x167; other++) {
                partner.equip[4] = id;
                partner.equip[5] = other == 0x123 ? 0 : other;
                bad += !same();
            }
        }
    }
    check("accessories", bad, 0);
    HEAP.zero(partner.equip, sizeof partner.equip);
    check("no EXP Adapter", native_worn(partner.equip, NAE_EXP), 0);
    partner.equip[5] = 0x141;
    check("EXP Adapter", native_worn(partner.equip, NAE_EXP), 20);
    partner.equip[4] = 0x142;
    check("BIT Adapter", native_worn(partner.equip, NAE_BITS), 20);
    partner.equip[4] = 0x140;
    check("auto recovery", native_worn(partner.equip, NAE_RECOVERY), 1);
    partner.equip[4] = 0x152;
    check("training", native_worn(partner.equip, NAE_TRAINING), 6);

    for (id = 1; id <= NATIVE_ITEMS; id++) { /* read and written back, all of it stays */
        NativeEquip e;
        ItemInfo was = ITEMS[id - 1];
        AccessoryData acc;

        if (!native_equip_get(id, &e)) {
            continue;
        }
        if (e.kind == NEQ_ACCESSORY) {
            acc = *was.data.acc;
        }
        native_equip_set(id, &e);
        bad += memcmp(&was, &ITEMS[id - 1], sizeof was) != 0;
        if (e.kind == NEQ_ACCESSORY) {
            bad += acc.group != was.data.acc->group && acc.kind == EQUIP_KIND_GROUP_ACCESSORY;
            partner.equip[4] = id;
            bad += native_accessory_power(id) != (e.v[NEQ_EFFECT] != 0 ? e.v[NEQ_POWER] : e.v[NEQ_AMOUNT1]) && acc.stat != 0;
        }
    }
    check("written back", bad, 0);
}

static void motion(s32 count) {
    static Model model;
    static ModelControl control;
    s32 i, bad = 0;

    HEAP.init();
    HEAP.zero(&model, sizeof model);
    model.control = &control;
    model.nativeRoom = NATIVE_KEYFRAMES;
    model.keyframes = model.nativeFrames[0];
    model.blendTargets = model.nativeFrames[1];
    model.blendSources = model.nativeFrames[2];
    model.motionDone = 77; /* and what is after the arrays */
    steps[0] = (MotionStep){0, count, 10, 10 + count};
    steps[1] = (MotionStep){1, 0, -1, 0};
    steps[2].index = 0x7FFF;
    FIGHTSTG_setMotion(&model, 1, 1);
    check("a motion's keyframes", model.keyframeCount, count + 1);
    for (i = 0; i < count; i++) {
        bad += model.keyframes[i] != 10 + i || model.blendTargets[i] != 0;
    }
    check("their frames", bad, 0);
    check("its end", model.keyframes[count], 0xFFFF);
    check("its own room", model.nativeGrown != NULL, count + 2 > NATIVE_KEYFRAMES);
    check("the model after it", model.control == &control, 1);
}

__attribute__((constructor)) static void test(void) {
    s32 i, n;
    Vec2 at;

    HEAP.init();
    native_equipment_start();
    equipment();

    clearTaskRegistry();
    for (i = 0; i <= TASK_REGISTRY_SIZE; i++) {
        tasks[i].id = 5;
        registerTask(&tasks[i]);
    }
    for (n = 0, i = findTask(5, -1, -1) != NULL; i; i = findNextTask() != NULL) {
        n++;
    }
    check("tasks found", n, 256);

    FILE_CACHE.getEntry = (void *)entry;
    FILE_CACHE.getArchiveEntry = (void *)archiveEntry;
    motion(100);
    motion(NATIVE_KEYFRAMES);
    motion(9000);

    packed.magic = RLEN_MAGIC;
    for (i = 0; i < 1000; i++) { /* 127 of a byte, and one as it is */
        packed.data[4 * i] = 0xFF;
        packed.data[4 * i + 1] = i;
        packed.data[4 * i + 2] = 1;
        packed.data[4 * i + 3] = 7;
        if (4 * i + 8 > (s32)sizeof packed.data) {
            i++;
            break;
        }
    }
    packed.data[4 * i] = 0;
    check("a packed file's size", native_rlen_size(&packed), 128 * i);
    packed.size = 1 << 20;
    check("its header's, when more", native_rlen_size(&packed), 1 << 20);

    clearTaskRegistry();
    GFX.funcs.getFrameCount = (void *)frameCount;
    TASK_REGISTRY.funcs.find = findTask;
    TASK_REGISTRY.funcs.findNext = findNextTask;
    for (i = 0; i <= NATIVE_FIELD_BOXES; i++) {
        actors[i].id = FIELD_TASK_ACTOR;
        actors[i].key2 = 1;
        actors[i].halfWidth = 8;
        actors[i].tile.x = 100 * i;
        registerTask((Task *)&actors[i]);
    }
    at.x = 100 * (NATIVE_FIELD_BOXES - 1), at.y = 0;
    check("the last character blocks the way", FIELDSTG_isTileFree(&at), 0);
    check("their boxes", FIELDSTG_boxCount, NATIVE_FIELD_BOXES);

    printf(failed ? "%d failed\n" : "ok\n", (int)failed);
    fflush(0);
    _exit(failed != 0);
}

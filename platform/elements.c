/* extra_elements = 1: earth, light and nature, which the species mod only names (ui_digimon.c: a Digimon's element by its nameId), as
   elements of battle. A technique of one of them (TechData.element 9, 10 or 11: the species mod's 8, 9 and 10 plus one, as the game's
   own start at 2) is resisted by three values the game has no room for, worked out here each time a fighter's stats are (FIGHTSTG's
   stats.c, patched) and kept beside them:

     an enemy       its highest resistance of the game's seven to its own element, its lowest to one it is weak to, the middle one of
                    the seven to the others
     a partner      115, 60 or 100 at level 1, which grow by 7, 2 or 5 quarters a level up to 40 (the game's growths of 5, 1 and 3,
                    without their dice), plus its Digimon's 45, 60 or 100 (a Champion, an Ultimate, a Mega), 0 or 30, 40 or 60

   Who is weak to what is the wheel below, by the species' element, besides any weakness to them the species mod names (the
   shipped one names none). Nothing is saved, in the card or beside it: it all comes from the species and the level. Off, or
   without a species mod, nothing here is used and the game's numbers are its own (tools/test_elements.c,
   tools/test_elements_damage.c). */
#include "platform.h"
#include "../include/native.h"
#include "../include/native_dcb.h"

enum { EARTH = 9, LIGHT, NATURE, EXTRA = 3 }; /* TechData.element */
enum { L_FIRE = 1, L_WATER, L_ICE, L_WIND, L_THUNDER, L_MACHINE, L_DARK, L_EARTH, L_LIGHT, L_NATURE }; /* the species mod's */

int native_elements_active;

/* The wheel: the species' elements each of the three hits hard, a bit each */
static const unsigned WEAK_TO[EXTRA] = {
    1u << L_THUNDER | 1u << L_MACHINE, /* earth */
    1u << L_DARK,                      /* light */
    1u << L_WATER | 1u << L_EARTH,     /* nature */
};

/* The techniques that change element while it is on: this is the one table of them, and docs/simulador's ELEMENT_SWAP is its
   twin. A physical one that had no element gets less power, so that it hits the middling enemy of its stage as it did: power /
   (1 + 2 * element_power / resistance), as Terra Force was cut for its fire (native_dcb.h); the two that answer a hit (effect 10)
   deal by their effect's power, so that is what is cut. A magic one keeps its power: its element leaves it about as it was. */
#define DCB(row, slot) 0, NATIVE_DCB_##row, slot
static const NativeElementSwap SWAPS[] = {
    /* light */
    {NATIVE_SOLAR_LASER, 0, 0, LIGHT, 72, 0, 0}, /* BladeGarurumon's, machine without this */
    {68, 0, 0, LIGHT, 48, 0, 0},                 /* Hand of Fate, wind */
    {71, 0, 0, LIGHT, 48, 0, 0},                 /* Celestial Arrow, thunder */
    {80, 0, 0, LIGHT, 64, 0, 0},                 /* Gate of Destiny, magic; MagnaAngemon the enemy has it too */
    {85, 0, 0, LIGHT, 64, 190, 0},               /* Golden Ripper, 400 */
    {92, 0, 0, LIGHT, 64, 190, 0},               /* Seven Heavens, 400; BK Seraphimon has it too */
    {90, 0, 0, LIGHT, 64, 0, 45},                /* Final Purification, which answers with 96 */
    {102, 0, 0, LIGHT, 64, 240, 0},              /* Omega Blade, 500 */
    {91, 0, 0, LIGHT, 72, 0, 0},                 /* KongouKaimandara, magic */
    {DCB(SERAPHIMON, 0), LIGHT, 48, 0, 0},       /* Rising Halo, magic */
    {DCB(SERAPHIMON, 1), LIGHT, 48, 130, 0},     /* Divine Breaker, 240: its family stays */
    {DCB(SERAPHIMON, 2), LIGHT, 64, 0, 0},       /* Seventh Heaven, magic */
    {DCB(IMPERIALDRAMON, 1), LIGHT, 48, 160, 0}, /* Shining Blade, 300 */
    {DCB(OMNIMON, 2), LIGHT, 48, 290, 0},        /* Transcendent Sword, 540 */
    /* nature */
    {94, 0, 0, NATURE, 64, 160, 0},              /* Thorn Whipping, 340 */
    {70, 0, 0, NATURE, 48, 100, 0},              /* Spiking Strike, 200 */
    {99, 0, 0, NATURE, 64, 190, 0},              /* Dimension Scissors, 400 */
    {DCB(ROSEMON, 0), NATURE, 48, 140, 0},       /* Rose Spear, 260 */
    {DCB(ROSEMON, 2), NATURE, 48, 220, 0},       /* Thorn Whipping, 400 */
    {DCB(GRANKUWAGAMON, 2), NATURE, 48, 240, 0}, /* X-Scissor Claw, 440 */
    /* earth */
    {63, 0, 0, EARTH, 48, 0, 20},                /* Maul Attack, which answers with 40 */
    {61, 0, 0, EARTH, 48, 50, 0},                /* Lizard Dance, 100 */
    {55, 0, 0, EARTH, 32, 60, 0},                /* Bear Fist, 100 */
};

int native_elements_swaps(void) { return (int)(sizeof SWAPS / sizeof *SWAPS); }
const NativeElementSwap *native_elements_swap(int i) { return &SWAPS[i]; }

/* On with the option and a species mod that names some Digimon; once the mods are read (the game's main/game/digimon.c, patched) */
void native_elements_start(void) {
    int id, a, e, w, named = 0;

    for (id = 1; id < 256 && !named; id++) named = native_species(id, &a, &e, &w) && e != 0;
    native_elements_active = g_extra_elements && named;
    if (g_extra_elements && !named) native_log("extra_elements: off, no species mod names an element (data/mods/species)\n");
}

/* PROVISIONAL: the game's element whose look a hit of ELEMENT takes when its technique brings none of its own (the stage of an
   element's hits, the last enemy's entrance). This is the one place that says so: effects of their own are to come, as the dynamic
   impacts' were */
int native_elements_look(int element) {
    return element == EARTH ? 7 /* machine */ : element == LIGHT ? 6 /* thunder */ : element == NATURE ? 5 /* wind */ : element;
}

/* The game's element whose boost of the field weakens ELEMENT's techniques (FIGHTSTG_opposedElements ends at dark) */
int native_elements_opposed(int element) {
    return element == EARTH ? 5 /* wind */ : element == LIGHT ? 8 /* dark */ : element == NATURE ? 2 /* fire */ : 0;
}

/* --- the three resistances, by the stats they are a fighter's of --- */

static struct {
    const void *stats;
    int resist[EXTRA];
} s_kept[4], s_saved[4]; /* the game has two sets of stats, the user's and the target's */
static int s_next;

static void keep(const void *stats, const int *resist) {
    int i, at = -1;

    for (i = 0; i < 4; i++) {
        if (s_kept[i].stats == stats) at = i;
    }
    if (at < 0) at = s_next, s_next = (s_next + 1) % 4;
    s_kept[at].stats = stats;
    for (i = 0; i < EXTRA; i++) s_kept[at].resist[i] = resist[i] < 1 ? 1 : resist[i] > 9999 ? 9999 : resist[i]; /* the game's floor */
}

/* 0 its own element, 1 one it is weak to, 2 another: the species of NAME_ID against the K-th of the three */
static int stands(int name_id, int k) {
    int a, label, w;

    if (!native_species(name_id, &a, &label, &w)) return 2;
    if (label == L_EARTH + k) return 0;
    return (w >> (L_EARTH + k - 1) & 1) || (WEAK_TO[k] >> label & 1) ? 1 : 2; /* a weakness the mod names, or the wheel's */
}

/* An enemy's, from its species and the seven resistances of its row */
void native_elements_enemy(const void *stats, int name_id, const short *resist) {
    int sorted[7], out[EXTRA], i, j, k;

    for (i = 0; i < 7; i++) {
        for (j = i; j > 0 && sorted[j - 1] > resist[i]; j--) sorted[j] = sorted[j - 1];
        sorted[j] = resist[i];
    }
    for (k = 0; k < EXTRA; k++) {
        static const int PICK[3] = {6, 0, 3}; /* the highest, the lowest, the middle one */

        out[k] = sorted[PICK[stands(name_id, k)]];
    }
    keep(stats, out);
}

/* A partner's: NAME_ID's at LEVEL, plus those of the Digimon it has become (FORM_NAME_ID, 0 while it is itself; STAGE 1 a
   Champion, 2 an Ultimate, 3 a Mega) and MORE, what the Tamer's skill adds to every resistance */
void native_elements_partner(const void *stats, int name_id, int level, int form_name_id, int stage, int more) {
    static const int BASE[3] = {115, 60, 100}, QUARTERS[3] = {7, 2, 5}; /* its own, weak, another */
    static const int FORM[4][3] = {{0, 0, 0}, {45, 0, 30}, {60, 0, 40}, {100, 0, 60}};
    int out[EXTRA], k, s, levels = (level > 40 ? 40 : level < 1 ? 1 : level) - 1;

    for (k = 0; k < EXTRA; k++) {
        s = stands(name_id, k);
        out[k] = BASE[s] + QUARTERS[s] * levels / 4 + more;
        if (form_name_id != 0) out[k] += FORM[stage < 1 || stage > 3 ? 2 : stage][stands(form_name_id, k)];
    }
    keep(stats, out);
}

/* The stage (1 a Champion, 2 an Ultimate, 3 a Mega) of the Digimon of nameId NAME_ID at DIGIMON_DATA's ENTRY, a mod's being its
   template's: the game's 44 are in three runs but for Kabuterimon and Digitamamon; the three DNA forms are told by their names */
int native_elements_stage(int entry, int name_id) {
    if (name_id == 53 || name_id == 54) return name_id - 52; /* Agunimon a Champion, BladeGarurumon an Ultimate */
    if (name_id == 55) return 3;                             /* AncientGreymon */
    if (entry < 8 || entry > 51) return 0;
    return entry == 30 ? 1 : entry == 31 ? 2 : entry < 18 ? 1 : entry < 30 ? 2 : 3;
}

/* STATS's resistance to ELEMENT, one of the three; 100 for stats nobody worked them out for */
int native_elements_resist(const void *stats, int element) {
    int i;

    for (i = 0; i < 4; i++) {
        if (s_kept[i].stats == stats && element >= EARTH && element <= NATURE) return s_kept[i].resist[element - EARTH];
    }
    return 100;
}

/* The technique menu works both sides' stats out to show its numbers and puts the game's back (tech_menu.c, patched): these too,
   kept (RESTORE 0) and put back (1) */
void native_elements_hold(int restore) {
    int i;

    for (i = 0; i < 4; i++) {
        if (restore) s_kept[i] = s_saved[i];
        else s_saved[i] = s_kept[i];
    }
}

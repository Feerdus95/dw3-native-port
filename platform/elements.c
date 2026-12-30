/* extra_elements (rules = default_elements or rebalance_elements): earth, light and nature, which the species mod only names (ui_digimon.c: a Digimon's element by its nameId), as
   elements of battle. A technique of one of them (TechData.element 9, 10 or 11: the species mod's 8, 9 and 10 plus one, as the game's
   own start at 2) is resisted by three values the game has no room for, worked out here each time a fighter's stats are (FIGHTSTG's
   stats.c, patched) and kept beside them:

     an enemy       its highest resistance of the game's seven to its own element and the middle one of them to the others, neither
                    over twice what the middling enemy of its level has (93 up to level 20, 106 to 42, 112 to 56, 117 after: a boss
                    with 430 to everything would shrug them all off); its lowest to one it is weak to
     a partner      115, 60 or 100 at level 1, which grow by 7, 2 or 5 quarters a level up to 40 (the game's growths of 5, 1 and 3,
                    without their dice), plus its Digimon's 45, 60 or 100 (a Champion, an Ultimate, a Mega), 0 or 30, 40 or 60

   Who is weak to what is the wheel below, by the species' element, besides any weakness to them the species mod names (the
   shipped one names none). And as light hits dark hard, dark hits light: in battle a Digimon of light resists dark by its lowest
   of the seven (an enemy), or by no more than a rookie's own 60 and half a point a level up to 40, without what a Digimon of
   light it has become adds (a partner; the panels outside battle show the game's number still). Nothing is saved, in the card or beside it: it all comes from the species and the level. Off, or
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
   twin, where the numbers were weighed against the enemies of each stage. A physical one that had no element gains what its
   element adds, so the common ones lose some power for it and the signatures of 400 and less keep theirs; the two that answer a
   hit (effect 10) deal by their effect's power. A magic one keeps its power: its element leaves it about as it was. The last number
   is the impact: Card Battle's have none here, they play their own over the target, and -1 is not to look of its element at all. */
#define DCB(row, slot) 0, NATIVE_DCB_##row, slot
static const NativeElementSwap SWAPS[] = {
    /* light */
    {NATIVE_SOLAR_LASER, 0, 0, LIGHT, 72, 0, 0, 5}, /* BladeGarurumon's, machine without this */
    {68, 0, 0, LIGHT, 48, 0, 0, 4},              /* Hand of Fate, wind */
    {71, 0, 0, LIGHT, 48, 0, 0, 4},              /* Celestial Arrow, thunder */
    {80, 0, 0, LIGHT, 64, 0, 0, 5},              /* Gate of Destiny, magic; MagnaAngemon the enemy has it too */
    {85, 0, 0, LIGHT, 64, 0, 0, 4},              /* Golden Ripper */
    {92, 0, 0, LIGHT, 64, 0, 0, 5},              /* Seven Heavens; BK Seraphimon has it too */
    {90, 0, 0, LIGHT, 64, 0, 64, 4},             /* Final Purification, which answers with 96 */
    {102, 0, 0, LIGHT, 64, 450, 0, 4},           /* Omega Blade, 500 */
    {91, 0, 0, LIGHT, 72, 0, 0, 5},              /* KongouKaimandara, magic */
    {DCB(SERAPHIMON, 0), LIGHT, 48, 0, 0, 0},       /* Rising Halo, magic */
    {DCB(SERAPHIMON, 1), LIGHT, 48, 210, 0, 0},     /* Divine Breaker, 240: its family stays */
    {DCB(SERAPHIMON, 2), LIGHT, 64, 0, 0, 0},       /* Seventh Heaven, magic */
    {DCB(IMPERIALDRAMON, 1), LIGHT, 48, 210, 0, 0}, /* Shining Blade, 300 */
    {DCB(OMNIMON, 2), LIGHT, 48, 420, 0, 0},        /* Transcendent Sword, 540 */
    /* nature */
    {94, 0, 0, NATURE, 64, 0, 0, 5},             /* Thorn Whipping */
    {70, 0, 0, NATURE, 48, 180, 0, 4},           /* Spiking Strike, 200 */
    {99, 0, 0, NATURE, 64, 0, 0, 4},             /* Dimension Scissors */
    {DCB(ROSEMON, 0), NATURE, 48, 210, 0, 0},       /* Rose Spear, 260 */
    {DCB(ROSEMON, 2), NATURE, 48, 0, 0, 0},         /* Thorn Whipping */
    {DCB(GRANKUWAGAMON, 2), NATURE, 48, 420, 0, 0}, /* X-Scissor Claw, 440 */
    /* earth */
    {63, 0, 0, EARTH, 48, 0, 0, 4},              /* Maul Attack, which answers a hit */
    {61, 0, 0, EARTH, 48, 90, 0, -1},            /* Lizard Dance, 100: a sword's, as it looks (fx_slash) */
    {55, 0, 0, EARTH, 32, 80, 0, 5},             /* Bear Fist, 100 */
};

int native_elements_swaps(void) { return (int)(sizeof SWAPS / sizeof *SWAPS); }
const NativeElementSwap *native_elements_swap(int i) { return &SWAPS[i]; }

int native_elements_impact(int tech) {
    int i;

    for (i = 0; native_elements_active && tech != 0 && i < native_elements_swaps(); i++) {
        if (SWAPS[i].tech == tech) return SWAPS[i].impact;
    }
    return 0;
}

/* On with the option and a species mod that names some Digimon; once the mods are read (the game's main/game/digimon.c, patched) */
void native_elements_start(void) {
    int id, a, e, w, named = 0;

    for (id = 1; id < 256 && !named; id++) named = native_species(id, &a, &e, &w) && e != 0;
    native_elements_active = g_extra_elements && named;
    if (g_extra_elements && !named) native_log("rules: the elements are off, no species mod names an element (data/mods/species)\n");
}

/* The game's element whose look a hit of ELEMENT takes when its technique brings none of its own (the stage of an element's hits, the
   last enemy's entrance), and its impact without effect_recipes: with it they have their own (fxstates.h) */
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

/* Whether the species of NAME_ID is of light, which dark hits hard */
static int of_light(int name_id) {
    int a, label, w;

    return native_species(name_id, &a, &label, &w) && label == L_LIGHT;
}

/* An enemy's, from its species, its LEVEL and the seven resistances of its row. Returns what it resists dark by: its row's, or its
   lowest if it is of light */
int native_elements_enemy(const void *stats, int name_id, int level, const short *resist) {
    int sorted[7], out[EXTRA], i, j, k, s, most = 2 * (level <= 20 ? 93 : level <= 42 ? 106 : level <= 56 ? 112 : 117);

    for (i = 0; i < 7; i++) {
        for (j = i; j > 0 && sorted[j - 1] > resist[i]; j--) sorted[j] = sorted[j - 1];
        sorted[j] = resist[i];
    }
    for (k = 0; k < EXTRA; k++) {
        static const int PICK[3] = {6, 0, 3}; /* the highest, the lowest, the middle one */

        s = stands(name_id, k);
        out[k] = sorted[PICK[s]];
        if (s != 1 && out[k] > most) out[k] = most; /* a weakness is as low as it is */
    }
    keep(stats, out);
    return of_light(name_id) ? sorted[0] : resist[6];
}

/* What a partner of light loses of its resistance to dark in battle: what NAME_ID has of its own (TRAINED, the saved number) over
   60 and half a point a level up to 40, and what the Digimon of light it has become adds (FORM_NAME_ID, 0 while it is itself;
   FORM_DARK) */
int native_elements_dark(int name_id, int level, int trained, int form_name_id, int form_dark) {
    int most = 60 + ((level > 40 ? 40 : level < 1 ? 1 : level) - 1) / 2, cut = 0;

    if (of_light(name_id) && trained > most) cut = trained - most;
    if (form_name_id != 0 && form_dark > 0 && of_light(form_name_id)) cut += form_dark;
    return cut;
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

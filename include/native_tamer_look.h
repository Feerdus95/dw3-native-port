/* The TAMER screen's side of the skill tree (native_tamer_tree.h): where each skill is in its branch and how its ranks read. In the tree's
   order. tools/ui_tamer.py makes the themes' screens (field_tamer.json) out of the two files: run it after changing either. */
#ifndef NATIVE_TAMER_LOOK_H
#define NATIVE_TAMER_LOOK_H

#include "native_tamer_tree.h"

/* how a rank reads, by its value (rank * step): MORE "+4%", LESS "-4%", ADD "+4", PART "4%", X "x2" (one more than the rank), X2 "x2",
   D and D2 the digivolution EXP of a battle and its most, B "0 BIT", T0-T3 the port's own words (1 HP, 0 MP, No limit, Sure) */
enum { NTF_MORE, NTF_LESS, NTF_ADD, NTF_PART, NTF_X, NTF_X2, NTF_D, NTF_D2, NTF_B, NTF_T0, NTF_T1, NTF_T2, NTF_T3 };

/* the icons: the port's own by their place in the strip, the game's as minus their number */
enum {
    NTI_crit, NTI_heart, NTI_ember, NTI_skull, NTI_mp, NTI_cross, NTI_blast, NTI_quad, NTI_ward, NTI_venom, NTI_battery, NTI_first,
    NTI_exp, NTI_gym, NTI_target, NTI_recover, NTI_dv2, NTI_gymup, NTI_bench, NTI_catch, NTI_chest, NTI_boot, NTI_bag, NTI_steal,
    NTI_seek, NTI_alert, NTI_dice, NTI_quick, NTI_tag, NTI_coin, NTI_sell, NTI_bed, NTI_cycle, NTI_moon, NTI_boxes, NTI_gauge, NTI_glass,
    NTI_slow, NTI_tree, NTI_fish, NTI_net, NTI_rare, NTI_pond, NTI_hook, NTI_sonic,
    NTI_g37 = -37, NTI_g39 = -39, NTI_g38 = -38, NTI_g40 = -40, NTI_g41 = -41, NTI_g79 = -79, NTI_g92 = -92, NTI_g49 = -49, NTI_g99 = -99,
    NTI_g86 = -86, NTI_g95 = -95, NTI_g98 = -98, NTI_g50 = -50
};

/* id, its row (in quarters of a node's height), how it reads, its icon: gNN is the game's NN of the menu sprites, the rest one of
   frames/tamer_icons.png's (ui_tamer.py puts it together) */
#define NATIVE_TAMER_LOOK(L) \
    L(STRENGTH, 0, MORE, g37)       \
    L(SPIRIT, 4, MORE, g39)         \
    L(DEFENSE, 8, MORE, g38)        \
    L(WISDOM, 12, MORE, g40)        \
    L(CRITICAL, 2, MORE, crit)      \
    L(SPEED, 6, MORE, g41)          \
    L(VITALITY, 10, MORE, heart)    \
    L(OFFENSE, 2, MORE, g79)        \
    L(BULWARK, 10, MORE, g92)       \
    L(LAST_BREATH, 2, T0, ember)    \
    L(FINISHING, 10, MORE, skull)   \
    L(MP_SAVER, 2, LESS, mp)        \
    L(HEALING, 10, MORE, cross)     \
    L(BLAST, 2, MORE, blast)        \
    L(ELEMENTS, 6, ADD, quad)       \
    L(STATUSES, 10, ADD, ward)      \
    L(AFFINITY, 6, MORE, g49)       \
    L(INFLICT, 10, MORE, venom)     \
    L(RESERVE, 2, PART, battery)    \
    L(OPENING, 10, T1, first)       \
    L(EXP, 4, MORE, exp)            \
    L(TP, 8, ADD, gym)              \
    L(DV_EXP, 0, D, g99)            \
    L(GYM_ODDS, 8, MORE, target)    \
    L(RECOVERY, 12, PART, recover)  \
    L(DV_EXP_2, 0, D2, dv2)         \
    L(GYM_GAINS, 8, MORE, gymup)    \
    L(BENCH, 4, MORE, bench)        \
    L(MASTER, 2, PART, g86)         \
    L(CATCH_UP, 10, X2, catch)      \
    L(CHESTS, 2, MORE, chest)       \
    L(ESCAPE, 12, MORE, boot)       \
    L(DROPS, 0, MORE, bag)          \
    L(STEAL, 4, MORE, steal)        \
    L(ITEMS, 8, MORE, g95)          \
    L(SEEKER, 2, MORE, seek)        \
    L(ALERTNESS, 12, LESS, alert)   \
    L(SECOND_ROLL, 2, X2, dice)     \
    L(QUICK_HANDS, 12, X2, quick)   \
    L(SHOPS, 0, LESS, tag)          \
    L(BATTLE_BIT, 12, MORE, coin)   \
    L(SELLING, 0, MORE, sell)       \
    L(INN, 4, LESS, bed)            \
    L(CARD_PACKS, 8, LESS, g98)     \
    L(RESPEC, 0, LESS, cycle)       \
    L(STREAK, 12, MORE, g50)        \
    L(FREE_INN, 2, B, moon)         \
    L(WHOLESALE, 12, LESS, boxes)   \
    L(KEEN_EYE, 2, ADD, gauge)      \
    L(PATIENCE, 10, ADD, glass)     \
    L(STEADY_HAND, 2, LESS, slow)   \
    L(NOSE, 6, MORE, tree)          \
    L(LIVING_POND, 10, ADD, fish)   \
    L(WIDE_NET, 2, ADD, net)        \
    L(RARE_PACK, 8, X, rare)        \
    L(ENDLESS_POND, 2, T2, pond)    \
    L(PERFECT_CAST, 10, T3, hook)   \
    L(GO_FAST, 7, MORE, sonic)

static const struct {
    unsigned char row, reads;
    signed char icon;
} NATIVE_TAMER_LOOKS[NTS_COUNT] = {
#define NATIVE_TAMER_LOOK_ROW(id, row, reads, icon) [NTS_##id] = {row, NTF_##reads, NTI_##icon},
    NATIVE_TAMER_LOOK(NATIVE_TAMER_LOOK_ROW)
#undef NATIVE_TAMER_LOOK_ROW
};

/* where the port's own texts of the screen start (tools/packs_text): the names and descriptions in the tree's order, then the rest */
#define NTT_TAMER 305
#define NTT_NAME(skill) (306 + (skill))
#define NTT_HELP(skill) (364 + (skill))
enum {
    NTT_POINTS = 422, NTT_RANK, NTT_NOW, NTT_NEXT, NTT_COST, NTT_START, NTT_BADGE, NTT_IN_BRANCH, NTT_MAXED, NTT_OTHER, NTT_ONE,
    NTT_UPGRADE, NTT_RESPEC, NTT_BACK, NTT_SUMMARY, NTT_LV, NTT_NEXT_LEVEL, NTT_FROM_LEVELS, NTT_FROM_FEATS, NTT_SPENT, NTT_FREE,
    NTT_PRIZE, NTT_FEATS, NTT_ASK, NTT_ONE_POINT, NTT_N_POINTS, NTT_YES, NTT_NO, NTT_ASK_RESPEC, NTT_HAVE_BIT, NTT_FEW_BIT,
    NTT_NO_POINTS, NTT_RULE_1, NTT_RULE_2, NTT_BRANCH, NTT_WORDS = NTT_BRANCH + 6, NTT_FEAT = NTT_WORDS + 4, NTT_TITLE = NTT_FEAT + 15,
    NTT_TITLE_IS = NTT_TITLE + 7, NTT_RANKS, NTT_LEADER = NTT_RANKS + 4, NTT_SAY_LEVEL = NTT_LEADER + 4, NTT_SAY_RANK, NTT_SAY_PRIZE,
    NTT_MOVE, NTT_CHOOSE, NTT_ACCEPT, NTT_RESET, NTT_ASK_RESET, NTT_NEEDED
};
_Static_assert(NTT_NAME(NTS_COUNT) == NTT_HELP(0) && NTT_HELP(NTS_COUNT) == NTT_POINTS && NTT_SAY_PRIZE == 499, "packs_text's order");

#endif

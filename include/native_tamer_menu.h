/* TAMER, tamer_level's screen (native.h), a row of the field menu: the summary (the Tamer's level, points, badges and achievements) and a page
   for each branch of the skill tree (native_tamer_tree.h). Included by the patched menus/field_menu/item_list.c, after the journal, whose text
   helpers it takes. L1 and R1 turn the pages; the direction buttons go over the branch's nodes, or the achievements; cross spends points on
   the node, square takes the node's back for BIT (in the summary, all of them), both asked first. It draws nothing: the interface theme's "field_tamer" screen does, in the
   original's interface too (theme "classic") */
#include "native_tamer_look.h"

#define TAMER_FEATS 15

typedef struct TamerScreen {
    TASK_HEADER(TamerScreen);
    s32 ask; /* TAMER_ASK_* */
    s32 answer; /* 0 yes, 1 no */
} TamerScreen;
enum { TAMER_ASK_NONE, TAMER_ASK_LEARN, TAMER_ASK_RESPEC, TAMER_ASK_RESET, TAMER_SAY_FEW_BIT, TAMER_SAY_NO_POINTS, TAMER_SAY_NEEDED };
#define TAMER_ASKS(ask) ((ask) == TAMER_ASK_LEARN || (ask) == TAMER_ASK_RESPEC || (ask) == TAMER_ASK_RESET)

/* What square costs on the page: all the points, or the chosen node's */
static s32 tamerPrice(void);

/* where the player left it */
static s32 tamerPage;
static u8 tamerSel[NTB_COUNT];
static s32 tamerFirst; /* the achievements' list */

/* The number N in the game's text code */
static const u8 *tamerNumber(s32 n, u8 *out) {
    u8 *p = out + 11;

    *p = 0;
    do {
        *--p = 4 + n % 10;
    } while ((n /= 10) != 0);
    return p;
}

static const u8 *tamerRaw(s32 id) {
    TextTools tools;

    initTextTools(&tools);
    return (const u8 *)tools.getString(journalTexts(), id);
}

/* One of the port's own texts, with A and B in the place of its {1} and {2} */
static void tamerText(s32 id, const u8 *a, const u8 *b, char *out, s32 cap) {
    const u8 *sub[6] = {NULL, a, b};
    s32 len[6] = {0, 64, 64};

    native_ui_text_lines(tamerRaw(id), sub, len, out, cap);
}
#define TAMER_TEXT(id, out) tamerText(id, NULL, NULL, out, sizeof(out))

/* The raw text RAW with SUB in the place of its {1}, to go in another's */
static void tamerFill(const u8 *raw, const u8 *sub, u8 *out, s32 cap) {
    s32 n = 0;

    while (*raw != 0 && n < cap - 2) {
        if (raw[0] == 2 && raw[1] == 5) {
            for (raw += 3; *sub != 0 && n < cap - 1; sub++) {
                out[n++] = *sub;
            }
        } else {
            if (*raw < 3) { /* a code of two bytes */
                out[n++] = *raw++;
            }
            out[n++] = *raw++;
        }
    }
    out[n] = 0;
}

/* What RANK of a skill gives, as text */
static void tamerValue(s32 skill, s32 rank, char *out, s32 cap) {
    s32 value = rank * NATIVE_TAMER_SKILLS[skill].step;
    s32 reads = NATIVE_TAMER_LOOKS[skill].reads;

    switch (reads) {
    case NTF_MORE: __builtin_snprintf(out, cap, "+%d%%", value); break;
    case NTF_LESS: __builtin_snprintf(out, cap, "-%d%%", value); break;
    case NTF_ADD: __builtin_snprintf(out, cap, "+%d", value); break;
    case NTF_PART: __builtin_snprintf(out, cap, "%d%%", value); break;
    case NTF_X: __builtin_snprintf(out, cap, "x%d", value + 1); break;
    case NTF_X2: __builtin_snprintf(out, cap, "x2"); break;
    case NTF_D2: value += NATIVE_TAMER_SKILLS[NTS_DV_EXP].ranks; /* fallthrough: it goes on from the first's last */
    case NTF_D: __builtin_snprintf(out, cap, "%d/%d", 10 + 4 * value, 50 + 20 * value); break;
    case NTF_B: __builtin_snprintf(out, cap, "0 BIT"); break;
    default: tamerText(NTT_WORDS + reads - NTF_T0, NULL, NULL, out, cap); break;
    }
}

/* The node from FROM in a direction: the nearest tier that way and in it the nearest row, or its tier's next row; FROM when there is none */
static s32 tamerMove(s32 from, s32 dx, s32 dy) {
    const NativeTamerSkill *s = &NATIVE_TAMER_SKILLS[from];
    s32 best = from;
    s32 least = 0x7FFF;
    s32 i;

    for (i = 0; i < NTS_COUNT; i++) {
        s32 tiers = NATIVE_TAMER_SKILLS[i].tier - s->tier;
        s32 rows = NATIVE_TAMER_LOOKS[i].row - NATIVE_TAMER_LOOKS[from].row;
        s32 far = (dx != 0 ? tiers * dx * 64 : 0) + (rows < 0 ? -rows : rows);

        if (NATIVE_TAMER_SKILLS[i].branch == s->branch && (dx != 0 ? tiers * dx > 0 : tiers == 0 && rows * dy > 0) && far < least) {
            least = far;
            best = i;
        }
    }
    return best;
}

/* The next prize's level, 0 past the last */
static s32 tamerNextPrize(s32 level) {
    s32 i;

    for (i = 0; i < NATIVE_TAMER_PRIZES; i++) {
        if (NATIVE_TAMER_PRIZE_LEVEL[i] > level) {
            return NATIVE_TAMER_PRIZE_LEVEL[i];
        }
    }
    return 0;
}

static void pushTamerSummary(NativeUiTamer *t, s32 level, s32 spent) {
    s32 exp = native_tamer_exp();
    s32 from = level > 1 ? 3 * level * level * level : 0;
    s32 to = 3 * (level + 1) * (level + 1) * (level + 1);
    s32 feats = 0;
    s32 prizes = 0;
    s32 i;

    TAMER_TEXT(NTT_SUMMARY, t->page_name);
    TAMER_TEXT(NTT_RANKS + t->tiers - 1, t->rank_name);
    TAMER_TEXT(NTT_LV, t->level);
    __builtin_snprintf(t->level + (s32)__builtin_strlen(t->level), 6, " %d", level);
    TAMER_TEXT(NTT_NEXT_LEVEL, t->next_level_label);
    if (level < NATIVE_TAMER_LEVELS) {
        __builtin_snprintf(t->next_level, sizeof t->next_level, "%d", to - exp);
        t->progress = (s32)((float)(exp - from) * 1000 / (to - from));
    } else {
        __builtin_snprintf(t->next_level, sizeof t->next_level, "---");
        t->progress = 1000;
    }
    for (i = 0; i < TAMER_FEATS; i++) {
        s32 row = i - tamerFirst;
        s32 got = native_tamer_feat(i);

        feats += got;
        if (row >= 0 && row < NUT_FEATS) {
            t->feat_got[row] = got;
            if (got || i < 4) { /* the badges' are known from the start */
                TAMER_TEXT(NTT_FEAT + i, t->feat[row]);
            } else {
                __builtin_snprintf(t->feat[row], sizeof t->feat[row], "?????");
            }
        }
    }
    for (i = 0; i < 4; i++) {
        t->badges |= native_tamer_feat(i) << i;
        TAMER_TEXT(NTT_LEADER + i, t->badge[i]);
        TAMER_TEXT((i < 2 ? NTT_FROM_LEVELS : NTT_SPENT - 2) + i, t->count_label[i]);
    }
    t->count[0] = level, t->count[1] = feats, t->count[2] = spent, t->count[3] = t->points;
    TAMER_TEXT(NTT_FEATS, t->feats_label);
    __builtin_snprintf(t->feats, sizeof t->feats, "%d/%d", feats, TAMER_FEATS);
    t->feat_first = tamerFirst;
    if (tamerNextPrize(level) != 0) {
        TAMER_TEXT(NTT_PRIZE, t->prize_label);
        TAMER_TEXT(NTT_LV, t->prize);
        __builtin_snprintf(t->prize + (s32)__builtin_strlen(t->prize), 6, " %d", tamerNextPrize(level));
    }
    while (prizes < NATIVE_TAMER_PRIZES && level >= NATIVE_TAMER_PRIZE_LEVEL[prizes]) {
        prizes++;
    }
    if (prizes != 0) {
        tamerText(NTT_TITLE_IS, tamerRaw(NTT_TITLE + prizes - 1), NULL, t->help, sizeof t->help);
    } else {
        TAMER_TEXT(NTT_RULE_1, t->help);
    }
    i = (s32)__builtin_strlen(t->help);
    t->help[i] = '\n';
    tamerText(NTT_RULE_2, NULL, NULL, t->help + i + 1, sizeof t->help - i - 1);
}

static void tamerNeed(NativeUiTamer *t, s32 ok) {
    t->need_ok[t->nneeds++] = ok;
}

/* What the chosen skill asks for */
static void pushTamerNeeds(NativeUiTamer *t, s32 id, s32 inBranch) {
    const NativeTamerSkill *s = &NATIVE_TAMER_SKILLS[id];
    const u8 *ranks = native_tamer_ranks();
    s32 i;
    u8 n[12];

    if (s->tier > 1) {
        tamerText(NTT_BADGE, tamerRaw(NTT_LEADER + (s->tier == 2 ? 0 : s->tier - 1)), NULL, t->need[t->nneeds], sizeof t->need[0]);
        TAMER_TEXT(NTT_LEADER + (s->tier == 2 ? 0 : s->tier - 1), t->need_short[t->nneeds]);
        tamerNeed(t, s->tier <= t->tiers);
        for (i = 0; i < 2; i++) {
            tamerText(NTT_IN_BRANCH, tamerNumber(NATIVE_TAMER_NEED[s->tier - 1], n), NULL, i ? t->need_short[t->nneeds] : t->need[t->nneeds], sizeof t->need[0]);
        }
        tamerNeed(t, inBranch >= NATIVE_TAMER_NEED[s->tier - 1]);
    }
    if (s->need[1] != NTS_NONE && id != NTS_WIDE_NET) { /* either */
        char other[32];

        TAMER_TEXT(NTT_NAME(s->need[0]), t->need[t->nneeds]);
        TAMER_TEXT(NTT_NAME(s->need[1]), other);
        __builtin_snprintf(t->need_short[t->nneeds], sizeof t->need[0], "%s / %s %d", t->need[t->nneeds], other, s->rank[0]);
        __builtin_memcpy(t->need[t->nneeds], t->need_short[t->nneeds], sizeof t->need[0]);
        tamerNeed(t, native_tamer_needs_met(ranks, id));
    } else {
        for (i = 0; i < 2 && s->need[i] != NTS_NONE; i++) {
            char other[32];

            TAMER_TEXT(NTT_NAME(s->need[i]), other);
            __builtin_snprintf(t->need[t->nneeds], sizeof t->need[0], "%s %d", other, s->rank[i]);
            __builtin_memcpy(t->need_short[t->nneeds], t->need[t->nneeds], sizeof t->need[0]);
            tamerNeed(t, ranks[s->need[i]] >= s->rank[i]);
        }
    }
    if (s->tier == 4) {
        s32 other = native_tamer_other_taken(ranks, id);

        TAMER_TEXT(other ? NTT_OTHER : NTT_ONE, t->need[t->nneeds]);
        TAMER_TEXT(other ? NTT_OTHER : NTT_ONE, t->need_short[t->nneeds]);
        tamerNeed(t, !other);
    }
}

static void pushTamerBranch(NativeUiTamer *t, s32 branch, s32 id) {
    const NativeTamerSkill *s = &NATIVE_TAMER_SKILLS[id];
    const u8 *ranks = native_tamer_ranks();
    s32 inBranch = native_tamer_spent(ranks, branch);
    s32 all = -NATIVE_TAMER_COST[3]; /* one of the two last ones is never taken */
    s32 rank = ranks[id];
    s32 i;
    s32 k;

    TAMER_TEXT(NTT_BRANCH + branch, t->page_name);
    for (i = 0; i < 4; i++) {
        TAMER_TEXT(i == 0 ? NTT_START : NTT_LEADER + (i == 1 ? 0 : i), t->tier[i]);
    }
    for (i = 0; i < NTS_COUNT; i++) {
        const NativeTamerSkill *o = &NATIVE_TAMER_SKILLS[i];
        s32 open = o->tier <= t->tiers && inBranch >= NATIVE_TAMER_NEED[o->tier - 1] && !native_tamer_other_taken(ranks, i);

        if (o->branch != branch) {
            continue;
        }
        k = t->nnodes++;
        t->node_id[k] = i;
        all += o->ranks * NATIVE_TAMER_COST[o->tier - 1];
        if (i == id) {
            t->sel = k;
        }
        t->node_rank[k] = ranks[i];
        t->node_state[k] = ranks[i] >= o->ranks                ? NUT_FULL
                           : ranks[i] != 0                     ? NUT_LEARNT
                           : !open                             ? NUT_LOCKED
                           : !native_tamer_needs_met(ranks, i) ? NUT_NEEDED
                                                               : NUT_OPEN;
        t->node_lit[k][0] = o->need[0] != NTS_NONE && ranks[o->need[0]] >= o->rank[0];
        t->node_lit[k][1] = o->need[1] != NTS_NONE && ranks[o->need[1]] >= o->rank[1];
    }
    __builtin_snprintf(t->page_points, sizeof t->page_points, "%d/%d", inBranch, all);
    TAMER_TEXT(NTT_NAME(id), t->name);
    TAMER_TEXT(NTT_RANK, t->rank_label);
    __builtin_snprintf(t->rank, sizeof t->rank, "%d/%d", rank, s->ranks);
    TAMER_TEXT(NTT_NOW, t->now_label);
    TAMER_TEXT(NTT_NEXT, t->next_label);
    if (rank != 0) {
        tamerValue(id, rank, t->now, sizeof t->now);
    }
    if (rank < s->ranks) {
        tamerValue(id, rank + 1, t->next, sizeof t->next);
        TAMER_TEXT(NTT_COST, t->cost_label);
        t->cost = NATIVE_TAMER_COST[s->tier - 1];
        t->can_pay = t->points >= t->cost;
    } else {
        t->full = 1;
        TAMER_TEXT(NTT_MAXED, t->full_label);
    }
    if (rank == 0) {
        pushTamerNeeds(t, id, inBranch);
    }
    TAMER_TEXT(NTT_HELP(id), t->help);
    t->can_upgrade = native_tamer_check(id) == NTC_YES;
}

#define TAMER_UP_DOWN "\xEE\x80\xB9\xEE\x80\xBA" /* the font's arrows, as ui_game.c has its icons; left and right are B8 and B7 */

/* The foot's question or message, in the place of the skill's text */
static void pushTamerAsk(NativeUiTamer *t, s32 ask, s32 answer, s32 id) {
    s32 price = tamerPrice();
    s32 cost = NATIVE_TAMER_COST[NATIVE_TAMER_SKILLS[id].tier - 1];
    s32 n;
    u8 a[12];
    u8 b[12];
    u8 points[32];

    switch (ask) {
    case TAMER_ASK_LEARN:
        if (cost == 1) {
            tamerText(NTT_ASK, tamerRaw(NTT_ONE_POINT), tamerRaw(NTT_NAME(id)), t->help, sizeof t->help);
        } else {
            tamerFill(tamerRaw(NTT_N_POINTS), tamerNumber(cost, a), points, sizeof points);
            tamerText(NTT_ASK, points, tamerRaw(NTT_NAME(id)), t->help, sizeof t->help);
        }
        break;
    case TAMER_ASK_RESET: /* the skill's name takes the room of the BIT the player has */
        tamerText(NTT_ASK_RESET, tamerNumber(price, a), tamerRaw(NTT_NAME(id)), t->help, sizeof t->help);
        break;
    case TAMER_ASK_RESPEC:
        tamerText(NTT_ASK_RESPEC, tamerNumber(price, a), NULL, t->help, sizeof t->help);
        n = (s32)__builtin_strlen(t->help);
        t->help[n] = '\n';
        tamerText(NTT_HAVE_BIT, tamerNumber(GAME.money, a), NULL, t->help + n + 1, sizeof t->help - n - 1);
        break;
    case TAMER_SAY_FEW_BIT:
        tamerText(NTT_FEW_BIT, tamerNumber(price, a), tamerNumber(GAME.money, b), t->help, sizeof t->help);
        break;
    case TAMER_SAY_NO_POINTS:
        TAMER_TEXT(NTT_NO_POINTS, t->help);
        t->refuse = 1;
        break;
    case TAMER_SAY_NEEDED:
        TAMER_TEXT(NTT_NEEDED, t->help);
        break;
    }
    t->ask = TAMER_ASKS(ask);
    t->answer = answer;
    t->can_upgrade = 1;
    t->can_respec = 0;
    TAMER_TEXT(NTT_ACCEPT, t->hint_upgrade);
    __builtin_strcpy(t->arrows, t->ask ? TAMER_UP_DOWN : "");
    TAMER_TEXT(NTT_CHOOSE, t->hint_move);
    TAMER_TEXT(NTT_YES, t->yes);
    TAMER_TEXT(NTT_NO, t->no);
}

static s32 tamerPrice(void) {
    return tamerPage == 0 ? native_tamer_respec_price() : native_tamer_reset_price(tamerSel[tamerPage - 1]);
}

static void pushTamer(TamerScreen *screen) {
    static NativeUiTamer t;
    s32 level = native_tamer_level();
    s32 spent = native_tamer_spent(native_tamer_ranks(), -1);

    __builtin_memset(&t, 0, sizeof t);
    t.page = tamerPage;
    t.points = native_tamer_points() - spent;
    t.tiers = native_tamer_tiers(GAME.progress);
    t.sel = -1;
    t.can_respec = tamerPage == 0 ? spent != 0 : native_tamer_ranks()[tamerSel[tamerPage - 1]] != 0;
    TAMER_TEXT(NTT_TAMER, t.title);
    TAMER_TEXT(NTT_POINTS, t.points_label);
    TAMER_TEXT(NTT_UPGRADE, t.hint_upgrade);
    TAMER_TEXT(tamerPage == 0 ? NTT_RESPEC : NTT_RESET, t.hint_respec);
    TAMER_TEXT(NTT_BACK, t.hint_back);
    __builtin_strcpy(t.arrows, tamerPage == 0 ? TAMER_UP_DOWN : "\xEE\x80\xB8\xEE\x80\xB7" TAMER_UP_DOWN);
    TAMER_TEXT(NTT_MOVE, t.hint_move);
    if (tamerPage == 0) {
        pushTamerSummary(&t, level, spent);
    } else {
        pushTamerBranch(&t, tamerPage - 1, tamerSel[tamerPage - 1]);
    }
    if (screen->ask != TAMER_ASK_NONE) {
        pushTamerAsk(&t, screen->ask, screen->answer, tamerPage != 0 ? tamerSel[tamerPage - 1] : 0);
    }
    native_ui_tamer(&t);
    native_ui_field_hide_windows();
}

/* While it asks or says something */
static void answerTamer(TamerScreen *screen) {
    s32 ask = screen->ask;

    if (!TAMER_ASKS(ask)) {
        if (PAD_PRESSED(PAD_CROSS) || PAD_PRESSED(PAD_TRIANGLE)) {
            SOUND.playSound(SOUND_SELECT);
            screen->ask = TAMER_ASK_NONE;
        }
    } else if (PAD_PRESSED(PAD_UP) || PAD_PRESSED(PAD_DOWN)) {
        SOUND.playSound(SOUND_CURSOR);
        screen->answer ^= 1;
    } else if (PAD_PRESSED(PAD_TRIANGLE) || (PAD_PRESSED(PAD_CROSS) && screen->answer == 1)) {
        SOUND.playSound(SOUND_MENU_CANCEL);
        screen->ask = TAMER_ASK_NONE;
    } else if (PAD_PRESSED(PAD_CROSS)) {
        SOUND.playSound(SOUND_SELECT);
        screen->ask = TAMER_ASK_NONE;
        if (ask == TAMER_ASK_LEARN) {
            native_tamer_learn(tamerSel[tamerPage - 1]);
        } else if (ask == TAMER_ASK_RESET ? !native_tamer_reset(tamerSel[tamerPage - 1]) : !native_tamer_respec()) {
            screen->ask = TAMER_SAY_FEW_BIT;
        }
    }
}

/* The buttons on a page; 1 to close */
static s32 moveTamer(TamerScreen *screen) {
    s32 right = PAD_PRESSED(PAD_RIGHT) || PAD_REPEATED(PAD_RIGHT);
    s32 down = PAD_PRESSED(PAD_DOWN) || PAD_REPEATED(PAD_DOWN);
    s32 dx = right - (PAD_PRESSED(PAD_LEFT) || PAD_REPEATED(PAD_LEFT));
    s32 dy = dx != 0 ? 0 : down - (PAD_PRESSED(PAD_UP) || PAD_REPEATED(PAD_UP));
    s32 turn = PAD_PRESSED(PAD_R1) - PAD_PRESSED(PAD_L1);
    s32 can;

    if (PAD_PRESSED(PAD_TRIANGLE)) {
        SOUND.playSound(SOUND_MENU_CANCEL);
        return 1;
    }
    if (tamerPage == 0 && turn == 0) {
        turn = dx;
    }
    if (turn != 0) {
        SOUND.playSound(SOUND_MENU_MOVE);
        tamerPage = (tamerPage + turn + NTB_COUNT + 1) % (NTB_COUNT + 1);
        return 0;
    }
    if (PAD_PRESSED(PAD_SQUARE) && (tamerPage == 0 ? native_tamer_spent(native_tamer_ranks(), -1) : native_tamer_ranks()[tamerSel[tamerPage - 1]]) != 0) {
        SOUND.playSound(SOUND_SELECT);
        screen->ask = tamerPage != 0 && !native_tamer_removable(native_tamer_ranks(), tamerSel[tamerPage - 1]) ? TAMER_SAY_NEEDED
                      : GAME.money < tamerPrice()                                                              ? TAMER_SAY_FEW_BIT
                      : tamerPage != 0                                                                         ? TAMER_ASK_RESET
                                                                                                               : TAMER_ASK_RESPEC;
        screen->answer = 1;
    } else if (tamerPage == 0) {
        if (dy != 0 && tamerFirst + dy >= 0 && tamerFirst + dy <= TAMER_FEATS - NUT_FEATS) {
            SOUND.playSound(SOUND_CURSOR);
            tamerFirst += dy;
        }
    } else if (dx != 0 || dy != 0) {
        can = tamerMove(tamerSel[tamerPage - 1], dx, dy);
        if (can != tamerSel[tamerPage - 1]) {
            SOUND.playSound(SOUND_CURSOR);
            tamerSel[tamerPage - 1] = can;
        }
    } else if (PAD_PRESSED(PAD_CROSS)) {
        can = native_tamer_check(tamerSel[tamerPage - 1]);
        if (can == NTC_YES || can == NTC_POINTS) {
            SOUND.playSound(SOUND_SELECT);
            screen->ask = can == NTC_YES ? TAMER_ASK_LEARN : TAMER_SAY_NO_POINTS;
            screen->answer = 0;
        } else {
            SOUND.playSound(SOUND_MENU_CANCEL);
        }
    }
    return 0;
}

static void updateTamer(TamerScreen *screen, void *children) {
    switch (screen->state) {
    case TASK_INIT:
    default:
        screen->nextState(screen);
        break;
    case TASK_RUN:
        if (!native_ui_hides("field_tamer")) { /* a theme of someone's without it */
            screen->state = TASK_KILL;
            break;
        }
        if (screen->ask != TAMER_ASK_NONE) {
            answerTamer(screen);
        } else if (moveTamer(screen)) {
            screen->state = TASK_KILL;
            break;
        }
        pushTamer(screen);
        break;
    case TASK_DONE:
    case TASK_KILL:
        break;
    }
}

Task *STSTATUS_createTamer(FieldMenuScreen *menu, s32 extra) {
    s32 i;

    for (i = 0; i < NTS_COUNT; i++) { /* a branch not looked at yet starts at its first skill */
        if (NATIVE_TAMER_SKILLS[tamerSel[NATIVE_TAMER_SKILLS[i].branch]].branch != NATIVE_TAMER_SKILLS[i].branch) {
            tamerSel[NATIVE_TAMER_SKILLS[i].branch] = i;
        }
    }
    return (Task *)createTask(updateTamer, sizeof(TamerScreen), sizeof(void *));
}

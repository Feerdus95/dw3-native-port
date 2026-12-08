/* The battle HUD's species tags: attribute, element and weaknesses of a Digimon by the game's nameId (ui_digimon.h), in the
   game's language (the port's strings: 222-226 attributes, 227-236 elements, 237 "Weak",
   238-240 the match-up: advantage, even, disadvantage). */
#include <stdint.h>
#include <string.h>
#include "ui_digimon.h"
#include "../include/native_ui.h"

const void *native_packs_text(int language);

static void own_text(int language, int index, char *out, int cap) {
    const unsigned char *own = (const unsigned char *)native_packs_text(language);

    native_ui_text(own + ((const uint32_t *)own)[1 + index], out, cap);
}

void native_ui_species(NativeUiBattle *b, int side, int name_id, int language) {
    int i, e;

    b->tags[side] = b->weaks[side] = b->element_id[side] = b->attribute_id[side] = 0;
    b->attribute[side][0] = b->element[side][0] = b->weak[side][0] = 0;
    own_text(language, 237, b->weak_label, sizeof b->weak_label);
    b->species[side] = name_id > 0 && name_id < 256 ? name_id : 0; /* a byte in the game */
    if (name_id < 0 || name_id >= (int)(sizeof UI_DIGIMON / sizeof *UI_DIGIMON) || UI_DIGIMON[name_id].attribute == 0) return;
    b->tags[side] = 2;
    b->element_id[side] = UI_DIGIMON[name_id].element;
    b->attribute_id[side] = UI_DIGIMON[name_id].attribute;
    own_text(language, 221 + UI_DIGIMON[name_id].attribute, b->attribute[side], sizeof b->attribute[side]);
    own_text(language, 226 + UI_DIGIMON[name_id].element, b->element[side], sizeof b->element[side]);
    for (i = 0; i < 10; i++) {
        if (!(UI_DIGIMON[name_id].weak >> i & 1)) continue;
        e = (int)strlen(b->weak[side]);
        if (b->weaks[side]++ && e + 4 < (int)sizeof b->weak[side]) strcpy(b->weak[side] + e, " / "), e += 3;
        own_text(language, 227 + i, b->weak[side] + e, (int)sizeof b->weak[side] - e);
    }
}

static int known(int name_id) {
    return name_id >= 0 && name_id < (int)(sizeof UI_DIGIMON / sizeof *UI_DIGIMON) && UI_DIGIMON[name_id].attribute != 0;
}

/* The partner against the enemy, by the elements: it has the advantage when its element is one the enemy is weak to, the
   disadvantage the other way round; both or neither are even */
void native_ui_matchup(NativeUiBattle *b, int name_id, int foe_id, int language) {
    int good, bad;

    b->matchup = 0;
    b->matchup_label[0] = 0;
    if (!known(name_id) || !known(foe_id)) return;
    good = UI_DIGIMON[foe_id].weak >> (UI_DIGIMON[name_id].element - 1) & 1;
    bad = UI_DIGIMON[name_id].weak >> (UI_DIGIMON[foe_id].element - 1) & 1;
    b->matchup = good == bad ? 2 : good ? 1 : 3;
    own_text(language, 237 + b->matchup, b->matchup_label, sizeof b->matchup_label);
}

/* The battle HUD's species tags: attribute, element and weaknesses of a Digimon by the game's nameId (ui_digimon.h), in the
   game's language (the port's strings: 222-226 attributes, 227-236 elements, 237 "Weak",
   238-240 the match-up: advantage, even, disadvantage; 243-247 the Scan panel's labels). */
#include <stdint.h>
#include <string.h>
#include "ui_digimon.h"
#include "../include/native_ui.h"

const void *native_packs_text(int language);

static void own_text(int language, int index, char *out, int cap) {
    const unsigned char *own = (const unsigned char *)native_packs_text(language);

    native_ui_text(own + ((const uint32_t *)own)[1 + index], out, cap);
}

/* The one lookup of a Digimon's attribute and element by the game's nameId (UI_DIGIMON today; a data mod's table later): 0 unknown */
static int digimon_tags(int name_id, int *attribute, int *element) {
    *attribute = *element = 0;
    if (name_id < 0 || name_id >= (int)(sizeof UI_DIGIMON / sizeof *UI_DIGIMON) || UI_DIGIMON[name_id].attribute == 0) return 0;
    *attribute = UI_DIGIMON[name_id].attribute;
    *element = UI_DIGIMON[name_id].element;
    return 1;
}

void native_ui_species(NativeUiBattle *b, int side, int name_id, int language) {
    int i, e, attribute, element;

    b->tags[side] = b->weaks[side] = b->element_id[side] = b->attribute_id[side] = 0;
    b->attribute[side][0] = b->element[side][0] = b->weak[side][0] = 0;
    own_text(language, 237, b->weak_label, sizeof b->weak_label);
    b->species[side] = name_id > 0 && name_id < 256 ? name_id : 0; /* a byte in the game */
    if (!digimon_tags(name_id, &attribute, &element)) return;
    b->tags[side] = 2;
    b->element_id[side] = element;
    b->attribute_id[side] = attribute;
    own_text(language, 221 + attribute, b->attribute[side], sizeof b->attribute[side]);
    own_text(language, 226 + element, b->element[side], sizeof b->element[side]);
    for (i = 0; i < 10; i++) {
        if (!(UI_DIGIMON[name_id].weak >> i & 1)) continue;
        e = (int)strlen(b->weak[side]);
        if (b->weaks[side]++ && e + 4 < (int)sizeof b->weak[side]) strcpy(b->weak[side] + e, " / "), e += 3;
        own_text(language, 227 + i, b->weak[side] + e, (int)sizeof b->weak[side] - e);
    }
}

static int known(int name_id) {
    int attribute, element;

    return digimon_tags(name_id, &attribute, &element);
}

/* The Scan panel's tags and labels (243-247 the port's scan labels, 237 "Weak") */
void native_ui_scan_tags(NativeUiScan *s, int name_id, int language) {
    s->attribute[0] = s->element[0] = 0;
    if (digimon_tags(name_id, &s->attribute_id, &s->element_id)) {
        own_text(language, 221 + s->attribute_id, s->attribute, sizeof s->attribute);
        own_text(language, 226 + s->element_id, s->element, sizeof s->element);
    }
    own_text(language, 243, s->stats_label, sizeof s->stats_label);
    own_text(language, 244, s->elements_label, sizeof s->elements_label);
    own_text(language, 237, s->weak_label, sizeof s->weak_label);
    own_text(language, 245, s->resist_label, sizeof s->resist_label);
    own_text(language, 246, s->drop_label, sizeof s->drop_label);
    own_text(language, 247, s->back_label, sizeof s->back_label);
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

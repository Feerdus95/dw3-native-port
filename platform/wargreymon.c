/* What WarGreymon's Digital Card Battle attacks have of their own (the rest is every such Digimon's: dcb_attacks.c): Dramon Cutter,
   his first new technique, hits every -dramon as the dragons' family (patches: battle_mode/damage.c, rolls.c) */
#include <SDL3/SDL.h>
#include <stdlib.h>
#include "platform.h"
#include "../include/native.h"

/* Maildramon, Ebidramon, Devidramon, Shadramon and Machinedramon by nameId, the game's two of some: the dragons' family has the rest */
int native_wargreymon_dramon(int name_id) {
    static const uint8_t IDS[] = {98, 187, 130, 204, 144, 160, 163};
    size_t i;

    for (i = 0; i < sizeof IDS; i++) {
        if (IDS[i] == name_id) {
            return 1;
        }
    }
    return 0;
}

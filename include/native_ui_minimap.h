/* Native port: the field's minimap (minimap, encounter_sensor, cardmon_zone: the options menu). What the patched field (patches/src/field/field_mode/field.c)
   tells platform/ui_minimap.c, which draws the map for the interface themes (screens "field_minimap" and "field_minimap_full").
   Plain types only. Included by native.h. Places are the field's pixels. */
#ifndef NATIVE_UI_MINIMAP_H
#define NATIVE_UI_MINIMAP_H

#define NUI_MM_EXITS 32  /* a trigger's slot is 5 bits */
#define NUI_MM_PEOPLE 64 /* FieldChildren.npcs, NATIVE_FIELD_NPCS */
#define NUI_MM_STEPS 64  /* the ladders and ledges of a map */
#define NUI_MM_ZONE 128  /* the radius of Cardmon's zone: the Tree Boots' hint is at its nearest in it */

enum { NUI_MM_LADDER, NUI_MM_DROP };

typedef struct {
    int size;       /* 0 the corner's, 1 the whole map (L2 goes round: small, large, hidden) */
    int x, y, dir;  /* the player; 0 down, then clockwise: 2 left, 4 up, 6 right */
    int level;      /* the encounter sensor: 0 nothing to find here (or off), 1 far, 2 near, 3 at hand */
    int cardmon;    /* Cardmon is in a tree of this map (the player has the Tree Boots): somewhere in the zone round the place below */
    int cardmon_x, cardmon_y;
    char cardmon_pack[40]; /* the booster it gives here (the common one), by its number: "9b" */
    int nexits, npeople;
    struct {
        int x, y;
        int goal;   /* it leads to the story's next step (map_objective) */
    } exit[NUI_MM_EXITS];
    struct {
        int x, y;
    } person[NUI_MM_PEOPLE];
    int nsteps;
    struct {
        int x, y;   /* NUI_MM_LADDER: its foot; NUI_MM_DROP: the middle of a ledge's stretch */
        int h;      /* a ladder's height: its top is h above */
        int kind;   /* NUI_MM_LADDER or NUI_MM_DROP, a ledge to jump down from */
    } step[NUI_MM_STEPS];
    char name[48];  /* the place's, UTF-8 */
    char exit_label[24], person_label[24], goal_label[24], hide_label[24], climb_label[24], drop_label[24];
} NativeUiMinimap;

extern int g_minimap;          /* minimap = 1 (mods.c) */
extern int g_encounter_sensor; /* encounter_sensor = 0: the minimap without the pulse (mods.c) */

extern int g_cardmon_zone;     /* cardmon_zone = 0: the minimap without Cardmon's zone (mods.c) */

/* The middle of the zone for the tree at x, y: off the tree, so that it isn't given away, and always the same for it */
static inline void native_minimap_zone(int x, int y, int *zx, int *zy) {
    unsigned h = ((unsigned)x * 73856093u ^ (unsigned)y * 19349663u) * 2654435761u;

    *zx = x + (h >> 31 ? 1 : -1) * (int)(26 + (h >> 8 & 0x3F) * 5 / 8);
    *zy = y + (h >> 30 & 1 ? 1 : -1) * (int)(26 + (h >> 16 & 0x3F) * 5 / 8);
}

/* Every frame the player has the field */
void native_ui_minimap(const NativeUiMinimap *m);
/* A new field or floor: the ground, w x h bytes to fill, one for each 2 x 2 pixels (1: walkable); NULL without memory */
unsigned char *native_minimap_ground(int w, int h);
/* The Tree Boots' hint (level 0 far, 1 near, 2 close) of the tree searched at x, y, every frame of it: 1 when the minimap is
   up and shows it, and the game's own panel is left out */
int native_minimap_hint(int level, int x, int y);

#endif

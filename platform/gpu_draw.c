/* The GPU, in software: GP0 packets (what the game's primitives already are)
   rasterised into the 1024x512 16-bit VRAM, as the PSX GPU draws them; the
   same primitives go to the graphics card (gl.c), which draws what the
   screen shows, finer. Reference: the PSX GPU as documented in psx-spx
   (nocash). Here, the ordering tables; the rest is in the other gpu_*.c
   (gpu_int.h) */
#include "gpu_int.h"
#include "tween.h"

/* The copies from texture to texture (a DR_MOVE) of a table that isn't drawn: a face sends its eyes' only when they change
   (face.c), so one left out kept them shut or open until the next. Those onto the screen's buffers (the cursor's bar, x below
   320) are drawn again each tick */
static void copies_only(const uint32_t *p) {
    int guard = 0;

    while (p != NULL && guard++ < 1000000) {
        uint32_t tag = *p;

        if (tag >> 24 == 5 && p[1] == 0x01000000 && p[2] >> 24 == 0x80 && (p[4] & 1023) >= 320) {
            gfx_sync(0);
            gpu_packet(p + 1, 5);
        }
        if ((tag & 0xFFFFFF) == 0xFFFFFF) {
            break;
        }
        p = (const uint32_t *)(uintptr_t)(tag & 0xFFFFFF);
    }
}

/* The battle shadows of a table (GP0 1C) before anything else of it: the ground is the stage's, already drawn, so the fighters and
   the effects go over them (they come last in the table, and darkened an effect's flames). 1 if it has any */
static int shadows_first(const uint32_t *p) {
    int guard = 0, any = 0;

    while (p != NULL && guard++ < 1000000) {
        uint32_t tag = *p;

        if (tag >> 24 && p[1] >> 24 == 0x1C) {
            tween_packet(p + 1);
            gpu_packet(p + 1, tag >> 24);
            any = 1;
        }
        if ((tag & 0xFFFFFF) == 0xFFFFFF) {
            break;
        }
        p = (const uint32_t *)(uintptr_t)(tag & 0xFFFFFF);
    }
    if (any) {
        gfx_shadows_resolve();
    }
    return any;
}

/* Walks an ordering table: each tag is {next address: 24, words: 8}, then the words */
void DrawOTag(uint32_t *p) {
    int guard = 0, wide = gte_widescreen() && g_draw_layer == WIDE_MENUS_LAYER, k = 0, drawn = 0, shadows;

    if ((g_ff_speed > 1 && gte_redraws_all() && !native_next_real()) || native_ff_unbuilt()) {
        copies_only(p);
        return; /* fast forward: a frame no vsync will show isn't drawn */
    }
#ifdef DW3_TESTFIGHT
    {
        int testshots_no_hud(void);

        if (testshots_no_hud() && gte_in_battle() && g_draw_layer == WIDE_MENUS_LAYER) {
            return; /* DW3_TEST_HUD=0 (testshots.c) */
        }
    }
#endif
    perf_begin(PF_DRAW);
    gfx_sync(0);
    gfx_depth_clear();
    if (native_field_margin()) { /* the field on the 16:9 picture: all of it narrowed about the middle (the frame buffers start at x 0) */
        g_gpu_map.a = 160, g_gpu_map.s = 0.75f;
        g_gpu_map.field = 1;
    }
    if (wide) {
        gpu_wide_plan(p);
    }
    if (gte_widescreen() && g_draw_layer == WIDE_PARTNER_LAYER) {
        /* the partner's picture (fightstg/partner_view.c: x 0xD0-0x133, its
           middle 0x102), by its frame on the right edge: the GTE already
           drew its 3D 3/4 as wide about that middle, so it only moves, and
           its area narrows about the edge (the frame buffers start at x 0) */
        g_gpu_map.d = (320 - 0x102) * 0.25f;
        g_gpu_map.clip_a = 320, g_gpu_map.clip_s = 0.75f;
    }
    shadows = gte_in_battle() && g_draw_layer == 0x1004 ? -1 : 0; /* BATTLE_LAYER_MODELS: -1, its shadows not drawn yet */
    while (p != NULL && guard++ < 1000000) {
        uint32_t tag = *p;
        int n = tag >> 24;

        scene_entry(p);
        if (shadows < 0 && n && p[1] >> 24 != 0xE3) { /* after the table's own drawing area (SetDrawEnv), its first packet */
            shadows = shadows_first(p);
        }
        if (n && !(shadows && p[1] >> 24 == 0x1C)) {
            if (wide && gpu_wide_place(k)) {
                k++;
            }
            tween_packet(p + 1);
            gpu_packet(p + 1, n);
            drawn++;
        }
        if ((tag & 0xFFFFFF) == 0xFFFFFF) {
            break;
        }
        p = (uint32_t *)(uintptr_t)(tag & 0xFFFFFF);
    }
    f3d_flush(); /* field_model3d's last polygons (f3d.c) */
    scene_table_end();
    g_gpu_map.a = 0, g_gpu_map.s = 1, g_gpu_map.d = 0;
    g_gpu_map.clip_a = 0, g_gpu_map.clip_s = 1, g_gpu_map.field = 0;
    if (gte_in_battle() && g_draw_layer == 0x1002) { /* BATTLE_LAYER_STAGE: its depth, for the props (stagefx.c) */
        stagefx_stage_drawn(drawn);
        gfx_depth_save();
    }
    if (gte_in_battle() && g_draw_layer == 0x1004) { /* fightstg/types.h's BATTLE_LAYER_MODELS */
        perf_begin(PF_PROPS);
        gfx_depth_models();
        stagefx_draw(g_gpu.ox, g_gpu.oy, GPU_CLIP);
        perf_end(PF_PROPS);
    }
    gfx_drawn();
    perf_end(PF_DRAW);
}

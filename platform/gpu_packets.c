/* GP0 packets: split into commands, each to its handler (gpu_prims.c), and the drawing state they set */
#include "gpu_int.h"
#include "scene.h"

/* --- state --- */

void gpu_set_tpage(uint32_t w) {
    g_gpu.tx = (w & 15) * 64;
    g_gpu.ty = (w >> 4 & 1) * 256;
    g_gpu.semi = w >> 5 & 3;
    g_gpu.depth = w >> 7 & 3;
    if (g_gpu.depth == 3) {
        g_gpu.depth = 2;
    }
}

static void gp0_env(uint32_t w) {
    switch (w >> 24) {
    case 0xE1: gpu_set_tpage(w); g_gpu.dither = w >> 9 & 1; break;
    case 0xE2:
        g_gpu.tw_mask_x = (w & 31) * 8;
        g_gpu.tw_mask_y = (w >> 5 & 31) * 8;
        g_gpu.tw_off_x = (w >> 10 & 31) * 8;
        g_gpu.tw_off_y = (w >> 15 & 31) * 8;
        break;
    case 0xE3: g_gpu.x1 = w & 1023; g_gpu.y1 = w >> 10 & 511; break;
    case 0xE4: g_gpu.x2 = w & 1023; g_gpu.y2 = w >> 10 & 511; break;
    case 0xE5:
        g_gpu.ox = (int)(w << 21) >> 21;
        g_gpu.oy = (int)(w << 10) >> 21;
        break;
    case 0xE6: g_gpu.set_mask = w & 1; g_gpu.check_mask = w >> 1 & 1; break;
    }
}

/* Packet buffers only the card draws (gpu_soft_skip): the one-piece skinned
   meshes' (model_mesh.c), whose pixels nothing reads back. Out of the 1x
   VRAM, a face's texture copy (DR_MOVE) no longer has to rasterise thousands
   of their polygons first */
#define SOFT_SKIP_MAX 16
static const char *s_skip[SOFT_SKIP_MAX][2];
int g_gpu_soft_off;

void gpu_soft_skip(const void *lo, const void *hi, int on) {
    int i;

    for (i = 0; i < SOFT_SKIP_MAX; i++) {
        if (on ? s_skip[i][0] == NULL : s_skip[i][0] == lo) {
            s_skip[i][0] = on ? lo : NULL;
            s_skip[i][1] = on ? hi : NULL;
            return;
        }
    }
}

/* --- packets --- */

/* One GP0 packet of n words; returns how many it used */
void gpu_gp0(const uint32_t *p, int n) {
    uint32_t cmd = p[0] >> 24;
    int tagged = cmd >= 0x34 && cmd < 0x40 && (cmd & 0x34) == 0x34 && n >= 6 && (p[5] >> 16 & 0x8000);
    const uint16_t *hi_uv = NULL;
    int hi_slot = !tagged && cmd >= 0x20 && cmd < 0x40 && (cmd & 4) ? gpu_hires_find(p, &hi_uv) : -1;

    /* field_model3d's polygons wait to go together (f3d.c), and so do a hi-res skin's: anything else, the
       skin's own packets that have no hi-res texels included, ends the run */
    if (f3d_pending() && !tagged && hi_slot < 0) {
        f3d_flush();
    }
    if (g_gpu.x2 < g_gpu.x1 && cmd >= NATIVE_PRIM_TITLE && cmd < 0x80) {
        return; /* an empty drawing area (SetDrawEnv) */
    }

    if (cmd >= 0x20 && cmd < 0x40) {
        gpu_prim_polygon(p, hi_slot, hi_uv);
    } else if (cmd == NATIVE_PRIM_SCENE) {
        scene_run(p[0] & 0xFFFFFF, p[1]);
    } else if (cmd == NATIVE_PRIM_TILE) {
        gpu_prim_tile(p);
    } else if (cmd == NATIVE_PRIM_TITLE) {
        gpu_prim_title(p);
    } else if (cmd == 0x1C) {
        gpu_prim_shadow(p);
    } else if (cmd == 0x1B) {
        gpu_prim_postcard(p);
    } else if (cmd == 0x1A) {
        gpu_prim_rank(p);
    } else if (cmd == 0x1D) {
        gpu_prim_effect(p);
    } else if (cmd == NATIVE_PRIM_NUMBER) {
        gpu_prim_number(p);
    } else if (cmd == 0x1E) {
        gpu_prim_background(p);
    } else if (cmd >= 0x60 && cmd < 0x80) {
        gpu_prim_rect(p);
    } else if (cmd >= 0x40 && cmd < 0x60) {
        gpu_prim_line(p, n);
    } else if (cmd == 0x02) {
        gpu_prim_fill(p);
    } else if (cmd >= 0x80 && cmd < 0xA0) {
        gpu_prim_copy(p);
    } else if (cmd >= 0xE1 && cmd <= 0xE6) {
        gp0_env(p[0]);
    } else if (cmd > 0x02) {
        LOGC(LOG_GPU, "gpu: GP0 %02X not drawn", cmd);
    }
    /* 0x00 nop, 0x01 cache flush, 0x1F irq: nothing to do */
}

/* A packet of n words can hold several commands (DR_ENV, DR_MOVE): split them */
int gpu_cmd_words(const uint32_t *p) {
    uint32_t cmd = p[0] >> 24;

    if (cmd >= 0x20 && cmd < 0x40) {
        int nv = (cmd & 8) ? 4 : 3;
        return 1 + nv * (1 + ((cmd & 4) ? 1 : 0)) + ((cmd & 0x10) ? nv - 1 : 0);
    }
    if (cmd >= 0x60 && cmd < 0x80) return 2 + ((cmd & 4) ? 1 : 0) + (((cmd >> 3 & 3) == 0) ? 1 : 0);
    if (cmd == 0x02) return 3;
    if (cmd == NATIVE_PRIM_TITLE) return 3; /* the title's remastered picture (native.h) */
    if (cmd == 0x1C) return 4; /* a battle shadow's triangle (native.h) */
    if (cmd == NATIVE_PRIM_TILE) return 4; /* a field tile (native.h) */
    if (cmd == 0x1B) return 3; /* the journal's picture of a field (native.h) */
    if (cmd == 0x1A) return 3; /* a card's rank (native_cards.h) */
    if (cmd == NATIVE_PRIM_SCENE) return 2; /* the card's models (native.h) */
    if (cmd == NATIVE_PRIM_NUMBER) return 2; /* a battle's number (native.h) */
    if (cmd == 0x1D) return 2; /* an effect's own image (native.h) */
    if (cmd == 0x1E) return 3; /* a drawing area's background (gpu.c) */
    if (cmd >= 0x80 && cmd < 0xA0) return 4;
    return 1;
}

void gpu_packet(const uint32_t *p, int n) {
    int i;

    g_gpu_soft_off = 0;
    for (i = 0; i < SOFT_SKIP_MAX; i++) {
        if (s_skip[i][0] != NULL && (const char *)p >= s_skip[i][0] && (const char *)p < s_skip[i][1]) {
            g_gpu_soft_off = 1;
        }
    }
    while (n > 0) {
        uint32_t cmd = p[0] >> 24;
        int k = (cmd >= 0x40 && cmd < 0x60) ? n : gpu_cmd_words(p); /* lines take the rest */

        if (k > n) {
            k = n;
        }
        gpu_gp0(p, k);
        p += k;
        n -= k;
    }
}

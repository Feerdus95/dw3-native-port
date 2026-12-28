/* Widescreen battles' menus: which packets are one menu and where it goes on the 16:9 picture */
#include "gpu_int.h"

/* --- widescreen battles' menus --- */

#define WIDE_MAX 4096
#define WMIN(a, b) ((a) < (b) ? (a) : (b))
#define WMAX(a, b) ((a) > (b) ? (a) : (b))
static struct {
    int box[4]; /* x0, y0, x1, y1 on screen, from the drawing area's corner */
    int root;   /* its menu: union-find */
    float a, s;
} s_wide[WIDE_MAX];
static int s_wide_n;

static int wide_root(int i) {
    while (s_wide[i].root != i) {
        i = s_wide[i].root = s_wide[s_wide[i].root].root;
    }
    return i;
}

/* A packet's box on screen (its polygons and rectangles), 0 if it has none;
   *ox, *x1 and *y1 follow its offset and drawing area */
static int packet_box(const uint32_t *p, int n, int *ox, int *oy, int *x1, int *y1, int box[4]) {
    int found = 0;

    while (n > 0) {
        uint32_t cmd = p[0] >> 24;
        int k = (cmd >= 0x40 && cmd < 0x60) ? n : gpu_cmd_words(p), i, xs[4], ys[4], nv = 0;

        if (k > n) {
            k = n;
        }
        cmd = cmd == 0x1E ? 0x60 : cmd; /* a background: a TILE */
        if (cmd >= 0x20 && cmd < 0x40) {
            int gouraud = cmd & 0x10, tex = cmd & 4, w = 1;

            nv = (cmd & 8) ? 4 : 3;
            for (i = 0; i < nv; i++) {
                xs[i] = gpu_sx(p[w]) + *ox - *x1;
                ys[i] = gpu_sy(p[w]) + *oy - *y1;
                w += 1 + (tex ? 1 : 0) + (gouraud && i < nv - 1 ? 1 : 0);
            }
        } else if (cmd >= 0x60 && cmd < 0x80) {
            int size = cmd >> 3 & 3, wh = 2 + ((cmd & 4) ? 1 : 0);
            int w = size == 0 ? (int)(p[wh] & 0x3FF) : size == 1 ? 1 : size == 2 ? 8 : 16;
            int h = size == 0 ? (int)(p[wh] >> 16 & 0x1FF) : w;

            xs[0] = gpu_sx(p[1]) + *ox - *x1, ys[0] = gpu_sy(p[1]) + *oy - *y1;
            xs[1] = xs[0] + w, ys[1] = ys[0] + h;
            nv = 2;
        } else if (cmd >= 0x80 && cmd < 0xA0) { /* a copy within VRAM: where it goes (the cursor's bar) */
            xs[0] = (int)(p[2] & 1023) - *x1, ys[0] = (int)(p[2] >> 16 & 511) - *y1;
            xs[1] = xs[0] + (int)(p[3] & 0xFFFF), ys[1] = ys[0] + (int)(p[3] >> 16);
            nv = ys[0] >= 0 && ys[0] < 240 ? 2 : 0; /* the other buffer's copy goes with the first's */
        } else if (cmd == 0xE3) {
            *x1 = p[0] & 1023, *y1 = p[0] >> 10 & 511;
        } else if (cmd == 0xE5) {
            *ox = (int)(p[0] << 21) >> 21, *oy = (int)(p[0] << 10) >> 21;
        }
        for (i = 0; i < nv; i++) {
            if (!found) {
                box[0] = box[2] = xs[i], box[1] = box[3] = ys[i];
                found = 1;
            }
            box[0] = xs[i] < box[0] ? xs[i] : box[0];
            box[1] = ys[i] < box[1] ? ys[i] : box[1];
            box[2] = xs[i] > box[2] ? xs[i] : box[2];
            box[3] = ys[i] > box[3] ? ys[i] : box[3];
        }
        p += k;
        n -= k;
    }
    return found;
}

/* Each packet of the menus' table its place on the 16:9 picture: packets
   that touch are one menu; a menu on the left keeps its shape against the
   left edge, one on the right against the right edge; the HUD at the top,
   the partner's picture and what spans the screen (the messages) stay
   stretched with the picture */
void gpu_wide_plan(uint32_t *p) {
    int ox = g_gpu.ox, oy = g_gpu.oy, x1 = g_gpu.x1, y1 = g_gpu.y1, guard = 0, i, j, r;
    static int menu[WIDE_MAX][4];

    s_wide_n = 0;
    while (p != NULL && guard++ < 1000000 && s_wide_n < WIDE_MAX) {
        uint32_t tag = *p;
        int n = tag >> 24;

        if (n) {
            if (!packet_box(p + 1, n, &ox, &oy, &x1, &y1, s_wide[s_wide_n].box)) {
                s_wide[s_wide_n].box[0] = 1 << 20; /* none: touches nothing */
                s_wide[s_wide_n].box[2] = -(1 << 20);
            }
            s_wide[s_wide_n].root = s_wide_n;
            s_wide_n++;
        }
        if ((tag & 0xFFFFFF) == 0xFFFFFF) {
            break;
        }
        p = (uint32_t *)(uintptr_t)(tag & 0xFFFFFF);
    }
    /* ponytail: O(n^2) over the menus' packets, a few hundred a frame */
    for (i = 0; i < s_wide_n; i++) {
        for (j = i + 1; j < s_wide_n; j++) {
            int *a = s_wide[i].box, *b = s_wide[j].box;

            if (a[3] < 0x4A || b[3] < 0x4A) {
                continue; /* the HP panels at the top join no menu: a menu opening under them took them along */
            }
            if (a[0] <= b[2] + 2 && b[0] <= a[2] + 2 && a[1] <= b[3] + 2 && b[1] <= a[3] + 2) {
                s_wide[wide_root(i)].root = wide_root(j);
            }
        }
    }
    for (i = 0; i < s_wide_n; i++) {
        menu[i][0] = 1 << 20, menu[i][1] = 1 << 20, menu[i][2] = -(1 << 20), menu[i][3] = -(1 << 20);
    }
    for (i = 0; i < s_wide_n; i++) {
        int *b = s_wide[i].box;

        r = wide_root(i);
        if (b[0] <= b[2]) {
            menu[r][0] = WMIN(menu[r][0], b[0]), menu[r][1] = WMIN(menu[r][1], b[1]);
            menu[r][2] = WMAX(menu[r][2], b[2]), menu[r][3] = WMAX(menu[r][3], b[3]);
        }
    }
    /* each keeps its shape (3/4 across the 16:9 picture): a menu against
       the side its middle is on, as the HP panels at the top each by its
       own place (a gap opens between them), the partner's picture and its
       frame on the right with the gauge; the messages, across the screen,
       in its middle */
    for (i = 0; i < s_wide_n; i++) {
        int *m = menu[wide_root(i)], *b = s_wide[i].box;
        int hud = b[3] < 0x4A || m[3] < 0x4A;                             /* the HP panels, at the top */
        int wide = m[2] - m[0] > 200;                                      /* the messages */
        int mid = hud ? (b[0] + b[2]) / 2 : (m[0] + m[2]) / 2;

        if (m[0] > m[2] && !hud) {
            s_wide[i].a = 0, s_wide[i].s = 1;
        } else {
            s_wide[i].a = (float)(x1 + (wide && !hud ? 160 : mid < 160 ? 0 : 320)), s_wide[i].s = 0.75f;
        }
    }
}

/* Packet K of the table planned: the map its place; 0 when it has none (more packets than WIDE_MAX) */
int gpu_wide_place(int k) {
    if (k >= s_wide_n) {
        return 0;
    }
    g_gpu_map.a = s_wide[k].a, g_gpu_map.s = s_wide[k].s;
    return 1;
}

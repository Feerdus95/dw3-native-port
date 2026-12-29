/* The software GPU's queue: the primitives for the 1x VRAM, drawn when it is read */
#include "gpu_int.h"

/* --- the 1x VRAM, drawn when read ---
   What the primitives draw into g_vram is only read back when the game
   samples it as a texture, moves it (MoveImage), or a state is saved: most
   of a frame's drawing is covered by the next one's background first. So the
   primitives are queued with their drawing state and drawn into g_vram, in
   order, only when something reads where they draw; those an opaque fill or
   rectangle covers before that are dropped. The 64x64 blocks they write and
   read are kept as masks, so a check is O(1) unless it touches them. */
enum { SOFT_TRI, SOFT_RECT, SOFT_LINE, SOFT_COPY };
typedef struct {
    int kind;
    unsigned frame; /* the vsync it was queued in (soft_age) */
    unsigned seq;   /* its number, in the order queued (Early) */
    int box[4];     /* what it writes, inclusive, in the drawing area */
    int read[2][4]; /* the texture page and CLUT it reads; x1 > x2: none */
    DrawState g;
    union {
        struct { Vtx a, b, c; int flags, clut; } tri;
        struct { int x, y, w, h, col, textured, raw, semi, u0, v0, clut, soft; } rect;
        struct { int x0, y0, c0, x1, y1, c1, gouraud, semi; } line;
        struct { int sx, sy, dx, dy, w, h; } copy;
    } u;
} Soft;

#define SOFT_MAX 16384 /* about four frames; when full, drawn */
static Soft *s_soft;
static int s_nsoft;
static unsigned s_soft_frame; /* vsyncs, as soft_age counts them */
static unsigned s_soft_seq;   /* the last one queued */

/* Small writes done at once over what queued primitives sample (a face's parts, page to page, every six frames in some Digimon;
   an effect's texture rolled every tick): queued or waited for, that page's next use or the write itself would rasterise every
   polygon that sampled it before. Those get the pixels it replaced back while they are drawn, if they ever are */
#define EARLY_MAX 64
#define EARLY_PX 4096
typedef struct {
    unsigned seq; /* the primitives up to this one sample OLD */
    int x, y, w, h;
    uint16_t old[EARLY_PX];
} Early;
static Early *s_early;
static int s_nearly;

static void early_swap(Early *c) {
    int i, j;

    for (j = 0; j < c->h; j++) {
        for (i = 0; i < c->w; i++) {
            uint16_t *p = &g_vram[(c->y + j) * VRAM_W + c->x + i], t = *p;

            *p = c->old[j * c->w + i], c->old[j * c->w + i] = t;
        }
    }
}

static Cells s_soft_w, s_soft_r;

/* X, Y, W, H is about to be written at once: what it holds is kept for the queued primitives that sample it (Early), which
   soft_write would draw now, with all they lie over. 0: something queued draws there or there is no room: soft_write's way it is */
int soft_keep(int x, int y, int w, int h) {
    Early *c;
    int j;

    if (s_nsoft == 0 || (!gpu_meets(&s_soft_r, x, y, x + w - 1, y + h - 1) && !gpu_meets(&s_soft_w, x, y, x + w - 1, y + h - 1))) {
        return 1; /* nothing queued has to do with it */
    }
    if (gpu_meets(&s_soft_w, x, y, x + w - 1, y + h - 1) || w * h > EARLY_PX || s_nearly == EARLY_MAX || (s_early == NULL && (s_early = SDL_malloc(EARLY_MAX * sizeof *s_early)) == NULL)) {
        return 0;
    }
    c = &s_early[s_nearly++];
    c->seq = s_soft_seq, c->x = x, c->y = y, c->w = w, c->h = h;
    for (j = 0; j < h; j++) {
        SDL_memcpy(&c->old[j * w], &g_vram[(y + j) * VRAM_W + x], (size_t)w * 2);
    }
    return 1;
}

static void soft_mark(const Soft *e) {
    int k;

    gpu_mark(&s_soft_w, e->box[0], e->box[1], e->box[2], e->box[3]);
    for (k = 0; k < 2; k++) {
        if (e->read[k][0] <= e->read[k][2]) {
            gpu_mark(&s_soft_r, e->read[k][0], e->read[k][1], e->read[k][2], e->read[k][3]);
        }
    }
}

static void soft_masks(void) {
    int i;

    SDL_memset(&s_soft_w, 0, sizeof s_soft_w);
    SDL_memset(&s_soft_r, 0, sizeof s_soft_r);
    for (i = 0; i < s_nsoft; i++) {
        soft_mark(&s_soft[i]);
    }
    for (i = 0; i < s_nearly && (s_nsoft == 0 || (int)(s_soft[0].seq - s_early[i].seq) > 0); i++) {
    }
    if (i > 0) { /* nothing queued is from before them */
        s_nearly -= i;
        SDL_memmove(s_early, s_early + i, (size_t)s_nearly * sizeof *s_early);
    }
}

/* Why the queue is being drawn, for the meter's csv (perf_note) */
static const char *s_why = "?";
static int s_why_r[4];

void gpu_why(const char *what, int x, int y, int w, int h) {
    s_why = what, s_why_r[0] = x, s_why_r[1] = y, s_why_r[2] = w, s_why_r[3] = h;
}

static int rects_meet(const int *a, int x1, int y1, int x2, int y2) {
    return a[0] <= a[2] && a[0] <= x2 && a[2] >= x1 && a[1] <= y2 && a[3] >= y1;
}

/* One queued primitive into g_vram, with its drawing state (left in g_gpu) */
static void soft_run(const Soft *e) {
    uint64_t swapped = 0;
    int i;

    for (i = s_nearly - 1; i >= 0 && (int)(s_early[i].seq - e->seq) >= 0; i--) { /* the newest first, and back the other way */
        const Early *c = &s_early[i];

        if (rects_meet(e->read[0], c->x, c->y, c->x + c->w - 1, c->y + c->h - 1) || rects_meet(e->read[1], c->x, c->y, c->x + c->w - 1, c->y + c->h - 1)) {
            early_swap(&s_early[i]);
            swapped |= (uint64_t)1 << i;
        }
    }
    g_gpu = e->g;
    if (e->kind == SOFT_TRI) {
        gpu_triangle(e->u.tri.a, e->u.tri.b, e->u.tri.c, e->u.tri.flags, e->u.tri.clut);
    } else if (e->kind == SOFT_RECT) {
        gpu_rect_px(e->u.rect.x, e->u.rect.y, e->u.rect.w, e->u.rect.h, e->u.rect.col, e->u.rect.textured, e->u.rect.raw,
                e->u.rect.semi, e->u.rect.u0, e->u.rect.v0, e->u.rect.clut, e->u.rect.soft);
    } else if (e->kind == SOFT_LINE) {
        gpu_line_walk(e->u.line.x0, e->u.line.y0, e->u.line.c0, e->u.line.x1, e->u.line.y1, e->u.line.c1, e->u.line.gouraud,
                  e->u.line.semi, 1);
    } else {
        gpu_copy_px(e->u.copy.sx, e->u.copy.sy, e->u.copy.dx, e->u.copy.dy, e->u.copy.w, e->u.copy.h);
    }
    for (i = 0; i < s_nearly && swapped >> i != 0; i++) {
        if (swapped >> i & 1) {
            early_swap(&s_early[i]);
        }
    }
}

/* Everything queued, into g_vram */
void soft_all(void) {
    DrawState saved = g_gpu;
    int i;

    if (s_nsoft == 0) {
        return;
    }
    if (perf_on() && s_nsoft >= 64) {
        perf_note("soft: %d drawn for %s %d,%d %dx%d", s_nsoft, s_why, s_why_r[0], s_why_r[1], s_why_r[2], s_why_r[3]);
    }
    s_why = "?";
    perf_begin(PF_SOFT);
    for (i = 0; i < s_nsoft; i++) {
        soft_run(&s_soft[i]);
    }
    perf_gpu(PF_SOFT_N, s_nsoft);
    perf_end(PF_SOFT);
    g_gpu = saved;
    soft_discard();
}

/* A loaded state replaced g_vram: what was queued is gone with the old one */
void soft_discard(void) {
    s_nsoft = s_nearly = 0;
    SDL_memset(&s_soft_w, 0, sizeof s_soft_w);
    SDL_memset(&s_soft_r, 0, sizeof s_soft_r);
}

/* What soft_resolve is for: x1-y2 is about to be read; written from outside
   the queue (a fill, LoadImage, MoveImage); or covered by an opaque primitive
   queued next */
enum { RESOLVE_READ, RESOLVE_WRITE, RESOLVE_COVER };

/* Only what x1-y2 depends on: the queued primitives it needs drawn (a read:
   those drawing there; a write: those reading there or drawing partly
   there) and, back through the queue, all they depend on (earlier ones
   drawing where they read or draw) or that depend on them going first
   (earlier ones reading where they draw), are drawn now, in order; for a
   cover they are only kept. Then a write or cover drops the rest that draws
   only inside it. What is left stays queued, in order. One pass, backwards. */
static void soft_resolve(int x1, int y1, int x2, int y2, int mode) {
    static Cells uw, urw; /* where the needed ones draw; draw or read */
    static uint8_t *need;
    int i, k, n = 0, drawn = 0, dropped = 0;
    DrawState saved = g_gpu;

    if (need == NULL && (need = SDL_malloc(SOFT_MAX)) == NULL) {
        soft_all();
        return;
    }
    SDL_memset(&uw, 0, sizeof uw);
    SDL_memset(&urw, 0, sizeof urw);
    for (i = s_nsoft - 1; i >= 0; i--) {
        const Soft *e = &s_soft[i];
        const int *b = e->box;
        int inside = b[0] >= x1 && b[1] >= y1 && b[2] <= x2 && b[3] <= y2, over = rects_meet(b, x1, y1, x2, y2);
        int reads = rects_meet(e->read[0], x1, y1, x2, y2) || rects_meet(e->read[1], x1, y1, x2, y2);

        need[i] = mode == RESOLVE_READ ? over : reads || (mode == RESOLVE_WRITE && over && !inside);
        if (!need[i] && gpu_meets(&urw, b[0], b[1], b[2], b[3])) {
            need[i] = 1;
        }
        for (k = 0; k < 2 && !need[i]; k++) {
            need[i] = e->read[k][0] <= e->read[k][2] && gpu_meets(&uw, e->read[k][0], e->read[k][1], e->read[k][2], e->read[k][3]);
        }
        if (need[i]) {
            gpu_mark(&uw, b[0], b[1], b[2], b[3]);
            gpu_mark(&urw, b[0], b[1], b[2], b[3]);
            for (k = 0; k < 2; k++) {
                if (e->read[k][0] <= e->read[k][2]) {
                    gpu_mark(&urw, e->read[k][0], e->read[k][1], e->read[k][2], e->read[k][3]);
                }
            }
        }
    }
    if (mode != RESOLVE_COVER) {
        perf_begin(PF_SOFT);
        for (i = 0; i < s_nsoft; i++) {
            if (need[i]) {
                soft_run(&s_soft[i]);
                drawn++;
            }
        }
        perf_end(PF_SOFT);
        perf_gpu(PF_SOFT_N, drawn);
        g_gpu = saved;
    }
    for (i = 0; i < s_nsoft; i++) {
        const int *b = s_soft[i].box;
        int inside = b[0] >= x1 && b[1] >= y1 && b[2] <= x2 && b[3] <= y2;

        if (mode == RESOLVE_COVER ? need[i] || !inside : !need[i] && (mode == RESOLVE_READ || !inside)) {
            s_soft[n++] = s_soft[i];
        } else if (!need[i]) {
            dropped++;
        }
    }
    if (perf_on() && drawn >= 64) {
        perf_note("soft: %d drawn, %d dropped, %d left, for %s %d,%d-%d,%d", drawn, dropped, n,
                  mode == RESOLVE_READ ? "a read of" : mode == RESOLVE_WRITE ? "a write of" : "a cover of", x1, y1, x2, y2);
    }
    s_nsoft = n;
    soft_masks();
}

void soft_read(int x, int y, int w, int h) {
    if (w > 0 && h > 0 && s_nsoft > 0 && gpu_meets(&s_soft_w, x, y, x + w - 1, y + h - 1)) {
        soft_resolve(x, y, SDL_min(x + w, VRAM_W) - 1, SDL_min(y + h, VRAM_H) - 1, RESOLVE_READ);
    }
}

/* Something outside the queue (a fill, LoadImage, MoveImage) is about to write x, y, w, h */
void soft_write(int x, int y, int w, int h) {
    int x2 = SDL_min(x + w, VRAM_W) - 1, y2 = SDL_min(y + h, VRAM_H) - 1;

    if (w > 0 && h > 0 && s_nsoft > 0 && (gpu_meets(&s_soft_w, x, y, x2, y2) || gpu_meets(&s_soft_r, x, y, x2, y2))) {
        soft_resolve(x, y, x2, y2, RESOLVE_WRITE);
    }
}

static void soft_push(Soft *e, int opaque);

/* Queues E (its kind and arguments set) with the drawing state, writing x1-y2 (clipped here to the drawing area); OPAQUE: it covers that box */
static void soft_queue(Soft *e, int x1, int y1, int x2, int y2, int textured, int clut, int opaque) {
    int w = 64 << SDL_min(g_gpu.depth, 2);

    e->box[0] = SDL_max(x1, g_gpu.x1), e->box[1] = SDL_max(y1, g_gpu.y1);
    e->box[2] = SDL_min(x2, g_gpu.x2), e->box[3] = SDL_min(y2, g_gpu.y2);
    if (e->box[0] > e->box[2] || e->box[1] > e->box[3]) {
        return; /* nothing of it in the drawing area */
    }
    e->read[0][0] = e->read[1][0] = 1, e->read[0][2] = e->read[1][2] = 0;
    if (textured) {
        /* the page (wrapping past x 1023: all across) and the CLUT row */
        int cx = (clut & 0x3F) << 4, cy = clut >> 6 & 0x1FF, cw = g_gpu.depth == 0 ? 16 : 256;

        e->read[0][0] = g_gpu.tx + w > VRAM_W ? 0 : g_gpu.tx, e->read[0][1] = g_gpu.ty;
        e->read[0][2] = g_gpu.tx + w > VRAM_W ? VRAM_W - 1 : g_gpu.tx + w - 1, e->read[0][3] = SDL_min(g_gpu.ty + 255, VRAM_H - 1);
        if (g_gpu.depth < 2) {
            e->read[1][0] = cx + cw > VRAM_W ? 0 : cx, e->read[1][1] = cy;
            e->read[1][2] = cx + cw > VRAM_W ? VRAM_W - 1 : cx + cw - 1, e->read[1][3] = cy;
        }
    }
    soft_push(e, opaque);
}

/* Queues E, its box and reads set, with the drawing state; OPAQUE: it covers its box */
static void soft_push(Soft *e, int opaque) {
    /* a big cover only (a background): it walks the whole queue, so hundreds of small boxes (gym_roulette's) took
       most of a frame; skipped, the covered ones are only drawn for nothing */
    if (opaque && !g_gpu.check_mask && s_nsoft > 0 && (e->box[2] - e->box[0] + 1) * (e->box[3] - e->box[1] + 1) >= 64 * 64 && gpu_meets(&s_soft_w, e->box[0], e->box[1], e->box[2], e->box[3])) {
        soft_resolve(e->box[0], e->box[1], e->box[2], e->box[3], RESOLVE_COVER);
    }
    if (s_soft == NULL && (s_soft = SDL_malloc(SOFT_MAX * sizeof(Soft))) == NULL) {
        return;
    }
    if (s_nsoft == SOFT_MAX) {
        gpu_why("a full queue", 0, 0, 0, 0), soft_all();
    }
    e->g = g_gpu;
    e->frame = s_soft_frame;
    e->seq = ++s_soft_seq;
    s_soft[s_nsoft++] = *e;
    soft_mark(e);
}

/* At each vsync: what was queued three frames ago or before is drawn, the
   queue's oldest first. A scene that never covers its screen (the title,
   the loading screens, a fade) would otherwise pile up until something reads
   it or the queue is full, and draw it all in one frame; drawing the front
   of the queue in order is always right. A double-buffered screen is
   covered two frames on, so in a battle this draws nothing */
void soft_age(void) {
    DrawState saved = g_gpu;
    int i, n = 0;

    s_soft_frame++;
    while (n < s_nsoft && s_soft_frame - s_soft[n].frame > 3) {
        n++;
    }
    if (n == 0) {
        return;
    }
    perf_begin(PF_SOFT);
    for (i = 0; i < n; i++) {
        soft_run(&s_soft[i]);
    }
    perf_end(PF_SOFT);
    perf_gpu(PF_SOFT_N, n);
    g_gpu = saved;
    s_nsoft -= n;
    SDL_memmove(s_soft, s_soft + n, (size_t)s_nsoft * sizeof(Soft));
    soft_masks();
}

void gpu_soft_tri(Vtx a, Vtx b, Vtx c, int flags, int clut) {
    Soft e;

    e.kind = SOFT_TRI;
    e.u.tri.a = a, e.u.tri.b = b, e.u.tri.c = c, e.u.tri.flags = flags, e.u.tri.clut = clut;
    soft_queue(&e, SDL_min(SDL_min(a.x, b.x), c.x), SDL_min(SDL_min(a.y, b.y), c.y), SDL_max(SDL_max(a.x, b.x), c.x),
               SDL_max(SDL_max(a.y, b.y), c.y), flags & 2, clut, 0);
}

void gpu_soft_rect(int x, int y, int w, int h, int col, int textured, int raw, int semi, int u0, int v0, int clut, int soft) {
    Soft e;

    e.kind = SOFT_RECT;
    e.u.rect.x = x, e.u.rect.y = y, e.u.rect.w = w, e.u.rect.h = h, e.u.rect.col = col, e.u.rect.textured = textured;
    e.u.rect.raw = raw, e.u.rect.semi = semi, e.u.rect.u0 = u0, e.u.rect.v0 = v0, e.u.rect.clut = clut, e.u.rect.soft = soft;
    soft_queue(&e, x, y, x + w - 1, y + h - 1, textured, clut, !textured && !semi);
}

/* A copy within VRAM, done now where nothing queued depends on it, else queued */
void gpu_soft_copy(int sx0, int sy0, int dx, int dy, int w, int h) {
    int drawn = s_nsoft > 0 && (gpu_meets(&s_soft_w, sx0, sy0, sx0 + w - 1, sy0 + h - 1) || gpu_meets(&s_soft_w, dx, dy, dx + w - 1, dy + h - 1));

    /* the faces' parts (page to page, nothing drawn there): at once, with what they replace kept for the queue (Early);
       the cursor's bar (onto the screen the queue draws): queued after it */
    if (sx0 + w > VRAM_W || sy0 + h > VRAM_H || dx + w > VRAM_W || dy + h > VRAM_H) {
        gpu_why("a wrapping copy", dx, dy, w, h), soft_all(); /* wraps */
        gpu_copy_px(sx0, sy0, dx, dy, w, h);
    } else if (s_nsoft == 0 || (!drawn && !gpu_meets(&s_soft_r, dx, dy, dx + w - 1, dy + h - 1))) {
        gpu_copy_px(sx0, sy0, dx, dy, w, h);
    } else if (!drawn && soft_keep(dx, dy, w, h)) {
        gpu_copy_px(sx0, sy0, dx, dy, w, h);
    } else {
        Soft e;

        e.kind = SOFT_COPY;
        e.u.copy.sx = sx0, e.u.copy.sy = sy0, e.u.copy.dx = dx, e.u.copy.dy = dy, e.u.copy.w = w, e.u.copy.h = h;
        e.box[0] = dx, e.box[1] = dy, e.box[2] = dx + w - 1, e.box[3] = dy + h - 1;
        e.read[0][0] = sx0, e.read[0][1] = sy0, e.read[0][2] = sx0 + w - 1, e.read[0][3] = sy0 + h - 1;
        e.read[1][0] = 1, e.read[1][2] = 0;
        soft_push(&e, 0);
    }
}

/* The line for the 1x VRAM; the card's is the caller's */
void gpu_soft_line(int x0, int y0, int c0, int x1, int y1, int c1, int gouraud, int semi) {
    Soft e;

    e.kind = SOFT_LINE;
    e.u.line.x0 = x0, e.u.line.y0 = y0, e.u.line.c0 = c0, e.u.line.x1 = x1, e.u.line.y1 = y1, e.u.line.c1 = c1;
    e.u.line.gouraud = gouraud, e.u.line.semi = semi;
    soft_queue(&e, SDL_min(x0, x1), SDL_min(y0, y1), SDL_max(x0, x1), SDL_max(y0, y1), 0, 0, 0);
}

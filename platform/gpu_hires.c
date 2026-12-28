/* Hi-res skins' packets: which texels each one has */
#include "gpu_int.h"

/* Hi-res skins (DWSK v2). The game's own drawMesh emits and projects the polygons, so lighting, the draw offset,
   the fractions and GPU_CLIP stay the game's; only the texels are swapped for the skin's 16-bit table. A packet is
   known by its address: the game emits none for a polygon it culls, and the ordering table walks them by depth,
   in no order of the buffer's. One run per draw of a chunk (a chunk is drawn once per layer), as many as come;
   a run's entries are copied here, so the caller's arrays are free for its next draw */
struct HireRun {
    const uint32_t *lo, *hi;
    const uint16_t *tab;
    int first, n; /* its entries in Hire.ent */
};
static struct Hire {
    struct HireRun *run;
    uint16_t (*ent)[2]; /* a packet's byte offset from lo (ascending in a run), its first corner in tab */
    const uint32_t *lo, *hi; /* around all the runs */
    int n, cap, nent, entcap, used;
} s_hire[HIRES_SLOTS][2];

int gpu_hires_open(void) {
    int i;

    for (i = 0; i < HIRES_SLOTS; i++) {
        if (!s_hire[i][0].used) {
            s_hire[i][0].used = s_hire[i][1].used = 1;
            return i;
        }
    }
    return -1;
}

void gpu_hires_close(int slot) {
    int b;

    if (slot >= 0 && slot < HIRES_SLOTS) {
        for (b = 0; b < 2; b++) {
            SDL_free(s_hire[slot][b].run);
            SDL_free(s_hire[slot][b].ent);
        }
        SDL_memset(s_hire[slot], 0, sizeof s_hire[slot]);
    }
}

/* this display buffer starts a frame's packets: the runs are filled from the beginning again */
void gpu_hires_begin(int slot, int buf) {
    if (slot >= 0 && slot < HIRES_SLOTS && buf >= 0 && buf <= 1) {
        s_hire[slot][buf].n = s_hire[slot][buf].nent = 0;
    }
}

void gpu_hires_run(int slot, int buf, const void *lo, const void *hi, const uint16_t *tab,
                   const uint16_t *of, const uint16_t *base, int n) {
    struct Hire *h;
    struct HireRun *r;
    int i;

    if (slot < 0 || slot >= HIRES_SLOTS || buf < 0 || buf > 1 || tab == NULL || of == NULL ||
        base == NULL || lo >= hi || n <= 0) {
        return;
    }
    h = &s_hire[slot][buf];
    if (h->n == h->cap) { /* no memory: the run's polygons keep the page's texels */
        void *p = SDL_realloc(h->run, (size_t)(h->cap * 2 + 64) * sizeof *h->run);

        if (p == NULL) {
            return;
        }
        h->run = p, h->cap = h->cap * 2 + 64;
    }
    if (h->nent + n > h->entcap) {
        void *p = SDL_realloc(h->ent, (size_t)(h->nent + n) * 2 * sizeof *h->ent);

        if (p == NULL) {
            return;
        }
        h->ent = p, h->entcap = (h->nent + n) * 2;
    }
    r = &h->run[h->n];
    r->lo = lo, r->hi = hi, r->tab = tab, r->first = h->nent, r->n = n;
    for (i = 0; i < n; i++) {
        h->ent[h->nent][0] = of[i];
        h->ent[h->nent++][1] = base[i];
    }
    if (h->n == 0 || r->lo < h->lo) {
        h->lo = r->lo;
    }
    if (h->n == 0 || r->hi > h->hi) {
        h->hi = r->hi;
    }
    h->n++;
}

/* a packet's texels, a pair per corner, and its skin's slot; -1 for any other packet */
int gpu_hires_find(const uint32_t *p, const uint16_t **uv) {
    int s, b, i;

    for (s = 0; s < HIRES_SLOTS; s++) {
        for (b = 0; b < 2; b++) {
            const struct Hire *h = &s_hire[s][b];

            if (h->n == 0 || p < h->lo || p >= h->hi) {
                continue;
            }
            for (i = 0; i < h->n; i++) {
                const struct HireRun *r = &h->run[i];
                size_t off;
                int a, z;

                if (p < r->lo || p >= r->hi) {
                    continue;
                }
                off = (size_t)((const uint8_t *)p - (const uint8_t *)r->lo);
                for (a = r->first, z = r->first + r->n - 1; a <= z;) {
                    int m = (a + z) / 2;

                    if (h->ent[m][0] < off) {
                        a = m + 1;
                    } else if (h->ent[m][0] > off) {
                        z = m - 1;
                    } else {
                        *uv = r->tab + 2 * h->ent[m][1];
                        return s;
                    }
                }
                return -1;
            }
        }
    }
    return -1;
}

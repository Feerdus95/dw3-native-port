/* The heap (engine/system/heap.c), on the game's own code: blocks from the end with every size of leftover. tools/test_original_bugs.py
   heap builds and runs it: linked with a build's objects, it runs as a constructor, before the game's main, and leaves. */
#include "engine/game.h"

int printf(const char *fmt, ...);
int fflush(void *);
void _exit(int);

/* the list whole: each block linked both ways, none past the end */
static int whole(void) {
    MemBlock *b;

    for (b = HEAP.first; b->tag != MEM_END; b = b->next) {
        if (b->next <= b || b->next >= HEAP.end || b->next->prev != b) {
            return 0;
        }
    }
    return b == HEAP.end - 1;
}

__attribute__((constructor)) static void test(void) {
    s32 left, failed = 0;

    for (left = 0; left <= 64; left += 4) {
        void *low, *gap, *wall, *high;

        HEAP.init();
        low = tryAllocMem(256, MEM_MODE);
        gap = tryAllocMem(4096, MEM_MODE);
        wall = tryAllocMem(NATIVE_HEAP_SIZE - 16384, MEM_MODE);
        while (tryAllocMemHigh(16, MEM_MODE) != NULL) {} /* the only room is the gap's */
        HEAP.free(gap);
        high = tryAllocMemHigh(4096 - left, MEM_MODE);
        if (high == NULL || !whole()) {
            printf("FAIL %d bytes left: %s\n", (int)left, high == NULL ? "no block" : "the list is broken");
            failed++;
            continue;
        }
        HEAP.fill(high, -1, 4096 - left); /* its bytes are its own */
        HEAP.free(high);
        if (!whole() || tryAllocMem(4096, MEM_MODE) != gap) {
            printf("FAIL %d bytes left: freed, the gap isn't whole again\n", (int)left);
            failed++;
        }
        (void)low, (void)wall;
    }
    printf("test_heap: %s\n", failed ? "FAILED" : "ok");
    fflush(NULL);
    _exit(failed != 0);
}

/* RETRAD's menu layout table (platform/layout.c): what a line takes and what it skips. Run by tools/run_tests.py */
#include <assert.h>
#include <stdio.h>
#include <SDL3/SDL.h>
#include "../include/native.h"

int lay_parse(const char *text);
static int s_retrad = 1;
int native_retrad(void) { return s_retrad; }
const char *data_dir(void) { return "."; }

int main(void) {
    int x = 1, y = 2;
    FILE *f;

    assert(lay_parse("a 10 20\nb 3 4 125 # panel\n# x 1 2\nbad line\n\nc 5\nd -8 9") == 3);
    SDL_CreateDirectory("retrad");
    f = fopen("retrad/layout.txt", "wb");
    fputs("a 10 20\nb 3 4 125 # panel\nd -8 9\n", f);
    fclose(f);
    assert(native_lay("a", &x, &y) && x == 10 && y == 20);
    assert(native_lay("d", &x, &y) && x == -8 && y == 9);
    assert(!native_lay("c", &x, &y) && x == -8);
    assert(native_lay_w("b", 100) == 125 && native_lay_w("a", 100) == 100);
    s_retrad = 0; /* the base game and the other languages never see it */
    assert(!native_lay("a", &x, &y) && native_lay_w("b", 100) == 100);
    puts("layout: ok");
    return 0;
}

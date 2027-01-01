/* A file kept whole in memory (platform/files.c, native_file_keep): the same bytes as from the disk, done at once after its
   first read, and from the disk again once the files change. Run from a scratch folder:
   tools/run_tests.py filekeep (it includes files.c, with stubs for the mods and DirectStorage) */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"

int g_log, g_perf = 1;
static int s_reads; /* the reads that went to the disk: perf_read has a row of each */
static char s_mode[16];
void perf_read(int fid, int sectors, const char *mode, double open_ms, double read_ms, double done_ms) {
    s_reads++, SDL_strlcpy(s_mode, mode, sizeof s_mode);
}
const char *data_dir(void) { return "kdata"; }
const uint8_t *made_file(int fid, long *size) { return NULL; }
const char *custom_model_path(int fid, char *path, size_t size) { return NULL; }
int native_dcb_model(int fid) { return 0; }
int native_launch_archives_ready(void) { return 0; }
int native_launch_archive_listed(int fid) { return 0; }
int native_launch_archive_matches(int archive) { return 0; }
int native_bladegarurumon_launch_ready(void) { return 0; }
int disk_seeks(const char *dir) { return 0; }
int ds_ready(int buffered) { return 0; }
int ds_start(const char *path, long long offset, unsigned bytes, void *dst) { return 0; }
int ds_wait(void) { return 0; }
void model_pics_want(int fid) { (void)fid; }

#include "files.c"

#define BYTES (3 * SECTOR + 700) /* its last sector is cut short */
static uint8_t s_want[6 * SECTOR];

static void write_file(int fid, int seed) {
    char path[64];
    FILE *f;
    int i;

    memset(s_want, 0, sizeof s_want);
    for (i = 0; i < BYTES; i++) {
        s_want[i] = (uint8_t)(i * 7 + i / SECTOR + seed);
    }
    SDL_snprintf(path, sizeof path, "kdata/files/%04d.bin", fid);
    f = fopen(path, "wb");
    assert(f != NULL && fwrite(s_want, 1, BYTES, f) == BYTES);
    fclose(f);
}

static void check(int fid, int sector, int count) {
    static uint8_t got[6 * SECTOR];

    memset(got, 0xAA, sizeof got);
    native_read_start(fid, sector, count, got);
    native_read_wait();
    assert(memcmp(got, s_want + sector * SECTOR, (size_t)count * SECTOR) == 0);
    assert(count == 6 || got[count * SECTOR] == 0xAA); /* nothing past what was asked */
}

int main(void) {
    uint8_t one[SECTOR];

    SDL_CreateDirectory("kdata/files");
    write_file(6, 90), write_file(5, 1);
    check(5, 0, 1);
    check(5, 1, 2);
    assert(s_reads == 2 && strcmp(s_mode, "async") == 0);

    native_file_keep(5);
    check(5, 1, 1); /* not the first sector: any read brings it all */
    assert(s_reads == 3 && strcmp(s_mode, "whole") == 0);
    native_read_start(5, 2, 1, one);
    assert(native_read_done() && memcmp(one, s_want + 2 * SECTOR, SECTOR) == 0); /* no waiting */
    check(5, 0, 1), check(5, 3, 1), check(5, 2, 4), check(5, 5, 1), check(5, 0, 6); /* the cut sector and past the end: zeroes */
    native_file_keep(5); /* kept already */
    check(5, 1, 3);
    assert(s_reads == 3);

    write_file(5, 50); /* a mod's switched on: from the disk again */
    native_files_changed();
    check(5, 0, 4);
    assert(s_reads == 4 && strcmp(s_mode, "async") == 0);

    native_file_keep(5);
    native_read_start(5, 0, 1, one); /* let go while it is being read */
    native_file_keep(6);
    assert(memcmp(one, s_want, SECTOR) == 0);
    write_file(6, 90);
    check(6, 0, 1), check(6, 1, 3);
    assert(s_reads == 6 && s_keep.fid == 6);

    native_file_keep(9); /* there is no such file: zeroes, as without it */
    memset(s_want, 0, sizeof s_want);
    check(9, 0, 1), check(9, 1, 1);
    puts("filekeep ok");
    return 0;
}

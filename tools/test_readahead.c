/* The game's small files read ahead on a hard disk (platform/readahead.c): only the .bin ones up to SMALL, a folder that isn't there
   is none, and the disk's answer holds. Run from a scratch folder: tools/run_tests.py readahead */
#include <assert.h>
#include "readahead.c"

static void make(const char *path, int size) {
    FILE *f = fopen(path, "wb");

    assert(f != NULL);
    fseek(f, size - 1, SEEK_SET), fputc(1, f), fclose(f);
}

int main(void) {
    static char buf[SMALL];
    long long bytes = 0;
    int seeks = disk_seeks(".");

    CreateDirectoryA("rdata", NULL), CreateDirectoryA("rdata/files", NULL);
    make("rdata/files/0001.bin", 3000), make("rdata/files/0002.bin", SMALL), make("rdata/files/0003.bin", SMALL + 1), make("rdata/files/note.txt", 10);
    assert(read_folder("rdata/files", buf, &bytes) == 2 && bytes == 3000 + SMALL && buf[SMALL - 1] == 1);
    assert(read_folder("rdata/none", buf, &bytes) == 0 && bytes == 3000 + SMALL);
    assert((seeks == 0 || seeks == 1) && disk_seeks("no such folder") == seeks);
    printf("readahead ok (this disk %s)\n", seeks ? "seeks" : "doesn't seek");
    return 0;
}

/* The game's own tables, put back from the player's files: the build zeroed
   them in the exe and listed where each comes from in <exe>.fill
   (tools/asset_scan.py). Runs first thing, before anything reads or writes
   the game's variables. Separate from platform.h: windows.h has its own RECT. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

void native_log(const char *fmt, ...);

int native_fill(const char *data) {
    char path[MAX_PATH + 8], src[64], open[64] = "", file[1100];
    unsigned long want, rva, off, count, crc = 0, len;
    uint8_t *base = (uint8_t *)GetModuleHandleA(NULL);
    FILE *fill, *f = NULL;
    int ok = 1;

    GetModuleFileNameA(NULL, path, MAX_PATH);
    strcpy(strrchr(path, '.'), ".fill");
    fill = fopen(path, "r");
    if (fill == NULL || fscanf(fill, "crc %lx %lu", &want, &count) != 2) {
        native_log("no %s: it comes with the exe", path);
        return 0;
    }
    while (ok && fscanf(fill, "%lx %lu %63s %lu", &rva, &len, src, &off) == 4) {
        DWORD old;

        if (strcmp(src, open) != 0) {
            if (f != NULL) {
                fclose(f);
            }
            snprintf(file, sizeof file, "%s/%s", data, src);
            f = fopen(file, "rb");
            strcpy(open, src);
        }
        VirtualProtect(base + rva, len, PAGE_READWRITE, &old);
        ok = f != NULL && fseek(f, (long)off, SEEK_SET) == 0 && fread(base + rva, 1, len, f) == len;
        VirtualProtect(base + rva, len, old, &old);
        crc = SDL_crc32((Uint32)crc, base + rva, len);
        count--;
    }
    if (f != NULL) {
        fclose(f);
    }
    fclose(fill);
    if (!ok || count != 0 || crc != want) {
        native_log("the game's tables from %s don't match (%s): extract the disc again", data, ok ? "checksum" : src);
        return 0;
    }
    return 1;
}

/* A checksum of the exe's code, for what only this exe can read back (state.c) */
uint32_t native_code_crc(void) {
    static uint32_t s_crc;
    const uint8_t *base = (const uint8_t *)GetModuleHandleA(NULL);
    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)(base + ((const IMAGE_DOS_HEADER *)base)->e_lfanew);
    const IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);

    for (int i = 0; s_crc == 0 && i < nt->FileHeader.NumberOfSections; i++) {
        if (memcmp(s[i].Name, ".text", 6) == 0) {
            s_crc = SDL_crc32(0, base + s[i].VirtualAddress, s[i].Misc.VirtualSize);
        }
    }
    return s_crc;
}

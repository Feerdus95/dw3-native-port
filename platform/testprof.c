/* build.py --testfight: a sampling profile of the game's thread, for a test battle run by itself (tools/testprofile.py).
     DW3_TEST_PROF=FILE    the samples go to FILE: 32-bit words, a sample a row of ROW: the time (ms), the vsync,
                           the frames of its stack, then the stack's addresses from the innermost, as offsets into the exe
                           (outside the exe: 1, the address' two halves, then the stack's words that point into the exe);
                           and FILE.dll names the DLLs of those addresses
     DW3_TEST_PROF_AFTER=N nothing is taken in the first N ms (10000): the game's start and the battle's
     DW3_TEST_PROF_N=N     samples taken, 2000 a second (40000); the file is written after the last
     DW3_TEST_SPEED=N      fast forward, N of the game's ticks a frame shown
   The thread is stopped a moment every half millisecond and its stack walked with the exe's own unwind tables, read here without
   the loader (which may hold its lock in the stopped thread). Outside the exe (a DLL's code) the stack's words that point into the
   exe stand for its callers. */
#ifdef DW3_TESTFIGHT
#include <SDL3/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

void native_log(const char *fmt, ...);
int VSync(int mode); /* etc.c */

#ifdef _WIN64 /* the walk reads x64's unwind tables */
#define ROW 28
#define DEPTH (ROW - 3)
#define SAMPLES 400000

static uint32_t (*s_rows)[ROW];
static volatile LONG s_count;
static HANDLE s_game;
static const char *s_path;
static const BYTE *s_base;
static const RUNTIME_FUNCTION *s_funcs;
static DWORD s_func_count, s_after, s_limit;
static uintptr_t s_lo, s_hi;

static const RUNTIME_FUNCTION *function_at(DWORD rva) {
    DWORD lo = 0, hi = s_func_count;

    while (lo < hi) {
        DWORD mid = (lo + hi) / 2;

        if (rva < s_funcs[mid].BeginAddress) {
            hi = mid;
        } else if (rva >= s_funcs[mid].EndAddress) {
            lo = mid + 1;
        } else {
            return &s_funcs[mid];
        }
    }
    return NULL;
}

static void sample(uint32_t *row) {
    CONTEXT c;
    int n = 0;

    if (SuspendThread(s_game) == (DWORD)-1) {
        return;
    }
    memset(&c, 0, sizeof c);
    c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
    if (GetThreadContext(s_game, &c)) {
        row[0] = (uint32_t)SDL_GetTicks(), row[1] = (uint32_t)VSync(-1);
        if (c.Rip < s_lo || c.Rip >= s_hi) { /* a DLL's: the words of the stack that point into the exe */
            const uintptr_t *p = (const uintptr_t *)c.Rsp;
            int i;

            row[3 + n++] = 1;
            row[3 + n++] = (uint32_t)(c.Rip >> 32), row[3 + n++] = (uint32_t)c.Rip; /* where in the DLL */
            for (i = 0; i < 1024 && n < DEPTH && !IsBadReadPtr(p, sizeof *p); i++, p++) {
                if (*p >= s_lo && *p < s_hi) {
                    row[3 + n++] = (uint32_t)(*p - (uintptr_t)s_base);
                }
            }
        } else {
            while (n < DEPTH && c.Rip >= s_lo && c.Rip < s_hi) {
                const RUNTIME_FUNCTION *f = function_at((DWORD)(c.Rip - (uintptr_t)s_base));
                void *data;
                DWORD64 frame;

                row[3 + n++] = (uint32_t)(c.Rip - (uintptr_t)s_base);
                if (f == NULL) { /* a leaf: its return address is on top */
                    if (IsBadReadPtr((void *)c.Rsp, 8)) {
                        break;
                    }
                    c.Rip = *(DWORD64 *)c.Rsp, c.Rsp += 8;
                } else {
                    RtlVirtualUnwind(UNW_FLAG_NHANDLER, (DWORD64)(uintptr_t)s_base, c.Rip, (PRUNTIME_FUNCTION)f, &c, &data, &frame, NULL);
                }
            }
        }
        row[2] = (uint32_t)n;
    }
    ResumeThread(s_game);
}

static void finish(void) {
    FILE *f;

    if ((f = fopen(s_path, "wb")) != NULL) {
        fwrite(s_rows, sizeof s_rows[0], (size_t)s_count, f);
        fclose(f);
    }
    {   /* FILE.dll: the DLLs the thread was in, "base name" a line, for the addresses outside the exe */
        char path[1200], name[MAX_PATH];
        HMODULE seen[64];
        int n = 0, i, k;

        snprintf(path, sizeof path, "%s.dll", s_path);
        f = fopen(path, "w");
        for (i = 0; f != NULL && i < s_count; i++) {
            HMODULE mod = NULL;
            uintptr_t ip = (uintptr_t)s_rows[i][4] << 32 | s_rows[i][5];

            if (s_rows[i][2] < 3 || s_rows[i][3] != 1 ||
                !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)ip, &mod)) {
                continue;
            }
            for (k = 0; k < n && seen[k] != mod; k++) {
            }
            if (k == n && n < 64 && GetModuleFileNameA(mod, name, sizeof name) > 0) {
                seen[n++] = mod;
                fprintf(f, "%llx %s\n", (unsigned long long)(uintptr_t)mod, name);
            }
        }
        if (f != NULL) {
            fclose(f);
        }
    }
    native_log("testprof: %ld samples to %s", (long)s_count, s_path);
}

static DWORD WINAPI sampler(void *unused) {
    LARGE_INTEGER freq, now, next;

    (void)unused;
    QueryPerformanceFrequency(&freq);
    Sleep(s_after);
    QueryPerformanceCounter(&next);
    while (s_count < (LONG)s_limit) {
        do {
            SwitchToThread();
            QueryPerformanceCounter(&now);
        } while (now.QuadPart < next.QuadPart);
        next.QuadPart = now.QuadPart + freq.QuadPart / 2000;
        sample(s_rows[s_count]);
        s_count++;
    }
    finish();
    return 0;
}

static void start(void) {
    const IMAGE_NT_HEADERS *nt;
    const IMAGE_DATA_DIRECTORY *dir;
    const char *after = SDL_getenv("DW3_TEST_PROF_AFTER");

    s_path = SDL_getenv("DW3_TEST_PROF");
    if (s_path == NULL || s_path[0] == '\0' || (s_rows = calloc(SAMPLES, sizeof s_rows[0])) == NULL) {
        return;
    }
    s_after = after != NULL ? (DWORD)SDL_atoi(after) : 10000;
    s_limit = SDL_getenv("DW3_TEST_PROF_N") != NULL ? (DWORD)SDL_clamp(SDL_atoi(SDL_getenv("DW3_TEST_PROF_N")), 1, SAMPLES) : 40000;
    s_base = (const BYTE *)GetModuleHandleW(NULL);
    nt = (const IMAGE_NT_HEADERS *)(s_base + ((const IMAGE_DOS_HEADER *)s_base)->e_lfanew);
    dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    s_funcs = (const RUNTIME_FUNCTION *)(s_base + dir->VirtualAddress), s_func_count = dir->Size / sizeof s_funcs[0];
    s_lo = (uintptr_t)s_base + nt->OptionalHeader.BaseOfCode, s_hi = s_lo + nt->OptionalHeader.SizeOfCode;
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &s_game, THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, 0);
    CloseHandle(CreateThread(NULL, 0, sampler, NULL, 0, NULL));
    native_log("testprof: sampling to %s after %lu ms", s_path, (unsigned long)s_after);
}
#endif

/* From the game's thread, each frame shown (testshots.c) */
void testprof_frame(void) {
    static int read;
    const char *speed = SDL_getenv("DW3_TEST_SPEED");
    extern int g_ff_speed;

    if (read) {
        return;
    }
    read = 1;
    if (speed != NULL && SDL_atoi(speed) > 1) {
        g_ff_speed = SDL_atoi(speed);
    }
#ifdef _WIN64
    start();
#endif
}
#endif

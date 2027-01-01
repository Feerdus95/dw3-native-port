/* Windows crash and hang reports (separate from platform.h: windows.h has its own RECT). Everything stays next to the
   exe: nothing is sent anywhere */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <dbghelp.h>
#include "scene.h"

extern uint16_t *g_vram; /* gpu.c: the game's VRAM, 1024 x 512 */
void soft_all(void);     /* gpu_draw.c: what is queued, drawn into it */

/* A report is crash.txt (appended): the version, the faulting address and its callers (`llvm-addr2line -fe dw2003.exe <addr>...` names them), plus crash.dmp or hang.dmp. A crash is the
   unhandled exception; a hang is the window Windows calls hung for HANG_SECONDS in a row */
#define HANG_SECONDS 8 /* on top of the 5 Windows waits before it calls a window hung */
#define FRAMES 24
#ifdef _WIN64
#define CRASH_IP Rip
#define CRASH_SP Rsp
#else
#define CRASH_IP Eip
#define CRASH_SP Esp
#endif

/* The addresses of a thread's context: its callers, then (from nchain on) the words of its stack that
   point into the exe, for a jump into data that broke the chain. Nothing here takes a lock: the hung thread is
   suspended while it runs */
typedef struct Trace {
    uintptr_t ip, chain[FRAMES], words[48];
    int nchain, nwords;
} Trace;

static void trace(Trace *t, const CONTEXT *c) {
    const BYTE *base = (const BYTE *)GetModuleHandleW(NULL);
    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)(base + ((const IMAGE_DOS_HEADER *)base)->e_lfanew);
    uintptr_t lo = (uintptr_t)base + nt->OptionalHeader.BaseOfCode, hi = lo + nt->OptionalHeader.SizeOfCode;
    uintptr_t *p;
    int i;

    t->ip = c->CRASH_IP;
    t->nchain = t->nwords = 0;
#ifdef _WIN64
    { /* 64-bit code keeps no frame chain: Windows' unwind tables give the callers */
        CONTEXT u = *c;

        while (t->nchain < FRAMES && u.Rip != 0) {
            DWORD64 image, frame;
            PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(u.Rip, &image, NULL);
            void *data;

            if (f != NULL) {
                RtlVirtualUnwind(UNW_FLAG_NHANDLER, image, u.Rip, f, &u, &data, &frame, NULL);
            } else if (!IsBadReadPtr((void *)u.Rsp, 8)) { /* a leaf: the return address is on top */
                u.Rip = *(DWORD64 *)u.Rsp;
                u.Rsp += 8;
            } else {
                break;
            }
            if (u.Rip != 0) {
                t->chain[t->nchain++] = u.Rip;
            }
        }
    }
#else
    p = (uintptr_t *)c->Ebp;
    while (t->nchain < FRAMES && p != NULL && !IsBadReadPtr(p, 2 * sizeof *p)) {
        t->chain[t->nchain++] = p[1];
        p = (uintptr_t *)p[0];
    }
#endif
    p = (uintptr_t *)c->CRASH_SP;
    for (i = 0; i < 512 && t->nwords < 48 && p != NULL && !IsBadReadPtr(p, sizeof *p); i++, p++) {
        if (*p >= lo && *p < hi) {
            t->words[t->nwords++] = *p;
        }
    }
}

/* The path of name, next to the exe */
static void beside_exe(wchar_t *path, const wchar_t *name) {
    DWORD n = GetModuleFileNameW(NULL, path, MAX_PATH);

    while (n > 0 && path[n - 1] != L'\\') {
        n--;
    }
    wcscpy(path + n, name);
}

/* The exe's version resource, as "1.2.3" (0.0.0: an untagged build) */
static void version(char *out, int size) {
    HRSRC res = FindResourceW(NULL, MAKEINTRESOURCEW(1), (LPCWSTR)RT_VERSION);
    const DWORD *p = res != NULL ? LockResource(LoadResource(NULL, res)) : NULL;
    DWORD i, n = res != NULL ? SizeofResource(NULL, res) / 4 : 0;

    snprintf(out, size, "?");
    for (i = 0; p != NULL && i + 4 < n; i++) {
        if (p[i] == 0xFEEF04BD) { /* VS_FIXEDFILEINFO: signature, struct version, then the file's */
            snprintf(out, size, "%lu.%lu.%lu", p[i + 2] >> 16, p[i + 2] & 0xFFFF, p[i + 3] >> 16);
            return;
        }
    }
}

static void write_report(const char *what, const Trace *t) {
    char report[2048], ver[32];
    wchar_t path[MAX_PATH + 16];
    int n, i;
    FILE *f;

    version(ver, sizeof ver);
    n = snprintf(report, sizeof report, "%s\nversion %s, %d-bit, base %p, at %08llx\nstack:", what, ver,
                 (int)sizeof(void *) * 8, (void *)GetModuleHandleW(NULL), (unsigned long long)t->ip);
    for (i = 0; i < t->nchain; i++) {
        n += snprintf(report + n, sizeof report - n, " %08llx", (unsigned long long)t->chain[i]);
    }
    n += snprintf(report + n, sizeof report - n, "\ncode on stack:");
    for (i = 0; i < t->nwords && n < (int)sizeof report - 20; i++) {
        n += snprintf(report + n, sizeof report - n, " %08llx", (unsigned long long)t->words[i]);
    }
    fprintf(stderr, "%s\n", report);
    fflush(stderr);
    beside_exe(path, L"crash.txt");
    if ((f = _wfopen(path, L"a")) != NULL) {
        fprintf(f, "%s\n", report);
        scene_log(f);
        fclose(f);
    }
}

/* native_note's line, written and freed */
static DWORD WINAPI note_write(LPVOID arg) {
    wchar_t path[MAX_PATH + 16];
    char ver[32];
    FILE *f;

    version(ver, sizeof ver);
    beside_exe(path, L"crash.txt");
    if ((f = _wfopen(path, L"a")) != NULL) {
        fprintf(f, "NOTE version %s: %s\n", ver, (char *)arg);
        fclose(f);
    }
    free(arg);
    return 0;
}

/* A line appended to crash.txt: what went wrong without stopping the game. A thread of its own writes it: opening the
   file on a hard disk held the game's thread for 22 ms, a late frame */
void native_note(const char *line) {
    char *copy = _strdup(line);
    HANDLE h;

    if (copy == NULL) {
        return;
    }
    if ((h = CreateThread(NULL, 0, note_write, copy, 0, NULL)) == NULL) {
        note_write(copy);
        return;
    }
    CloseHandle(h);
}

/* The game's VRAM to vram.bin (1 MB, 16 bits a pixel): it is on the heap, so the dumps leave it out, and it tells broken
   graphics in the game's memory from broken ones on the card */
static void write_vram(void) {
    wchar_t path[MAX_PATH + 16];
    FILE *f;

    beside_exe(path, L"vram.bin");
    if (g_vram != NULL && (f = _wfopen(path, L"wb")) != NULL) {
        fwrite(g_vram, 2, 1024 * 512, f);
        fclose(f);
    }
}

/* A small dump: the stacks, the game's variables and what they point at. dbghelp is Windows' own, loaded when needed */
static void write_dump(const wchar_t *name, EXCEPTION_POINTERS *e) {
    typedef BOOL(WINAPI * Dump)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION,
                                PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);
    HMODULE lib = LoadLibraryW(L"dbghelp.dll");
    Dump dump = lib != NULL ? (Dump)(void *)GetProcAddress(lib, "MiniDumpWriteDump") : NULL;
    MINIDUMP_EXCEPTION_INFORMATION info = {GetCurrentThreadId(), e, FALSE};
    wchar_t path[MAX_PATH + 16];
    HANDLE file;

    if (dump == NULL) {
        return;
    }
    beside_exe(path, name);
    file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        dump(GetCurrentProcess(), GetCurrentProcessId(), file,
             (MINIDUMP_TYPE)(MiniDumpWithDataSegs | MiniDumpWithIndirectlyReferencedMemory), e != NULL ? &info : NULL, NULL, NULL);
        CloseHandle(file);
    }
}

static BOOL CALLBACK find_window(HWND w, LPARAM out) {
    DWORD pid = 0;

    GetWindowThreadProcessId(w, &pid);
    if (pid == GetCurrentProcessId() && IsWindowVisible(w) && GetWindow(w, GW_OWNER) == NULL) {
        *(HWND *)out = w;
        return FALSE;
    }
    return TRUE;
}

/* The game's window, or NULL: none (the command line's uses), so no one to tell */
static HWND game_window(void) {
    HWND w = NULL;

    EnumWindows(find_window, (LPARAM)&w);
    return w;
}

static void tell(const wchar_t *what, const wchar_t *files) {
    wchar_t text[MAX_PATH + 256], folder[MAX_PATH + 16];

    beside_exe(folder, L"");
    _snwprintf(text, sizeof text / sizeof *text - 1,
               L"%ls\n\nA report was saved in:\n%ls\n\nPlease attach %ls to your bug report. Nothing was sent.", what, folder, files);
    text[sizeof text / sizeof *text - 1] = 0;
    MessageBoxW(NULL, text, L"Digimon World 2003", MB_ICONERROR | MB_TOPMOST | MB_SETFOREGROUND);
}

static LONG WINAPI on_crash(EXCEPTION_POINTERS *e) {
    char what[64];
    Trace t;
    int shown = game_window() != NULL;

    trace(&t, e->ContextRecord);
    snprintf(what, sizeof what, "CRASH %08lx (access %08llx)", e->ExceptionRecord->ExceptionCode,
             (unsigned long long)e->ExceptionRecord->ExceptionInformation[1]);
    write_report(what, &t);
    write_dump(L"crash.dmp", e);
    write_vram();
    if (shown) {
        tell(L"The game stopped working.", L"crash.txt, crash.dmp and vram.bin");
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

/* Once a second: the window hung for HANG_SECONDS in a row is reported, once */
static DWORD WINAPI watch(void *unused) {
    int seconds = 0;

    (void)unused;
    for (;;) {
        HWND w = game_window();
        HANDLE thread;
        CONTEXT c;
        Trace t;

        Sleep(1000);
        seconds = w != NULL && IsHungAppWindow(w) ? seconds + 1 : 0;
        if (seconds < HANG_SECONDS) {
            continue;
        }
        thread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, GetWindowThreadProcessId(w, NULL));
        if (thread == NULL || SuspendThread(thread) == (DWORD)-1) {
            return 0;
        }
        memset(&c, 0, sizeof c);
        c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
        memset(&t, 0, sizeof t);
        if (GetThreadContext(thread, &c)) {
            trace(&t, &c);
        }
        ResumeThread(thread);
        CloseHandle(thread);
        write_report("HANG", &t);
        write_dump(L"hang.dmp", NULL);
        write_vram();
        tell(L"The game is not responding. You can close it after this message.", L"crash.txt, hang.dmp and vram.bin");
        return 0;
    }
}

/* F8: the same report asked for by the player, of a game that still runs (broken graphics) */
void native_report(void) {
    CONTEXT c;
    Trace t;

    RtlCaptureContext(&c);
    trace(&t, &c);
    soft_all();
    write_report("REPORT", &t);
    write_dump(L"report.dmp", NULL);
    write_vram();
}

void install_crash_handler(void) {
    ULONG stack = 64 * 1024; /* kept back so that a stack overflow can still be reported */

    SetThreadStackGuarantee(&stack);
    SetUnhandledExceptionFilter(on_crash);
    CloseHandle(CreateThread(NULL, 0, watch, NULL, 0, NULL));
}

/* The meter's (perf.c): where the game's thread is while a tick of it runs long. The thread is stopped only while its registers
   and the words of its stack that point into the exe are copied (its callers, the nearest first, among what older calls left
   there): nothing in between takes a lock, so it can be stopped anywhere, in the middle of a DLL's load too, which the unwind
   tables of trace() can't. `llvm-addr2line -fipe dw2003.exe <addresses>` names them */
static HANDLE s_game_thread;

void native_stall_thread(void) {
    if (s_game_thread == NULL) {
        DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &s_game_thread, THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, 0);
    }
}

int native_stall_where(char *out, int size) {
    const BYTE *base = (const BYTE *)GetModuleHandleW(NULL);
    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)(base + ((const IMAGE_DOS_HEADER *)base)->e_lfanew);
    uintptr_t lo = (uintptr_t)base + nt->OptionalHeader.BaseOfCode, hi = lo + nt->OptionalHeader.SizeOfCode;
    uintptr_t ip, words[14], *p;
    HMODULE mod = NULL;
    CONTEXT c;
    int i, n = 0, len;

    if (s_game_thread == NULL || SuspendThread(s_game_thread) == (DWORD)-1) {
        return 0;
    }
    memset(&c, 0, sizeof c);
    c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
    if (!GetThreadContext(s_game_thread, &c)) {
        ResumeThread(s_game_thread);
        return 0;
    }
    ip = c.CRASH_IP;
    p = (uintptr_t *)c.CRASH_SP;
    for (i = 0; i < 768 && n < 14 && p != NULL && !IsBadReadPtr(p, sizeof *p); i++, p++) {
        if (*p >= lo && *p < hi) {
            words[n++] = *p;
        }
    }
    ResumeThread(s_game_thread);
    len = snprintf(out, (size_t)size, "at %llx", (unsigned long long)ip);
    if ((ip < lo || ip >= hi) && GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)ip, &mod)) {
        char path[MAX_PATH] = "";
        const char *name;

        GetModuleFileNameA(mod, path, sizeof path - 1);
        name = strrchr(path, '\\') != NULL ? strrchr(path, '\\') + 1 : path;
        len += snprintf(out + len, (size_t)(size - len), " (%s+0x%llx)", name, (unsigned long long)(ip - (uintptr_t)mod));
    }
    for (i = 0; i < n && len < size - 20; i++) {
        len += snprintf(out + len, (size_t)(size - len), "%s%llx", i == 0 ? ", stack: " : " ", (unsigned long long)words[i]);
    }
    return 1;
}

/* Starts the game next to the launcher and hears when it ends. Closing the launcher leaves the game running. */
#include <windows.h> /* before launcher.h, whose L and enums its headers would trip on */
#include "launcher.h"
#include "sounds_version.h"

static SDL_Process *s_game;

static SDL_Process *process_start(const char *const *args, const char *cwd)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetStringProperty(props, SDL_PROP_PROCESS_CREATE_WORKING_DIRECTORY_STRING, cwd);
    SDL_Process *p = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!p) {
        native_log("can't start %s: %s", args[0], SDL_GetError());
    }
    return p;
}

/* SDL_DestroyProcess only lets go of it: the program goes on */
bool process_open(const char *const *args, const char *cwd)
{
    SDL_Process *p = process_start(args, cwd);
    if (p) {
        SDL_DestroyProcess(p);
    }
    return p != NULL;
}

/* Windows' own call: SDL has no way to start a console program with no window and still hear its exit code (its "background" one
   always says 0, and without it a terminal opens). The arguments are paths and switches, none with a quote in it */
int process_wait(const char *const *args, const char *cwd)
{
    wchar_t line[4096], dir[1200];
    char text[4096] = "";
    for (int i = 0; args[i]; i++) {
        const size_t n = SDL_strlen(args[i]);
        SDL_strlcat(text, i ? " \"" : "\"", sizeof text);
        SDL_strlcat(text, args[i], sizeof text);
        SDL_strlcat(text, n && args[i][n - 1] == '\\' ? "\\\"" : "\"", sizeof text); /* a last backslash would escape the quote */
    }
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi;
    DWORD code = 0;
    if (!MultiByteToWideChar(CP_UTF8, 0, text, -1, line, SDL_arraysize(line)) || !MultiByteToWideChar(CP_UTF8, 0, cwd, -1, dir, SDL_arraysize(dir)) ||
        !CreateProcessW(NULL, line, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, dir, &si, &pi)) {
        native_log("can't start %s: error %lu", args[0], GetLastError());
        return -1;
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    if (!GetExitCodeProcess(pi.hProcess, &code)) {
        code = (DWORD)-1;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return (int)code;
}

/* data/sounds/NAME holds SOUNDS_VERSION: version.txt after a full render, failed.txt after one that did not finish */
static bool sounds_mark(const char *name)
{
    char path[1300];
    SDL_snprintf(path, sizeof path, "%s/sounds/%s", path_data(), name);
    char *text = SDL_LoadFile(path, NULL);
    const bool yes = text && SDL_atoi(text) == SOUNDS_VERSION;
    SDL_free(text);
    return yes;
}

void sounds_render(void)
{
    char exe[1200], dir[1200];
    path_in_root(exe, sizeof exe, "dw2003.exe");
    SDL_snprintf(dir, sizeof dir, "%s/sounds", path_data());
    if (SDL_GetPathInfo(exe, NULL)) {
        const char *args[] = {exe, "--render-sounds", dir, NULL};
        process_wait(args, SDL_GetBasePath());
        if (!sounds_mark("version.txt")) { /* not retried at every start: only after a new SOUNDS_VERSION or an extraction */
            char path[1300], text[16];
            SDL_snprintf(path, sizeof path, "%s/failed.txt", dir);
            SDL_snprintf(text, sizeof text, "%d\n", SOUNDS_VERSION);
            SDL_SaveFile(path, text, SDL_strlen(text));
        }
    }
}

static int SDLCALL sounds_thread(void *unused)
{
    (void)unused;
    sounds_render();
    return 0;
}

void sounds_prepare(void)
{
    if (!sounds_mark("version.txt") && !sounds_mark("failed.txt")) {
        SDL_DetachThread(SDL_CreateThread(sounds_thread, "sounds", NULL));
    }
}

bool game_start(void)
{
    char path[1200];
    path_in_root(path, sizeof path, "dw2003.exe");
    if (!SDL_GetPathInfo(path, NULL)) {
        native_log("no %s", path);
        return false;
    }
    /* so that a game that finds no data reports it, instead of opening a launcher again */
    SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "DW3_FROM_LAUNCHER", "1", true);
    const char *args[] = {path, NULL};
    char log[1200];
    path_in_root(log, sizeof log, "log.txt");
    SDL_IOStream *out = SDL_IOFromFile(log, "w"); /* what the game reports, for Tools' log.txt */
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetStringProperty(props, SDL_PROP_PROCESS_CREATE_WORKING_DIRECTORY_STRING, SDL_GetBasePath());
    if (out) {
        SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_REDIRECT);
        SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_POINTER, out);
    }
    s_game = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (out) {
        SDL_CloseIO(out); /* the game keeps its own copy of the handle */
    }
    if (!s_game) {
        native_log("can't start %s: %s", path, SDL_GetError());
    }
    return s_game != NULL;
}

/* the game writes the field characters' sheets (sprite_skins.c) and the folder opens */
void sprites_export(void)
{
    char exe[1200], dir[1200];
    path_in_root(exe, sizeof exe, "dw2003.exe");
    const char *args[] = {exe, "--export-sprites", NULL};
    if (process_wait(args, SDL_GetBasePath()) == 0) {
        SDL_snprintf(dir, sizeof dir, "%s/sprite_sheets", path_data());
        SDL_OpenURL(dir);
    }
}

bool game_running(void) { return s_game != NULL; }

/* The machine in dw2003.exe's PE header, read once */
bool game_x64(void)
{
    static int s_x64 = -1;
    if (s_x64 < 0) {
        char path[1200];
        Uint32 pe = 0;
        Uint16 machine = 0;
        path_in_root(path, sizeof path, "dw2003.exe");
        SDL_IOStream *f = SDL_IOFromFile(path, "rb");
        s_x64 = f && SDL_SeekIO(f, 0x3C, SDL_IO_SEEK_SET) >= 0 && SDL_ReadU32LE(f, &pe) && SDL_SeekIO(f, pe + 4, SDL_IO_SEEK_SET) >= 0 &&
                SDL_ReadU16LE(f, &machine) && machine == 0x8664;
        if (f) {
            SDL_CloseIO(f);
        }
    }
    return s_x64 == 1;
}

bool game_ended(int *code)
{
    if (!s_game || !SDL_WaitProcess(s_game, false, code)) {
        return false;
    }
    SDL_DestroyProcess(s_game);
    s_game = NULL;
    return true;
}

/* the UI Studio is its own zip (dw2003-studio), unzipped next to the launcher: it edits the interface theme and is never needed to play */
void studio_open(void)
{
    char exe[1200];
    path_in_root(exe, sizeof exe, "dw3uiedit.exe");
    if (!SDL_GetPathInfo(exe, NULL)) {
        g_app.note = L->s[S_STUDIO_MISSING];
        return;
    }
    const char *args[] = {exe, NULL};
    if (!process_open(args, SDL_GetBasePath())) {
        g_app.note = L->s[S_T_NO_START];
    }
}

/* The Digital Card Battle attacks (WarGreymon's, Phoenixmon's and the rest of include/native_dcb.h's rows), made from the player's own
   discs, all of them from the one disc in one go: the port carries the converter (tools/dcbmods, shipped as converter/) and fetches
   Python's embeddable package once to run it. Nothing of either game is shipped or downloaded. */
#include <windows.h> /* before launcher.h, whose L and enums its headers would trip on */
#include "launcher.h"
#include "tools.h"
#include "../include/native_dcb.h"

_Static_assert(O_DIABOROMON - O_WARGREYMON == NATIVE_DCB_COUNT - 1, "an option a row of NATIVE_DCB (screens.c)");

/* the 64-bit Python wherever Windows runs it: its maths rounds as on the machine the attacks were made and tried on. The 32-bit one
   (a few of the model's values off by a hair) is for the Windows that can't */
static const struct { const char *url, *sha256; } PYTHON[2] = {
    {"https://www.python.org/ftp/python/3.12.10/python-3.12.10-embed-win32.zip", "084b9eb24cb848605c895d05b738fbc2572efc8b4c18c415a824065864a2b853"},
    {"https://www.python.org/ftp/python/3.12.10/python-3.12.10-embed-amd64.zip", "4acbed6dd1c744b0376e3b1cf57ce906f9dc9e95e68824584c8099a63025a3c3"},
};

/* install.py's VERSION: files made by an older converter lack it and are offered again */
#define WG_VERSION 6

static SDL_Thread *s_thread;
static SDL_AtomicInt s_done;
static char s_image[1200];

/* the game's native_dcb_ready: the files of row K of NATIVE_DCB are all there */
bool wg_have_of(int k)
{
    char name[32];
    SDL_snprintf(name, sizeof name, "custom/%04d.bin", NATIVE_DCB[k].model);
    bool have = data_has_file(name);
    for (int i = 0; i < NATIVE_DCB[k].effects; i++) {
        SDL_snprintf(name, sizeof name, "mods/%d.bin", NATIVE_DCB[k].effect_file + i);
        have = have && data_has_file(name);
    }
    return have;
}

/* some Digimon's are there */
bool wg_have(void)
{
    bool have = false;
    for (int k = 0; k < NATIVE_DCB_COUNT; k++) {
        have = have || wg_have_of(k);
    }
    return have;
}

/* every Digimon's are: a converter that makes more of them than the one used last leaves some to make */
static bool have_all(void)
{
    bool have = true;
    for (int k = 0; k < NATIVE_DCB_COUNT; k++) {
        have = have && wg_have_of(k);
    }
    return have;
}

static void path_in_data(char *out, int size, const char *name) { SDL_snprintf(out, size, "%s/%s", path_data(), name); }

static bool wg_current(void)
{
    char path[1300];
    path_in_data(path, sizeof path, "wargreymon.ver");
    char *text = SDL_LoadFile(path, NULL);
    const bool current = text && SDL_atoi(text) >= WG_VERSION;
    SDL_free(text);
    return current;
}

static int convert(void)
{
    char python[1300], script[1300], tmp[1200], dir[1200];
    path_in_root(python, sizeof python, "python/python.exe");
    if (!SDL_GetPathInfo(python, NULL)) {
        path_in_root(tmp, sizeof tmp, ".python-tmp");
        path_in_root(dir, sizeof dir, "python");
        path_remove_tree(tmp);
        SYSTEM_INFO system;
        GetNativeSystemInfo(&system);
        const int x64 = system.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64;
        const int got = fetch_unpack(PYTHON[x64].url, tmp, PYTHON[x64].sha256);
        if (got != S_T_READY) {
            path_remove_tree(tmp);
            return got;
        }
        path_remove_tree(dir); /* what an earlier try left without its python.exe */
        if (!SDL_RenamePath(tmp, dir)) {
            native_log("can't move %s to %s: %s", tmp, dir, SDL_GetError());
            return S_T_FAILED;
        }
    }
    SDL_SetAtomicInt(&s_phase, P_SETUP);
    path_in_root(script, sizeof script, "converter/install.py");
    if (!SDL_GetPathInfo(script, NULL)) {
        path_in_root(script, sizeof script, "../tools/dcbmods/install.py"); /* a build next to the port's source */
    }
    const char *args[] = {python, "-I", "-B", script, s_image, path_data(), NULL};
    const int code = process_wait(args, SDL_GetBasePath());
    if (code != 0) {
        native_log("%s on %s ended with %d (see wargreymon_install.log in the data folder)", script, s_image, code);
    }
    if (code == 0 || code == 4) { /* kept, to make them again by itself when the converter changes (4: some Digimon's weren't made) */
        char path[1300];
        path_in_data(path, sizeof path, "wargreymon.disc");
        SDL_SaveFile(path, s_image, SDL_strlen(s_image));
    }
    return code == 0 ? S_WG_DONE : code == 2 ? S_WG_NOT_DISC : code == 4 ? S_WG_SOME : S_WG_FAILED;
}

static int SDLCALL thread(void *unused)
{
    (void)unused;
    const int result = convert();
    SDL_SetAtomicInt(&s_done, 1);
    return result;
}

/* --wg-install: blocking, for the tests */
bool wg_install_now(const char *image)
{
    SDL_strlcpy(s_image, image, sizeof s_image);
    return convert() == S_WG_DONE && wg_current(); /* current too: WG_VERSION and install.py's agree */
}

static void start(const char *path)
{
    if (path[0] && !s_thread) {
        SDL_strlcpy(s_image, path, sizeof s_image);
        SDL_SetAtomicInt(&s_done, 0);
        SDL_SetAtomicInt(&s_stop, 0);
        SDL_SetAtomicInt(&s_percent, 0);
        SDL_SetAtomicInt(&s_phase, P_DOWNLOAD);
        g_app.note = NULL;
        s_thread = SDL_CreateThread(thread, "wargreymon", NULL);
    }
}

static void disc_chosen(const char *path) { start(path); }

/* once, as the launcher opens: files of an older converter are made again from the disc used last time, if it's still there.
   Without it (or with files from before it was kept) the row says Update and asks for it */
static void refresh(void)
{
    if (wg_have() && !wg_current()) {
        char path[1300];
        path_in_data(path, sizeof path, "wargreymon.disc");
        char *disc = SDL_LoadFile(path, NULL);
        if (disc && SDL_GetPathInfo(disc, NULL)) {
            start(disc);
        }
        SDL_free(disc);
    }
}

/* ponytail: shares the tools' stop flag, percent and phase, so tools_busy() counts this one too; only the download can be cancelled */
void wg_activate(void)
{
    if (s_thread) {
        SDL_SetAtomicInt(&s_stop, 1);
    } else if (tools_busy() || port_updating() || fsr_dll_busy() || ds_dll_busy() || dlss_dll_busy()) {
        g_app.note = L->s[S_T_BUSY];
    } else {
        disc_ask(disc_chosen);
    }
}

void wg_value(char *out, int size)
{
    if (s_thread && SDL_GetAtomicInt(&s_phase) == P_DOWNLOAD) {
        SDL_snprintf(out, size, L->s[S_T_DOWNLOADING], SDL_GetAtomicInt(&s_percent));
    } else {
        SDL_strlcpy(out, L->s[s_thread ? S_T_PREPARING : !wg_have() ? S_T_SETUP : wg_current() && have_all() ? S_FSR_HAVE : S_T_UPDATE], size);
    }
}

bool wg_busy(void) { return s_thread != NULL; }

void wg_poll(void)
{
    static bool checked;
    if (!checked) {
        checked = true;
        refresh();
    }
    if (s_thread && SDL_GetAtomicInt(&s_done)) {
        int result = S_T_FAILED;
        SDL_WaitThread(s_thread, &result);
        s_thread = NULL;
        g_app.note = L->s[result];
    }
}

void wg_shutdown(void)
{
    if (s_thread) {
        SDL_SetAtomicInt(&s_stop, 1);
        SDL_WaitThread(s_thread, NULL);
        s_thread = NULL;
    }
}

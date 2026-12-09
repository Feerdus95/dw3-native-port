/* Entry point: the window, the game's data, then the game's own main()
   (renamed psx_main), which never returns. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdarg.h>
#include <stdlib.h>
#include "platform.h"
#include "launch_slots.h"
#include "ui_game.h"
#include "../include/native.h"

int psx_main(void);
int video_init(int scale, int fullscreen);
void install_crash_handler(void);
void native_snapshot_overlays(void);
int native_fill(const char *data);
#include "extract.h"
extern uint8_t STAGE_VRAM[], OVERLAY_VRAM[];
extern uint32_t HEAP_BASE[];

/* Where the extracted game is (extract.c): DW3_DATA, native.ini's data, or data/ next to the exe */
static char s_data[1024];

const char *data_dir(void) {
    return s_data;
}

/* Logs `what` the first time only (keyed by the pointer: callers pass literals) */
void log_once(const char *what) {
    static const char *seen[1024];
    static int count;
    int i;

    for (i = 0; i < count; i++) {
        if (seen[i] == what) {
            return;
        }
    }
    if (count < 1024) {
        seen[count++] = what;
    }
    LOG("%s", what);
}

/* printf to stderr, for probes in game code (native.h) */
void native_log(const char *fmt, ...) {
    va_list ap;

    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    fflush(stderr);
}

/* The BIOS loaded all of SLES_039.36's text, and the 320x480 boot image at
   its end lands in the sub-overlay area, where main() reads it */
static int load_boot_image(void) {
    char path[1100];
    FILE *f;
    long size, off = 0x800 + (0x800A5DE0 - 0x80010000); /* STAGE_VRAM - EXE_VRAM + header */

    snprintf(path, sizeof path, "%s/SLES_039.36", s_data);
    f = fopen(path, "rb");
    if (f == NULL) {
        LOG("no %s", path);
        return 0;
    }
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, off, SEEK_SET);
    fread(STAGE_VRAM, 1, size - off, f);
    fclose(f);
    return 1;
}

/* native.ini next to the exe, all optional: data = <path>, fullscreen = 0/1,
   scale = <window size in 320x240 steps>, dither = 0/1, smooth_movies = 0/1,
   debug = 0/1, perf = 0/1 (the battle's performance meter; F10), log = <subsystems>, deadzone = <0..32767>, rumble = 0/1, fps = 50/60,
   render_scale = 1-8, fast_text = 0/1, fast_travel = 0/1, map_objective = 0/1, journal = 0/1, extra_packs = 0/1,
   bladegarurumon = 0/1, full_exp_share = 0/1, dv_exp_share = 0/1, blast_per_turn = 0/1, scan_enemy = 0/1, technique_visuals = 0/1, sober_disk_shops = 0/1 (Items while confused), heal_on_levelup = 0/1, skip_press_start = 0/1, skip_scenes = 0/1, ff_menu_speed = 0/1, menu_wrap = 0/1, battle_form_name = 0/1, fix_equip_stacking = 0/1, save_anywhere = 0/1, soft_shadows = 0/1, true_color = 0/1, perspective = 0/1,
   smooth_3d = 0/1, battle_shadows = 0/1, battle_sky = 0/1, widescreen = 0/1,
   sharpen = 0-10, brightness, gamma, saturation = -10 to 10, scanlines = 0-10, integer_scale = 0/1, smaa = 0/1, fsr = 0/1,
   vsync = 0/1, inactive_window = 0 nothing / 1 mute / 2 pause;
   the options menu (menu.c) writes them back */
static int s_fullscreen, s_scale, s_fps60, s_res_set; /* s_scale 0: from the screen */
extern int NTSC_MODE;
int g_debug, g_smooth_movies = 1, g_log;

/* "cd,snd" or "all" to LOG_* bits */
static int log_bits(const char *names) {
    static const char *NAMES[] = {"gpu", "cd", "snd", "pad", "mc", "ovl"};
    int bits = 0, i;

    for (i = 0; i < 6; i++) {
        if (SDL_strstr(names, NAMES[i]) != NULL || SDL_strstr(names, "all") != NULL) {
            bits |= 1 << i;
        }
    }
    return bits;
}

/* data_only: just the data folder, before the game's tables are filled in */
static void read_ini(int data_only) {
    char path[1100], line[1200], key[32], value[1100], theme[32] = "";
    int hd = -1; /* hd_ui; -1: not there */
    FILE *f;

    snprintf(path, sizeof path, "%snative.ini", SDL_GetBasePath());
    if ((f = fopen(path, "r")) == NULL) {
        return;
    }
    while (fgets(line, sizeof line, f) != NULL) {
        if (line[0] == '#' || line[0] == ';' || sscanf(line, " %31[^= ] = %1099[^\r\n]", key, value) != 2) {
            continue;
        }
        if (SDL_strcasecmp(key, "data") == 0) {
            if (!data_only) {
                continue; /* read already, and DW3_DATA may have overridden it */
            }
            /* relative to the exe's folder, as everything else here */
            int absolute = value[0] == '/' || value[0] == '\\' || (value[0] != 0 && value[1] == ':');

            snprintf(s_data, sizeof s_data, "%s%s", absolute ? "" : SDL_GetBasePath(), value);
        } else if (data_only) {
            continue;
        } else if (SDL_strcasecmp(key, "fullscreen") == 0) {
            s_fullscreen = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "scale") == 0 && atoi(value) >= 1) {
            s_scale = atoi(value);
        } else if (SDL_strcasecmp(key, "dither") == 0) {
            g_dither_on = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "true_color") == 0) {
            g_true_color = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "vsync") == 0) {
            g_vsync = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "renderer") == 0) {
            g_renderer = SDL_strcasecmp(value, "d3d12") == 0 ? 1 : SDL_strcasecmp(value, "gl") == 0 ? 2 : 0;
        } else if (SDL_strcasecmp(key, "widescreen") == 0) {
            g_widescreen = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "battle_shadows") == 0) {
            g_battle_shadows = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "battle_sky") == 0) {
            g_battle_sky = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "smooth_3d") == 0) {
            g_smooth_3d = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "perspective") == 0) {
            g_perspective = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "soft_shadows") == 0) {
            g_soft_shadows = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "sharpen") == 0) {
            g_sharpen = SDL_clamp(atoi(value), 0, 10);
        } else if (SDL_strcasecmp(key, "smaa") == 0) {
            g_smaa = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "fsr") == 0) {
            g_fsr = SDL_clamp(atoi(value), 0, 3);
        } else if (SDL_strcasecmp(key, "upscale_mode") == 0) {
            g_up_mode = SDL_clamp(atoi(value), 0, 3);
        } else if (SDL_strcasecmp(key, "scanlines") == 0) {
            g_scanlines = SDL_clamp(atoi(value), 0, 10);
        } else if (SDL_strcasecmp(key, "integer_scale") == 0) {
            g_integer_scale = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "brightness") == 0) {
            g_brightness = SDL_clamp(atoi(value), -10, 10);
        } else if (SDL_strcasecmp(key, "gamma") == 0) {
            g_gamma = SDL_clamp(atoi(value), -10, 10);
        } else if (SDL_strcasecmp(key, "saturation") == 0) {
            g_saturation = SDL_clamp(atoi(value), -10, 10);
        } else if (SDL_strcasecmp(key, "smooth_movies") == 0) {
            g_smooth_movies = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "debug") == 0) {
            g_debug = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "perf") == 0) {
            g_perf = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "log") == 0) {
            g_log = log_bits(value);
        } else if (SDL_strcasecmp(key, "deadzone") == 0) {
            g_deadzone = SDL_clamp(atoi(value), 0, 32767);
        } else if (SDL_strcasecmp(key, "rumble") == 0) {
            g_rumble = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "render_scale") == 0) {
            g_res_scale = SDL_clamp(atoi(value), 1, 8);
            s_res_set = 1;
        } else if (SDL_strcasecmp(key, "inactive_window") == 0) {
            g_inactive_window = SDL_clamp(atoi(value), 0, 2);
        } else if (SDL_strcasecmp(key, "fast_text") == 0) {
            g_fast_text = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "extra_packs") == 0) {
            g_extra_packs = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "fast_travel") == 0) {
            g_fast_travel = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "map_objective") == 0) {
            g_map_objective = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "journal") == 0) {
            g_journal = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "bladegarurumon") == 0) {
            g_bladegarurumon = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "custom_digimons") == 0) {
            g_custom_digimons = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "custom_agumon") == 0) {
            g_custom_agumon = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "custom_veemon") == 0) {
            g_custom_veemon = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "field_model3d") == 0) {
            g_field_model3d = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "field_npc3d") == 0) {
            g_field_npc3d = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "f3d_scale") == 0) {
            g_f3d_scale = atoi(value);
        } else if (SDL_strcasecmp(key, "f3d_pitch") == 0) {
            g_f3d_pitch = atoi(value);
        } else if (SDL_strcasecmp(key, "f3d_yaw") == 0) {
            g_f3d_yaw = atoi(value);
        } else if (SDL_strcasecmp(key, "f3d_ground") == 0) {
            g_f3d_ground = atoi(value);
        } else if (SDL_strcasecmp(key, "ui_theme") == 0) { /* the HD interface's theme folder in data/ui; "classic": the game's own */
            SDL_strlcpy(theme, value, sizeof theme);
        } else if (SDL_strcasecmp(key, "dv_indicator") == 0) {
            g_dv_indicator = SDL_clamp(atoi(value), 0, 2);
        } else if (SDL_strcasecmp(key, "ui_live") == 0) { /* the UI Studio's live link: shows its theme, gives it the bindings' values */
            g_ui_live = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "hd_ui") == 0) {
            hd = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "full_exp_share") == 0) {
            g_full_exp_share = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "scan_enemy") == 0) {
            g_scan_enemy = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "blast_per_turn") == 0) {
            g_blast_per_turn = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "dv_exp_share") == 0) {
            g_dv_exp_share = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "technique_visuals") == 0) {
            g_technique_visuals = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "sober_disk_shops") == 0) {
            g_sober_disk_shops = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "battle_form_name") == 0) {
            g_battle_form_name = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "fix_equip_stacking") == 0) {
            g_fix_equip_stacking = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "menu_wrap") == 0) {
            g_menu_wrap = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "ff_menu_speed") == 0) {
            g_ff_menu_speed = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "skip_press_start") == 0) {
            g_skip_press_start = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "skip_scenes") == 0) {
            g_skip_scenes = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "game_language") == 0) {
            g_game_language = 0;
            for (int i = 0; i < (int)SDL_arraysize(GAME_LANG_KEYS); i++) {
                if (SDL_strcasecmp(value, GAME_LANG_KEYS[i]) == 0) {
                    g_game_language = i;
                    break;
                }
            }
        } else if (SDL_strcasecmp(key, "heal_on_levelup") == 0) {
            g_heal_on_levelup = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "save_anywhere") == 0) {
            g_save_anywhere = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "custom_effects") == 0) {
            g_custom_effects = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "custom_sounds") == 0) {
            g_custom_sounds = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "custom_scripts") == 0) {
            g_custom_scripts = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "fps") == 0) {
            s_fps60 = atoi(value) == 60;
        } else if (SDL_strcasecmp(key, "icons") == 0) {
            for (int i = 0; i < ICONS_COUNT; i++) {
                if (SDL_strcasecmp(value, ICON_NAMES[i]) == 0) {
                    g_icons = i;
                }
            }
        } else {
            pad_bind_ini(key, value);
        }
    }
    fclose(f);
    /* hd_ui = 0 is the original whatever ui_theme says; = 1 brings up ui_theme, or "hd"; alone, ui_theme decides */
    if (theme[0] && SDL_strcmp(theme, "classic") != 0) {
        SDL_strlcpy(g_ui_theme_choice, theme, sizeof g_ui_theme_choice);
    }
    if (!data_only && (hd >= 0 || theme[0])) {
        SDL_strlcpy(g_ui_theme, hd == 0 ? "classic" : theme[0] && (hd < 0 || SDL_strcmp(theme, "classic") != 0) ? theme : "hd", sizeof g_ui_theme);
    }
}

/* No game yet: the launcher, next to the exe, reads the disc. Not if it started this very run, which would loop. */
static int open_launcher(void) {
    char path[1100];
    const char *args[] = {path, NULL};
    SDL_Process *launcher;

    if (getenv("DW3_FROM_LAUNCHER") != NULL) {
        return 0;
    }
    snprintf(path, sizeof path, "%sdw3launcher.exe", SDL_GetBasePath());
    launcher = SDL_GetPathInfo(path, NULL) ? SDL_CreateProcess(args, false) : NULL;
    if (launcher == NULL) {
        return 0;
    }
    SDL_DestroyProcess(launcher); /* it goes on by itself */
    return 1;
}

void *native_must(void *p, const char *what) {
    if (p == NULL) {
        char text[200];

        snprintf(text, sizeof text, "Out of memory (%s). The game can't go on; close other programs and start it again.", what);
        LOG("%s", text);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Digimon World 2003", text, NULL);
        exit(1);
    }
    return p;
}

static void ui_print_line(const char *s) {
    puts(s);
}

/* --check-mods: what the loader makes of each folder of data/mods/digimon, as the game and the launcher get it from native_mods_report,
   then the script mods and the species mods (data/mods/species). The exit code is how many were rejected */
static int check_mods_cli(void) {
    static const char *const STATUS[] = {"loaded", "disabled", "REJECTED", "skipped"};
    int n, dropped, bad = 0;
    const NativeModReport *r = native_mods_report(&n, &dropped);

    for (int i = 0; i < n; i++) {
        bad += r[i].status == NATIVE_MOD_REJECTED;
        printf("%-9s %-24s %s", STATUS[r[i].status], r[i].folder, r[i].name);
        if (r[i].status == NATIVE_MOD_LOADED || r[i].status == NATIVE_MOD_DISABLED) {
            printf(" (id %d, model %d%s%s)", r[i].id, r[i].fid, r[i].uid[0] ? ", uid " : "", r[i].uid);
        }
        printf("\n");
        if (r[i].reason[0]) {
            printf("          why: %s\n", r[i].reason);
        }
        if (r[i].warnings[0]) {
            printf("          warning: %s\n", r[i].warnings);
        }
    }
    if (dropped > 0) {
        printf("%d more folders are not listed here (the report's room is %d)\n", dropped, NATIVE_MOD_REPORTS);
    }
    printf("%d folders, %d rejected\n", n + dropped, bad);
    bad += native_scripts_check();
    bad += native_species_check();
    fflush(stdout);
    return bad;
}

int main(int argc, char **argv) {
    const char *env = getenv("DW3_DATA");

    char exe[1100];

    install_crash_handler();
    read_ini(1);
    if (env != NULL) {
        snprintf(s_data, sizeof s_data, "%s", env);
    } else if (s_data[0] == 0) {
        /* data/ next to the exe, or native/data from native/build */
        snprintf(s_data, sizeof s_data, "%s../data/SLES_039.36", SDL_GetBasePath());
        snprintf(s_data, sizeof s_data, SDL_GetPathInfo(s_data, NULL) ? "%s../data" : "%sdata", SDL_GetBasePath());
    }
    if (argc == 3 && SDL_strcmp(argv[1], "--extract") == 0) {
        int e = native_extract(argv[2], s_data, NULL);
        LOG("%s", e ? native_extract_error(e) : "OK");
        return e;
    }
    /* the first run reads the player's disc; then the game's tables, before
       anything touches the game's variables (fill.c) */
    snprintf(exe, sizeof exe, "%s/SLES_039.36", s_data);
    if (!SDL_GetPathInfo(exe, NULL)) {
        LOG("no game in %s", s_data);
        if (argc > 1) {
            return 1;
        }
        if (open_launcher()) {
            return 0;
        }
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Digimon World 2003",
                                 "The game's data isn't there yet. Open dw3launcher.exe to read your disc, "
                                 "or run: dw2003 --extract IMAGE", NULL);
        return 1;
    }
    if (!native_fill(s_data)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Digimon World 2003",
                                 "The game's data doesn't match this version of the port. Delete the data folder "
                                 "and start the game again to read your disc anew.", NULL);
        return 1;
    }
    int technique_archives_ready = native_prepare_launch_archives();
    if (argc == 2 && SDL_strcmp(argv[1], "--prepare-techniques") == 0) {
        return technique_archives_ready ? 0 : 1;
    }
    if (argc == 2 && SDL_strcmp(argv[1], "--dump-ui-bindings") == 0) { /* what a theme may bind to: name, type, range, what it is (tab separated) */
        static char list[1 << 16];

        ui_game_dump_bindings(list, sizeof list);
        fputs(list, stdout);
        return 0;
    }
    if (argc == 3 && SDL_strcmp(argv[1], "--check-ui") == 0) { /* a theme folder read and checked as the game would; the exit code is its error count */
        return ui_game_check(argv[2], ui_print_line) != 0;
    }
    native_mods_load(); /* data/mods/digimon/<name>/digimon.json, before the tables take them */
    if (argc == 2 && SDL_strcmp(argv[1], "--check-mods") == 0) {
        return check_mods_cli();
    }
    native_tables_alloc(native_mods_count()); /* DIGIMON_DATA and TECHS with room for them */
    native_bladegarurumon_setup(); /* the game's tables as read, then its own */
    native_mods_setup();
    native_snapshot_overlays();
    native_fast_travel_setup(); /* the stages' doors, their variables put back */
    read_ini(0);
    native_visual_load();
    NTSC_MODE = s_fps60; /* the game's own 60 Hz mode, set before it boots */
    if (getenv("DW3_LOG") != NULL) {
        g_log = log_bits(getenv("DW3_LOG"));
    }
#ifdef _WIN64
    /* x64 experiment: the 64-bit image is bigger and the overlay areas land past 16 MB; they hold files' data, which
       no ordering table points at: only the heap (the primitives) has to be reachable by a 24-bit tag */
    if ((uintptr_t)HEAP_BASE + NATIVE_HEAP_SIZE > 0x01000000) {
#else
    if ((uintptr_t)STAGE_VRAM + 512 * 1024 > 0x01000000 || (uintptr_t)OVERLAY_VRAM + 512 * 1024 > 0x01000000 ||
        (uintptr_t)HEAP_BASE + NATIVE_HEAP_SIZE > 0x01000000) {
#endif
        LOG("the game's memory is above 16 MB: the GPU's 24-bit tags can't reach it");
        return 1;
    }
    if ((argc == 3 || argc == 4) && SDL_strcmp(argv[1], "--render-sounds") == 0 && native_render_parse(argv[2], argc == 4 ? argv[3] : "") == 0) {
        LOG("--render-sounds DIR 28,0x2A: no sound index (0 to 0x59) in the list");
        return 1;
    }
    if (argc == 3 && SDL_strcmp(argv[1], "--dump-stages") == 0) {
        return stage_dump(argv[2]);
    }
    if (argc == 2 && SDL_strcmp(argv[1], "--postcards") == 0) {
        return postcards_make();
    }
    postcards_start();
    for (int i = 1; i + 1 < argc; i++) {
        if (SDL_strcmp(argv[i], "--field") == 0) {
            g_field_mode = SDL_atoi(argv[++i]);
#ifdef MENU_EDITOR
        } else if (SDL_strcmp(argv[i], "--menu") == 0) { /* the menu editor opens a menu straight away: lab */
            g_field_mode = SDL_strcmp(argv[++i], "lab") == 0 ? 0xD00 : 0;
#endif
        } else if (SDL_strcmp(argv[i], "--arg") == 0) {
            g_field_arg = (int)SDL_strtol(argv[++i], NULL, 0);
        } else if (SDL_strcmp(argv[i], "--event") == 0 && i + 1 < argc) {
            g_field_event = (int)SDL_strtol(argv[++i], NULL, 0);
        } else if (SDL_strcmp(argv[i], "--at") == 0) {
            SDL_sscanf(argv[++i], "%d,%d", &g_field_at_x, &g_field_at_y);
        } else if (SDL_strcmp(argv[i], "--party") == 0 && i + 1 < argc) {
            g_field_party = SDL_clamp(SDL_atoi(argv[++i]), 0, 2);
        } else if (SDL_strcmp(argv[i], "--give") == 0) {
            g_give_form = (int)SDL_strtol(argv[++i], NULL, 0);
        } else if (SDL_strcmp(argv[i], "--progress") == 0) {
            g_field_progress = (int)SDL_strtol(argv[++i], NULL, 0);
        } else if (SDL_strcmp(argv[i], "--set") == 0 && g_field_set_count < 64) {
            int *s = g_field_sets[g_field_set_count];
            if (SDL_sscanf(argv[++i], "%x=%d", &s[0], &s[1]) == 2) {
                g_field_set_count++;
            }
        }
    }
#ifdef MENU_EDITOR
    if (g_field_mode == 0) {
        g_field_mode = 0xD00; /* always a menu: the lab, unless --menu says another */
    }
#endif
    if (s_scale == 0) {
        /* the biggest whole multiple of 320x240 that fits the screen, title bar
           and taskbar aside: the PSX's pixels even; the 3D as fine, up to 4x */
        SDL_Rect usable = {0, 0, 960, 720};

        SDL_InitSubSystem(SDL_INIT_VIDEO);
        SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable);
        s_scale = SDL_max(1, SDL_min(usable.w / (g_widescreen ? 427 : 320), (usable.h - 40) / 240));
        if (!s_res_set) {
            g_res_scale = SDL_min(s_scale, 4);
        }
    }
    if (!load_boot_image() || !video_init(s_scale, s_fullscreen)) {
        return 1;
    }
    return psx_main();
}

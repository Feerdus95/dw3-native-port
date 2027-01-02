/* Entry point: the window, the game's data, then the game's own main()
   (renamed psx_main), which never returns. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdarg.h>
#include <stdlib.h>
#include "platform.h"
#include "launch_slots.h"
#include "mod_say.h"
#include "model_pics.h"
#include "ui_game.h"
#include "rando.h"
#include "../include/native.h"
#include "../include/native_tag.h"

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
   bladegarurumon = 0/1, rules = default/rebalance/default_elements/rebalance_elements, full_exp_share = 0/1, dv_exp_share = 0/1, blast_per_turn = 0/1, blast_manual = 0/1, scan_enemy = 0/1, technique_visuals = 0/1, sober_disk_shops = 0/1 (Items while confused), heal_on_levelup = 0/1, skip_press_start = 0/1, skip_scenes = 0/1, ff_menu_speed = 0/1, menu_wrap = 0/1, battle_form_name = 0/1, fix_equip_stacking = 0/1, fix_original_bugs = 0/1, save_anywhere = 0/1, soft_shadows = 0/1, true_color = 0/1, perspective = 0/1,
   smooth_3d = 0/1, gpu_models = 0/1, battle_shadows = 0/1, battle_sky = 0/1, widescreen = 0/1,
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
    const char *own = getenv("DW3_INI"); /* tools/replay.py: the options of its runs, not the player's */
    FILE *f;

    snprintf(path, sizeof path, own != NULL ? "%s" : "%snative.ini", own != NULL ? own : SDL_GetBasePath());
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
            native_rando_ini(key, value); /* its tables are made before the rest is read */
            if (SDL_strcasecmp(key, "rules") == 0 || SDL_strcasecmp(key, "extra_elements") == 0) {
                option_read(key, value); /* and what the rules change in them (native_rules_start) */
            }
            continue;
        } else if (SDL_strcasecmp(key, "fullscreen") == 0) {
            s_fullscreen = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "scale") == 0 && atoi(value) >= 1) {
            s_scale = atoi(value);
        } else if (SDL_strcasecmp(key, "fps") == 0) {
            s_fps60 = atoi(value) == 60;
        } else if (SDL_strcasecmp(key, "ui_theme") == 0) { /* the interface's theme folder in data/ui; "classic": the game's own */
            SDL_strlcpy(theme, value, sizeof theme);
        } else if (SDL_strcasecmp(key, "ui_live") == 0) { /* the UI Studio's live link: shows its theme, gives it the bindings' values */
            g_ui_live = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "debug") == 0) {
            g_debug = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "perf") == 0) {
            g_perf = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "visual_random") == 0) {
            g_visual_random = atoi(value) != 0;
        } else if (SDL_strcasecmp(key, "log") == 0) {
            g_log = log_bits(value);
        } else if (SDL_strcasecmp(key, "f3d_scale") == 0) {
            g_f3d_scale = atoi(value);
        } else if (SDL_strcasecmp(key, "f3d_pitch") == 0) {
            g_f3d_pitch = atoi(value);
        } else if (SDL_strcasecmp(key, "f3d_yaw") == 0) {
            g_f3d_yaw = atoi(value);
        } else if (SDL_strcasecmp(key, "f3d_ground") == 0) {
            g_f3d_ground = atoi(value);
        } else if (option_read(key, value)) { /* the rest of the options: options.def */
            s_res_set |= SDL_strcasecmp(key, "render_scale") == 0;
        } else {
            pad_bind_ini(key, value);
        }
    }
    fclose(f);
    if (!data_only && theme[0]) {
        SDL_strlcpy(g_ui_theme, theme, sizeof g_ui_theme);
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
   then every other folder of data/mods. The exit code is how many were rejected */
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
    mod_say_keep();
    bad += native_sounds_check();
    bad += native_scripts_check();
    bad += native_species_check();
    bad += native_equipment_load(1);
    bad += native_model_pics_load(1);
    bad += native_effects_check();
    bad += native_sprites_check();
    bad += native_stages_check();
    bad += native_props_check();
    bad += native_battles_load(1);
    bad += native_loose_check();
    printf("%d rejected in all\n", bad);
    fflush(stdout);
    return bad;
}

int main(int argc, char **argv) {
    const char *env = getenv("DW3_DATA");

    char exe[1100];

    install_crash_handler();
    SDL_GetTicks(); /* SDL's clock starts at its first call: perf_mark's times count from here */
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
    if ((argc == 2 || argc == 3) && SDL_strcmp(argv[1], "--export-sprites") == 0) {
        int n = native_export_sprites(argc == 3 ? argv[2] : NULL);

        printf("%d sheets in %s/sprite_sheets\n", n, data_dir());
        return n == 0;
    }
    if ((argc == 2 || argc == 3) && SDL_strcmp(argv[1], "--export-models") == 0) {
        int n = native_export_models(argc == 3 ? argv[2] : NULL);

        printf("%d models in %s/model_sheets\n", n, data_dir());
        return n == 0;
    }
    if (argc == 2 && SDL_strcmp(argv[1], "--dump-equipment") == 0) { /* the disc's weapons, armour and accessories, as an equipment mod */
        native_equipment_dump();
        return 0;
    }
    native_battles_load(0); /* data/mods/battles.bin, before the randomizer's draws */
    native_mods_load(); /* data/mods/digimon/<name>/digimon.json, before the tables take them */
    if (argc == 2 && SDL_strcmp(argv[1], "--check-mods") == 0) {
        return check_mods_cli();
    }
    native_dnaforms_register(); /* Agunimon and AncientGreymon, after the folders' (dnaforms.c) */
    native_tables_alloc(native_mods_count()); /* DIGIMON_DATA and TECHS with room for them */
    native_bladegarurumon_setup(); /* the game's tables as read, then its own */
    native_mods_setup();
    native_dcb_setup();
    native_rules_apply(1); /* rules, over all of the above; the menu applies them again on a change */
#ifdef MENU_EDITOR
    native_rando_apply(1);
#else
    /* the tools that write out the game's own data see it as it is */
    native_rando_apply(argc > 1 && (SDL_strcmp(argv[1], "--dump-stages") == 0 || SDL_strcmp(argv[1], "--postcards") == 0 || SDL_strcmp(argv[1], "--render-sounds") == 0));
#endif
    native_equipment_load(0); /* after the randomizer: its draws go by the disc's items */
    native_snapshot_overlays();
    native_fast_travel_setup(); /* the stages' doors, their variables put back */
    native_rando_ready();
    if (argc == 2 && SDL_strcmp(argv[1], "--rando-spoiler") == 0) { /* the run's spoiler written, without the game */
        return !g_rando.on;
    }
    read_ini(0);
    native_visual_load();
    NTSC_MODE = s_fps60; /* the game's own 60 Hz mode, set before it boots */
    if (getenv("DW3_LOG") != NULL) {
        g_log = log_bits(getenv("DW3_LOG"));
    }
    /* the primitives are in the heap: an ordering table's links have to reach all of it (build.py checks it too) */
    if ((uintptr_t)HEAP_BASE + NATIVE_HEAP_SIZE - (uintptr_t)native_image > NATIVE_TAG_REACH) {
        LOG("the game's memory ends past the 64 MB the ordering tables' links reach");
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
    if (argc == 3 && SDL_strcmp(argv[1], "--menu-shot") == 0) {
        return menu_shot(argv[2]);
    }
    if (getenv("DW3_CARD") != NULL) { /* another card than the player's, for a run that may save (tools/replay.py) */
        g_card_base = getenv("DW3_CARD");
    }
    perf_log_start();
    perf_mark("the options, the mods and the game's tables read");
    gfx_early();
    native_bladegarurumon_prepare(); /* its model now, not in the first battle's transition */
    postcards_start();
    for (int i = 1; i < argc; i++) {
        if (SDL_strcmp(argv[i], "--dev-party") == 0) {
            extern int g_dev_party;

            g_dev_party = 1;
        }
    }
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
            i++; /* (not inside SDL_clamp, a macro that reads its argument more than once) */
            g_field_party = SDL_clamp(SDL_atoi(argv[i]), 0, 2);
        } else if (SDL_strcmp(argv[i], "--give") == 0) {
            g_give_form = (int)SDL_strtol(argv[++i], NULL, 0);
        } else if (SDL_strcmp(argv[i], "--tamer") == 0) {
            g_give_tamer = argv[++i];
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
    native_model_pics_load(0); /* (over the models as they are now: its own are made already) */
    perf_mark("the custom models, their textures and the postcards");
    if (!load_boot_image() || !video_init(s_scale, s_fullscreen)) {
        return 1;
    }
    perf_mark("the window and the renderer");
    readahead_start(data_dir()); /* (not before: the renderer's own files come first) */
    return psx_main();
}

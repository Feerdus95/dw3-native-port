/* The game's own Digimon with attacks of Digital Card Battle, a row each (platform/dcb_attacks.c): the Digimon, the file of its battle
   model (data/custom/<model>.bin stands for it, with the new motions and action scripts), its effect models (ids, and their files in
   data/mods, one an attack, and for Phoenixmon one more each: what plays over the target), the techniques it gets and the option
   that turns the row on (dcb_attacks.c's ON, in this order). None of the files is shipped: the launcher makes them from the
   player's own discs (launcher/wg_install.c, tools/dcbmods/install.py).
   The new techniques are signatures the Digimon's level gives, never kept in a save: their ids are past the Digimon mods', a row's
   after the row before it (native_dcb_tech), and the battle's menu and report add them (patches: tech_menu.c, report/partner.c).
   On its own, so that the game's files, the port's and the launcher's read the same table */
#ifndef NATIVE_DCB_H
#define NATIVE_DCB_H

#define NATIVE_WARGREYMON 0xD5 /* the Digimon's ids (DigimonData.id) */
#define NATIVE_PHOENIXMON 0x3B
enum { NATIVE_DCB_WARGREYMON, NATIVE_DCB_PHOENIXMON, NATIVE_DCB_COUNT }; /* the rows */
#define NATIVE_DCB_MOST 3  /* the most new techniques a row has */
#define NATIVE_DCB_TECHS 5 /* and all the rows' together: TECHS has room for them (engine/game/digimon.c, patched) */
#define NATIVE_DCB_KEEP (-1) /* a field left as the technique it is made from has it */

/* PROVISIONAL: the action scripts of Phoenixmon's attacks in its model's file. tools/dcbmods/phoenixmon.py writes them and has the
   last word: these must be its numbers (the disc's file has scripts 0-17) */
#define NATIVE_PHOENIXMON_SCRIPT_FLAME 18
#define NATIVE_PHOENIXMON_SCRIPT_FLARE 19
#define NATIVE_PHOENIXMON_SCRIPT_LIFE 20

typedef struct NativeDcbTech {
    const char *name;
    const char *help[5]; /* English, French, Italian, German, Spanish: letters, spaces, commas, stops, apostrophes and á é í ñ ó */
    short level;         /* the Digimon's level that gives it */
    short from;          /* the game's technique its entry is made from: its sprites and sounds, and what it does besides hitting */
    short script;        /* its action script in the model's file */
    short mp, power, icon, element; /* icon: 2 a physical attack, 3 a magic one (battle.h); element: 2 fire ... 8 dark, under 2 none */
    short element_power, family, sound, kind, accuracy, effect, effect_chance, effect_power, hits; /* or NATIVE_DCB_KEEP */
} NativeDcbTech;

typedef struct NativeDcb {
    short id, name_id;               /* the Digimon, and its name's string */
    short model;                     /* its battle model's file on the disc */
    short effect, effect_file, effects; /* the first effect model's id and file, and how many */
    short techs;                     /* the techniques it gets */
    short own;                       /* its signature in the game, when that one plays the new way too (0: it is left alone) */
    short own_element, own_element_power, own_power; /* and what it is then */
    const char *own_help[5];
    NativeDcbTech tech[NATIVE_DCB_MOST];
} NativeDcb;

#define DCB_K NATIVE_DCB_KEEP
static const NativeDcb NATIVE_DCB[NATIVE_DCB_COUNT] __attribute__((unused)) = {
    /* WarGreymon: Terra Force, which has no element in the game, is fire while the row is on (element 32 multiplies by about 1.6
       over the enemies' median resistance: the power gives that back, 480), and Dramon Cutter and Great Tornado are made from it */
    {.id = NATIVE_WARGREYMON, .name_id = 36, .model = 506, .effect = 460, .effect_file = 7130, .effects = 3, .techs = 2,
     .own = 88, .own_element = 2, .own_element_power = 32, .own_power = 300,
     .own_help = {"Hurl a huge sphere of fire.", "Lance une énorme boule de feu.", "Lancia un'enorme sfera di fuoco.",
                  "Wirft eine riesige Feuerkugel.", "Lanza una enorme esfera de fuego."},
     .tech = {
         /* claw waves. Family 11, the dragons': half again the damage, more critical hits (the Dramon Killers) */
         {.name = "Dramon Cutter",
          .help = {"Claws that tear dragons apart.", "Des griffes tueuses de dragons.", "Artigli che squarciano i draghi.",
                   "Klauen, die Drachen zerfetzen.", "Garras que destrozan dragones."},
          .level = 50, .from = 88, .script = 18, .mp = 70, .power = 360, .icon = 2, .element = 0,
          .element_power = DCB_K, .family = 11, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
         /* a drill of wind: 420 with its element. Sound 29 is the game's wind hits' */
         {.name = "Great Tornado",
          .help = {"Charge as a whirling tornado.", "Charge en tornade tournoyante.", "Carica roteando come un tornado.",
                   "Rast als Wirbelsturm ins Ziel.", "Embiste girando como un tornado."},
          .level = 70, .from = 88, .script = 19, .mp = 100, .power = 260, .icon = 2, .element = 5,
          .element_power = 32, .family = DCB_K, .sound = 29, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
     }},
    /* Phoenixmon: its signature in the game (technique 100, which heals) is left as it is, and these three join it, weakest first.
       Made from technique 78, a signature of fire magic. As in Digital Card Battle, Crimson Flame is the strong one (here Starlight
       Explosion, its other name: the game's own signature is called Crimson Flame already) and Life Force a
       weak hit that gives its user the HP it takes (the game's own drain: always, effect_chance 128, and all of the damage,
       effect_power 128). PROVISIONAL, the player's call: the levels (the game's signature comes at 90), the costs and the powers */
    {.id = NATIVE_PHOENIXMON, .name_id = 48, .model = 682, .effect = 463, .effect_file = 7133, .effects = 6, .techs = 3,
     .tech = {
         {.name = "Crimson Flare",
          .help = {"Searing light of crimson flames.", "Un éclat de feu pourpre ardent.", "Una vampata di luce scarlatta.",
                   "Ein Strahl aus purpurnem Feuer.", "Un destello de fuego abrasador."},
          .level = 50, .from = 78, .script = NATIVE_PHOENIXMON_SCRIPT_FLARE, .mp = 80, .power = 440, .icon = 3, .element = 2,
          .element_power = 48, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
         {.name = "Life Force",
          .help = {"Take the foe's HP as your own.", "Vole les PV de l'ennemi.", "Ruba gli HP del nemico.",
                   "Raubt dem Gegner seine HP.", "Roba los HP del rival."},
          .level = 70, .from = 78, .script = NATIVE_PHOENIXMON_SCRIPT_LIFE, .mp = 50, .power = 240, .icon = 3, .element = 1,
          .element_power = 0, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = 8, .effect_chance = 128, .effect_power = 128, .hits = DCB_K},
         {.name = "Starlight Explosion",
          .help = {"Scorch the foe in crimson fire.", "Embrase l'ennemi de feu pourpre.", "Avvolge il nemico nel fuoco.",
                   "Purpurrote Flammen aufs Ziel.", "Envuelve al rival en fuego rojo."},
          .level = 85, .from = 78, .script = NATIVE_PHOENIXMON_SCRIPT_FLAME, .mp = 110, .power = 600, .icon = 3, .element = 2,
          .element_power = 64, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
     }},
};
#undef DCB_K

#endif

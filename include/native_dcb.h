/* The game's own Digimon with attacks of Digital Card Battle, a row each (platform/dcb_attacks.c): the Digimon, the file of its battle
   model (data/custom/<model>.bin stands for it, with the new motions and action scripts), its effect models (ids, and their files in
   data/mods, one an attack, and past WarGreymon one more each: what plays over the target), the techniques it gets and the option
   that turns the row on (dcb_attacks.c's ON and options_list.h's rows, in this order). None of the files is shipped: the launcher makes them from the
   player's own discs (launcher/wg_install.c, tools/dcbmods/install.py).
   The new techniques are signatures the Digimon's level gives, never kept in a save: their ids are past the Digimon mods', a row's
   after the row before it (native_dcb_tech), and the battle's menu and report add them (patches: tech_menu.c, report/partner.c).
   On its own, so that the game's files, the port's and the launcher's read the same table */
#ifndef NATIVE_DCB_H
#define NATIVE_DCB_H

#define NATIVE_WARGREYMON 0xD5 /* the Digimon's ids (DigimonData.id) */
#define NATIVE_PHOENIXMON 0x3B
#define NATIVE_IMPERIALDRAMON 0x94 /* PROVISIONAL: the game's first, Dragon Mode (its row says) */
#define NATIVE_OMNIMON 0x96
#define NATIVE_METALGARURUMON 0xC4
#define NATIVE_SERAPHIMON 0xD6
#define NATIVE_ROSEMON 0x90
#define NATIVE_GRANKUWAGAMON 0xE6
#define NATIVE_DIABOROMON 0x97
enum { /* the rows */
    NATIVE_DCB_WARGREYMON, NATIVE_DCB_PHOENIXMON, NATIVE_DCB_IMPERIALDRAMON, NATIVE_DCB_OMNIMON, NATIVE_DCB_METALGARURUMON,
    NATIVE_DCB_SERAPHIMON, NATIVE_DCB_ROSEMON, NATIVE_DCB_GRANKUWAGAMON, NATIVE_DCB_DIABOROMON, NATIVE_DCB_COUNT
};
#define NATIVE_DCB_MOST 3   /* the most new techniques a row has */
#define NATIVE_DCB_TECHS 26 /* and all the rows' together: TECHS has room for them (engine/game/digimon.c, patched) */
#define NATIVE_DCB_KEEP (-1) /* a field left as the technique it is made from has it */
#define NATIVE_DCB_FIT 6400  /* the seven Megas' fit: tools/dcbmods/fximpact.py's LARGE is for a target that high */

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
    short fit;                       /* the height of the target its last three effects, the ones over what is hit, are made for: they
                                        are sized and placed for the one they hit (effect_model.c, patched). 0: left as they are made */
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
    /* The seven below: every model file of theirs has action scripts 0-17 on the disc, so the new ones are 18 (Digital Card Battle's
       circle attack), 19 (triangle) and 20 (cross), as Phoenixmon's, and each row has them weakest level first: triangle, cross, circle.
       PROVISIONAL, the player's call, all of it: the levels, costs and powers (a magic one 0.8 of the card's power, a physical one 0.56,
       as Phoenixmon's and WarGreymon's came out), the elements, and what the cross attack does besides hitting */
    /* Imperialdramon. PROVISIONAL, the row itself: the game has three (this one, Dragon Mode, 148; Imperialdramon-F, 359, file 849;
       Imperialdramon-P, 381, file 512) and this is the one whose attacks these are; tools/dcbmods/imperialdramon.py has the last word.
       Shining Blade, which has no power in Digital Card Battle and turns the foe's attack back, is a plain hit here: the game has no
       technique that answers one (effect 10 of Final Purification, 90, which it is made from, does nothing in the player's hands) */
    {.id = NATIVE_IMPERIALDRAMON, .name_id = 37, .model = 503, .effect = 469, .effect_file = 7139, .effects = 6, .fit = NATIVE_DCB_FIT, .techs = 3,
     .tech = {
         {.name = "Eternal Zeal",
          .help = {"A burst of undying fire.", "Un souffle de feu sans fin.", "Una vampata di fuoco eterno.",
                   "Ein Stoss aus ewigem Feuer.", "Una llamarada de fuego eterno."},
          .level = 50, .from = 78, .script = 19, .mp = 100, .power = 540, .icon = 3, .element = 2,
          .element_power = 48, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
         {.name = "Shining Blade",
          .help = {"A slash with a blade of light.", "Un coup de lame de lumière.", "Un fendente di lama di luce.",
                   "Ein Hieb mit der Lichtklinge.", "Un tajo con la espada de luz."},
          .level = 70, .from = 90, .script = 20, .mp = 60, .power = 300, .icon = 2, .element = 1,
          .element_power = DCB_K, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = 0, .effect_chance = 0, .effect_power = 0, .hits = DCB_K},
         {.name = "Mega Fire",
          .help = {"A colossal blast of fire.", "Une explosion de feu colossale.", "Un'esplosione di fuoco immensa.",
                   "Eine gewaltige Feuerexplosion.", "Una explosión de fuego colosal."},
          .level = 85, .from = 78, .script = 18, .mp = 140, .power = 780, .icon = 3, .element = 2,
          .element_power = 64, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
     }},
    /* Omnimon (the card's first printing: 960, 560 and no power). Garuru Cannon is made from Metal Wolf Claw (93, ice magic) and
       Double Shot, which turns the foe's attack back in Digital Card Battle, is two hits, the fire's and the ice's (the game's own
       effect 9 with a chance and a power of 1, as its techniques of several hits: each is rolled and does the damage of the power, so
       150 a hit for the 300 it had as one; tools/dcbmods/omnimon.py's TWICE has the first hit's tick in its script) */
    {.id = NATIVE_OMNIMON, .name_id = 49, .model = 604, .effect = 475, .effect_file = 7145, .effects = 6, .fit = NATIVE_DCB_FIT, .techs = 3,
     .tech = {
         {.name = "Garuru Cannon",
          .help = {"Fire a freezing cannon blast.", "Tire un obus de glace.", "Spara un colpo di ghiaccio.",
                   "Feuert eine eisige Kanonenkugel.", "Dispara un cañonazo helado."},
          .level = 50, .from = 93, .script = 19, .mp = 80, .power = 440, .icon = 3, .element = 4,
          .element_power = 48, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
         {.name = "Double Shot",
          .help = {"Fire both weapons at the foe.", "Tire avec ses deux armes.", "Spara con entrambe le armi.",
                   "Feuert aus beiden Waffen.", "Dispara con sus dos armas."},
          .level = 70, .from = 90, .script = 20, .mp = 60, .power = 150, .icon = 2, .element = 1,
          .element_power = DCB_K, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = 9, .effect_chance = 1, .effect_power = 1, .hits = 2},
         {.name = "Transcendent Sword",
          .help = {"Cleave the foe with Grey Sword.", "Tranche l'ennemi avec son épée.", "Fende il nemico con la spada.",
                   "Ein Schwerthieb spaltet das Ziel.", "Parte al rival con su espada."},
          .level = 85, .from = 88, .script = 18, .mp = 130, .power = 540, .icon = 2, .element = 1,
          .element_power = DCB_K, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
     }},
    /* MetalGarurumon. Its signature in the game is Metal Wolf Claw too (93, left as it is): PROVISIONAL, the player's call whether
       this one takes another name or the game's plays the new way (own, as WarGreymon's). Garuru Tomahawk is made from Giga
       Destroyer (75, missiles) and Giga Cross Freezer, three times as strong against fire Digimon in Digital Card Battle, is a
       weak physical hit of ice with the most element power: what the target lacks in resistance to ice multiplies it */
    {.id = NATIVE_METALGARURUMON, .name_id = 41, .model = 550, .effect = 481, .effect_file = 7151, .effects = 6, .fit = NATIVE_DCB_FIT, .techs = 3,
     .tech = {
         {.name = "Garuru Tomahawk",
          .help = {"Launch a missile from the chest.", "Lance un missile de la poitrine.", "Lancia un missile dal petto.",
                   "Feuert eine Rakete aus der Brust.", "Lanza un misil desde el pecho."},
          .level = 50, .from = 75, .script = 19, .mp = 60, .power = 360, .icon = 3, .element = 7,
          .element_power = 48, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
         {.name = "Giga Cross Freezer",
          .help = {"A salvo of freezing missiles.", "Une salve de missiles glacés.", "Una salva di missili gelidi.",
                   "Eine Salve eisiger Raketen.", "Una salva de misiles helados."},
          .level = 70, .from = 88, .script = 20, .mp = 50, .power = 160, .icon = 2, .element = 4,
          .element_power = 64, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
         {.name = "Metal Wolf Claw",
          .help = {"Breath that freezes all it hits.", "Un souffle glacial qui fige tout.", "Un soffio che congela tutto.",
                   "Ein Atem, der alles gefriert.", "Un aliento que lo congela todo."},
          .level = 85, .from = 93, .script = 18, .mp = 110, .power = 560, .icon = 3, .element = 4,
          .element_power = 64, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
     }},
    /* Seraphimon. The game has no element of light: the magic ones have none, and Divine Breaker, three times as strong against
       Darkness Digimon in Digital Card Battle, has the family of the game's own Seven Heavens (3: half again against evil Digimon) */
    {.id = NATIVE_SERAPHIMON, .name_id = 40, .model = 1104, .effect = 487, .effect_file = 7157, .effects = 6, .fit = NATIVE_DCB_FIT, .techs = 3,
     .tech = {
         {.name = "Rising Halo",
          .help = {"A ring of holy light rises.", "Un anneau sacré monte au ciel.", "Un anello di luce sacra.",
                   "Ein Ring aus heiligem Licht.", "Un anillo de luz sagrada."},
          .level = 50, .from = 78, .script = 19, .mp = 70, .power = 400, .icon = 3, .element = 1,
          .element_power = 0, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
         {.name = "Divine Breaker",
          .help = {"Holy blow. Strong against evil.", "Coup sacré, fort contre le mal.", "Colpo sacro, duro contro il male.",
                   "Heiliger Hieb gegen das Finstere.", "Golpe sagrado contra el mal."},
          .level = 70, .from = 88, .script = 20, .mp = 60, .power = 240, .icon = 2, .element = 1,
          .element_power = DCB_K, .family = 3, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
         {.name = "Seventh Heaven",
          .help = {"Seven spheres of holy light.", "Sept orbes d'un éclat sacré.", "Sette sfere di luce sacra.",
                   "Sieben Kugeln heiligen Lichts.", "Siete esferas de luz sagrada."},
          .level = 85, .from = 78, .script = 18, .mp = 130, .power = 720, .icon = 3, .element = 1,
          .element_power = 0, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
     }},
    /* Rosemon. Its signature in the game is Thorn Whipping too (94, which poisons; left as it is): PROVISIONAL, the player's call
       as MetalGarurumon's. Fascination gives its user the HP it takes, as Phoenixmon's Life Force (the card's Eat-up HP) */
    {.id = NATIVE_ROSEMON, .name_id = 42, .model = 1739, .effect = 493, .effect_file = 7163, .effects = 6, .fit = NATIVE_DCB_FIT, .techs = 3,
     .tech = {
         {.name = "Rose Spear",
          .help = {"Pierce the foe with a thorn.", "Transperce l'ennemi d'une épine.", "Trafigge il nemico con una spina.",
                   "Durchbohrt das Ziel mit Dornen.", "Perfora al rival con una espina."},
          .level = 50, .from = 88, .script = 19, .mp = 60, .power = 260, .icon = 2, .element = 1,
          .element_power = DCB_K, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
         {.name = "Fascination",
          .help = {"Charm the foe and take its HP.", "Charme l'ennemi et vole ses PV.", "Incanta il nemico e ne ruba HP.",
                   "Bezaubert und raubt dem Ziel HP.", "Hechiza al rival y roba sus HP."},
          .level = 70, .from = 78, .script = 20, .mp = 60, .power = 280, .icon = 3, .element = 1,
          .element_power = 0, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = 8, .effect_chance = 128, .effect_power = 128, .hits = DCB_K},
         {.name = "Thorn Whipping",
          .help = {"Lash the foe with a thorn whip.", "Fouette l'ennemi avec des épines.", "Frusta il nemico con le spine.",
                   "Peitscht das Ziel mit Dornen.", "Azota al rival con un látigo."},
          .level = 85, .from = 88, .script = 18, .mp = 100, .power = 400, .icon = 2, .element = 1,
          .element_power = DCB_K, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
     }},
    /* GranKuwagamon. Its card has no effect: Z Black Hole is a plain hit. The dark ones are made from Cable Crusher (104) */
    {.id = NATIVE_GRANKUWAGAMON, .name_id = 47, .model = 508, .effect = 499, .effect_file = 7169, .effects = 6, .fit = NATIVE_DCB_FIT, .techs = 3,
     .tech = {
         {.name = "Grand Darkness",
          .help = {"Engulf the foe in deep darkness.", "Plonge l'ennemi dans la nuit.", "Avvolge il nemico nelle tenebre.",
                   "Tiefe Finsternis auf das Ziel.", "Hunde al rival en la oscuridad."},
          .level = 50, .from = 104, .script = 19, .mp = 100, .power = 560, .icon = 3, .element = 8,
          .element_power = 48, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
         {.name = "Z Black Hole",
          .help = {"A black hole swallows the foe.", "Un trou noir avale l'ennemi.", "Un buco nero inghiotte il nemico.",
                   "Schwarzes Loch schluckt das Ziel.", "Un agujero negro traga al rival."},
          .level = 70, .from = 104, .script = 20, .mp = 90, .power = 480, .icon = 3, .element = 8,
          .element_power = 64, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
         {.name = "X-Scissor Claw",
          .help = {"Giant pincers cross and cut.", "Ses pinces tranchent en croix.", "Le chele tagliano a croce.",
                   "Die Zangen schneiden im Kreuz.", "Sus pinzas cortan en cruz."},
          .level = 85, .from = 88, .script = 18, .mp = 110, .power = 440, .icon = 2, .element = 1,
          .element_power = DCB_K, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
     }},
    /* Diaboromon. Lost Paradise has no power in Digital Card Battle: its card's Crash hits with all of the user's HP and leaves it
       with 10, which the game has nothing like. PROVISIONAL, the nearest all or nothing: a weak hit that may knock the target out
       (effect 6, as Dimension Scissors and Gate of Destiny, 80 in 128 before the target's resistance), and dear */
    {.id = NATIVE_DIABOROMON, .name_id = 52, .model = 1057, .effect = 505, .effect_file = 7175, .effects = 6, .fit = NATIVE_DCB_FIT, .techs = 3,
     .tech = {
         {.name = "Tentacle Bug",
          .help = {"Lash out with stretching arms.", "Frappe de ses bras extensibles.", "Colpisce con braccia allungabili.",
                   "Hieb mit dehnbaren Armen.", "Golpea con brazos que se estiran."},
          .level = 50, .from = 88, .script = 19, .mp = 100, .power = 400, .icon = 2, .element = 1,
          .element_power = DCB_K, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
         {.name = "Lost Paradise",
          .help = {"A blast that may fell the foe.", "Une explosion qui peut terrasser.", "Scoppio che abbatte il nemico.",
                   "Explosion, die das Ziel umwirft.", "Estallido que derriba al rival."},
          .level = 70, .from = 104, .script = 20, .mp = 150, .power = 300, .icon = 3, .element = 8,
          .element_power = 64, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = 6, .effect_chance = 80, .effect_power = DCB_K, .hits = DCB_K},
         {.name = "Inferno Missile",
          .help = {"A barrage of infernal missiles.", "Une pluie de missiles infernaux.", "Una pioggia di missili infernali.",
                   "Ein Hagel infernaler Raketen.", "Una lluvia de misiles infernales."},
          .level = 85, .from = 104, .script = 18, .mp = 140, .power = 780, .icon = 3, .element = 8,
          .element_power = 64, .family = DCB_K, .sound = DCB_K, .kind = DCB_K, .accuracy = DCB_K, .effect = DCB_K, .effect_chance = DCB_K, .effect_power = DCB_K, .hits = DCB_K},
     }},
};
#undef DCB_K

#endif

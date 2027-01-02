# Making mods

Everything a mod changes goes in `data/mods/`, next to the game read from your disc, and never over it: take the file out and the game is as
it was. This page has a section for each folder, with an example that works as it is written.

| Where | What it changes | Read | Turned off |
|---|---|---|---|
| [`NNNN.bin`](#files-of-the-disc-nnnnbin) | any file of the disc | when the game asks for it | take it out |
| [`digimon/`](#digimon) | adds Digimon | at start | `"enabled": false` |
| [`models/`](#models-png-textures-and-materials) | the textures of the fight models, with relief, shine and light | at start | `"enabled": false` |
| [`effects/`](#effects) | the pictures and the sound of the battle effects | at start | *Custom effects*, *Custom sounds*; `"active": 0` |
| [`sounds/`](#sounds) | the battle sounds, and new ones for the scripts | at start | *Custom sounds* |
| [`scripts/`](#scripts) | what a fighter does in each of its moves | at start | *Custom scripts* |
| [`species/`](#species) | attribute, element and weaknesses | at start | `"enabled": false` |
| [`equipment/`](#equipment) | weapons, armour and accessories | at start | `"enabled": false` |
| [`battles.bin`](#battles) | the enemies of every battle | at start | take it out |
| [`sprites/`](#sprites) | the characters of the field | as each appears | take it out; *Junior's skin* |
| [`stages/`, `characters.json`](#stages-and-charactersjson) | the maps of the field and who is in them | as each map starts | take it out |
| [`fightstages/`](#fight-stages) | plants, leaves and objects of the fight stages | as each fight starts | take it out |

## Before you share one

```
dw2003.exe --check-mods > mods.txt
```

It reads every folder as the game does, without opening it, and writes a line for each thing: `loaded`, `disabled`, `skipped` (nothing reads
that name) or `REJECTED`, with why under it. The exit code is how many were rejected. What is rejected is left out whole and the game plays its own.

The files are JSON in UTF-8: numbers, texts, `true` / `false`, lists and objects, and a name can't be twice in an object. A comma before the closing bracket is let by. All of
them take `"schema_version": 1`, which is also what a file without it is. A number other than 1 belongs to a newer port and is refused.
The pictures are PNG and the sounds WAV.

Don't share what comes out of the game's disc, or another game's: a repainted texture or a converted model still has it inside.

## Files of the disc: `NNNN.bin`

`data/mods/0151.bin` is read in place of file 151 of the disc, whole. The number has 4 digits (`0112.bin`, not `112.bin`); from 3000 on
they are files the disc doesn't have, for the mods below to name. It wins over the port's own models (`data/custom`). With RETRAD as the language, its texts go before both.
An empty file counts as none. `fid` in the rest of this page is this number.

### One-piece skins (`DWSK`)

A fighter's file may carry its body as one mesh whose points follow up to 4 bones, and not a piece for each bone. It is for whoever writes an
exporter. All numbers are little-endian. After the model's list of bones (`u32` texture entry, `u32` bones, then parent, mesh and keys of each) goes
`"DWSK"` and a `u32`, the entry of the file that holds the skin:

| At | Type | Version 1 | Version 2 adds |
|---|---|---|---|
| 0 | char[4] | `DWSK` | |
| 4 | u16 | version, 1 | 2 |
| 6 | u16 | bones, the model's without the root | |
| 8 | u16 | points | |
| 10 | u16 | chunks | |
| 12 | u16 | | entry of the file with the atlas |
| 14, 16 | u16 | | the atlas's width and height |
| 18, 20 | u16 | | where its blink frames begin: x, y |
| 22, 24 | u16 | | each blink frame's width and height |
| 26 | u16 | | 0 |

Then, from 12 in version 1 and 28 in version 2:

1. `s16 x, y, z` for each bone: its joint with the model at rest. Zeros up to a multiple of 4.
2. 20 bytes for each point: `s16` position (3), `s16` normal (3, 4096 is 1), `u8` bones (4, from 1 up), `u8` weights (4, they add up to 255; the first 0 ends them).
3. `u32` for each chunk: where it begins, from the start of the entry.
4. Each chunk: `u16` points (256 at most), `u16` where its commands begin (from the start of the chunk), `u16` the number of each of its points.
   A normal has its point's number in the chunk.

The commands are a mesh's of the game, a byte each, with what follows it:

| Byte | What it does |
|---|---|
| `80`, `81` | triangles, quads |
| `90`, `91` | without, with texture |
| `C0`, `C1` | without, with light |
| `D0`, `D1` | one normal a polygon, one a corner |
| `E0`; `E1` to `E4` | opaque; half and half, added, taken away, a quarter added |
| `01` + 6 | texture: u, page (64ths of VRAM), v, CLUT x, CLUT y, depth (0: 16 colours) |
| `02` + 3 | colour: red, green, blue |
| `00` | a polygon: its points, its normals when lit, u and v of each corner when textured |
| `FF` | the end |

In version 2, after the `FF` (and a zero if the place is odd) go `u16` u and v of each corner, in pixels of the atlas. The atlas's entry is its pixels of 4 bits, the left one in
the low half, and then its 16 colours of 15 bits; colour 0 is clear.

## Digimon

Any folder `data/mods/digimon/<name>/` with a `digimon.json` adds one more Digimon partners can digivolve into (up to 1000 at once). It is on while its model, `data/mods/<fid>.bin`, is there. The
model comes from a converter (the model viewer's DW2 tab makes both files), or it is yours.

<!-- mods/digimon/example/digimon.json -->
```json
{
  "schema_version": 1,
  "uid": "someone/examplemon",
  "author": "someone",
  "version": "1.0",
  "name": "Examplemon",
  "fid": 7900,
  "subs": [40, 0, 41],
  "like": 259,
  "template": 40,
  "hp_permille": 900, "mp_permille": 900,
  "stats": [50, 20, 20, 15, 55],
  "resists": [80, 0, 55, 35, 35, 35, 35],
  "status": [20, 35, 10, 20, 30],
  "learn": [10, 25, 40, 50, 70, 85],
  "known": [30, 45, 60, 80, 99],
  "needs": [13, 40, 12, 40],
  "signatures": 1,
  "techs": [
    {"name": "Jab", "help": {"en": "Fire attack."}, "from": 137, "mp": 12, "power": 65, "element_power": 16, "script": 0},
    {"name": "Dash", "help": {"en": "Fire charge."}, "from": 138, "mp": 26, "power": 150, "element_power": 24, "script": 0},
    {"name": "Burst", "help": {"en": "Fire blast."}, "from": 139, "mp": 38, "power": 220, "element_power": 32, "script": 0},
    {"name": "Rocket", "help": {"en": "A rocket of fire."}, "from": 65, "mp": 60, "power": 300, "element_power": 48, "script": 0},
    {"name": "Fist", "help": {"en": "A fist of fire."}, "from": 65, "mp": 84, "power": 400, "element_power": 48, "script": 0},
    {"name": "Claw", "help": {"en": "Claws of fire."}, "from": 61, "mp": 110, "power": 450, "element_power": 48, "script": 0}
  ]
}
```

- `uid` (3 to 63 letters, digits, `.`, `_`, `/` or `-`; case doesn't matter): what a save knows the Digimon by, so it stays the same
  once the mod is shared. Without it one is made from `author` and `name` (with a warning): renaming either loses the Digimon in the saves.
  `id` is only for the first mods (472 to 475), whose saves knew them by it: kept as their identity, never to be changed once played;
  any other `id` is ignored. `name` (ASCII), `fid`, `subs` [skeleton, motions, effects], `like` (a
  model whose record gives it cameras and face: 259, ExVeemon), `template` (a Digimon of the game it starts from, 40: MetalGarurumon).
- `hp_permille`, `mp_permille`, `stats` [strength, defense, spirit, wisdom, speed], `resists` [fire, water, ice, wind, thunder, machine, dark],
  `status`, `learn` (the six levels it learns techniques), `known`, `needs` [Digimon, level, Digimon, level]: what a partner needs to learn it.
- `techs`: six of `{name, help {en, fr, it, de, es}, from, mp, power, element_power, element, script}`; `from` is a technique of the
  game whose sprites and sounds it takes. `signatures`: how many of the last skills are signatures.
- Optional: `pair` (`{ids [a, b], element, element_power, shift, scripts [3], motions [3]}`: a pair that fuses into it in the Tag menu),
  `effects` (`[[effect id, fid], ...]` models of its techniques), `tired`, `portrait_dz`, `face`.

Two mods with the same identity (`uid` or `id`), the same fusion pair or the same effect id are all left out: none wins by the order of the folders.

## Models: PNG textures and materials

A fight model's texture as a PNG, up to 8 times as big as the disc's, and how its surface takes the light. The mesh and its moves stay as they are.

1. `dw2003.exe --export-models` writes `data/model_sheets/<file>/` for every fight model, with `color.png` and its `model.json` (`--export-models 1057`, one alone).
2. Copy the folder you want into `data/mods/models/`. Repaint or enlarge `color.png`, and set `scale` to how many times as big it is.
3. Start the game.

<!-- mods/models/1057/model.json -->
```json
{
  "schema_version": 1,
  "model": "972724EE",
  "scale": 2,
  "color": "color.png",
  "normal": "normal.png",
  "shine": "shine.png",
  "glow": "glow.png",
  "filter": "smooth"
}
```

- `model`: the mesh the picture was painted for, as the export writes it. When the model's file is another (a mod's `1057.bin` with other polygons) the picture is left out and
  `--check-mods` gives the number it has now. Moving the points alone doesn't change it.
- `scale`: 1 to 8, whole. Every PNG of the folder is 256 x 256 times this (a `DWSK` 2 skin's, its atlas times this), and 4096 a side at most.
- `color`: clear where there is nothing. Where the game's texture is half clear the export writes an alpha of 128: keep it there.
- `normal`, `shine`, `glow`: each can be missing. `normal` is a relief map, green up (the OpenGL way), grey-blue `8080FF` where it is flat. In `shine`, red is how much it shines and
  green how rough it is, from a mirror at 0. `glow` is a colour added after the light, black for none. They need *Models by the graphics card* (`gpu_models`); a model with a relief or a shine is lit at each pixel whatever `pixel_light` says.
- `filter`: `smooth`, or `sharp` for square pixels seen from near.
- `palettes`: for the 17 models that use one place of the texture with two palettes. The export writes them, a picture for each: `[{"color": "color1.png", "cluts": [[0, 200]]}]`.
- `name`, `author`: for whoever reads the file.

The eyes are in the picture with their closed frames beside them, where the disc has them: paint them all. The first start after a PNG changes takes a little longer, as it is turned
once into `data/cache/models`.

## Effects

A battle's 2D effect from your own PNGs, in `data/mods/effects/<id>/`. Effect 2 is the Fight command's hit; the model viewer's Effects tab lists them all, and writes the folder for you.

<!-- mods/effects/2/effect.json -->
```json
{
  "frames": [["00.png", 2], ["01.png", 3]],
  "x": 0, "y": 0, "scale": 1,
  "blend": "alpha",
  "sound": {"file": "hit.wav", "volume": 1}
}
```

- Each PNG is the 320 x 240 screen around the effect's point, or a bigger one of the same shape for finer detail.
- `frames`: a PNG and its ticks of 1/60 s, on PAL too; 512 at most. Without the file, the PNGs play in the order of their names, 2 ticks each.
- `x`, `y`: moved by these pixels of the screen. `blend`: `alpha`, or `add` for glows.
- `sound`: a WAV of the folder, up to 10 s, in place of the game's hit sound; `volume` 0 to 4. A folder with only this needs no PNGs.
- `"active": 0` leaves the folder out.

A critical hit's go in `critical/` inside the folder; without it the others play. A level's go in `rookie/`, `champion/`, `ultimate/` or `mega/`, each with its own `effect.json` and
`critical/`, and `effects/stages.json` says who is what, by the numbers of the fighters:

<!-- mods/effects/stages.json -->
```json
{"rookie": [3, 145], "champion": [5, 259], "ultimate": [12], "mega": [213]}
```

A partner plays its level's, else the nearest lower level's, else the folder's own, else the original. Enemies, and who isn't listed, play the folder's own.

**Impacts made by recipe.** `effects/recipes.json`, by the exe, says how Dynamic impacts draws each effect, and can be edited with
any text editor (it is read the first time an impact plays): the 7 colours of each case from dark to bright, where the bursts go off
(`layouts`, in pixels of the 320x240 screen from the effect's point), and for each stage how big they are, how many, and their flames,
sparks, rings and smoke. `levels` says which Digimon is what. The pieces are the grey PNGs beside it. The hit
(`"kind": "hit"`) has rays, waves and its own length per stage instead; the pillars of fire (`"kind": "pillar"`) have how many
(`bursts`) and where each stands (`layouts`). The other elements' have a `kind` for each effect (`splash`, `spires`, `frost`, `whirls`,
`blades`, `strikes`, `orbs`, `blasts`, `scrap`, `dark`, `needles`, `beams`) with a size and how many of it per stage, and their
`colors` is the name of one of the `palettes`, whose `accent` is the second colour and `burnt` the darkest one. The states, the
help and the launches have theirs in the same way (`poison`, `circle`, `boost`, `muzzle`...): the ones that are `"tinted"` take the colours
of the technique's element, and a recipe with an `"element"` plays for that element's techniques in place of the effects in `"instead"`. With the option on, a recipe goes before a folder of
`data/mods/effects`; off, the folder plays.

## Sounds

`data/mods/sounds/sounds.json` names WAVs of its folder, and says which of the game's battle sounds each replaces, wherever they play:

<!-- mods/sounds/sounds.json -->
```json
{
  "sounds": {"punch": {"file": "punch.wav", "volume": 1}},
  "replace": {"57": "punch"}
}
```

- A name is 1 to 32 of `a-z 0-9 _ -`, and there can be 128. `file` is a file of the folder, up to 10 s; `volume` 0 to 4.
- `replace`: a sound of the game, 1 to 89 (the numbers beside "Original" in the model viewer's Effects tab), and a name of the list. A WAV that can't be read leaves the game's own.
- The [scripts](#scripts) play them by name.

For one hit, the first of these that is there plays: the script's sound, the effect's folder's, `replace`'s, the game's.

## Scripts

`data/mods/scripts/<fighter>/<script>.json` is the whole of one move of one fighter: what it does, when it hits, its camera, its effects and its sounds. The numbers are those of the model
viewer's Fighter tab; script 5 is the basic attack, 2 a hit taken and 3 a KO.

<!-- mods/scripts/3/5.json -->
```json
{
  "schema_version": 1,
  "commands": [
    {"op": "model", "who": "own", "do": "motion", "n": 3},
    {"op": "sound", "sound": "punch", "time": 0, "hit": true},
    {"op": "effect", "mode": "play", "effect": 2, "at": [0, -384, 5120]},
    {"op": "wait", "ticks": 10},
    {"op": "end"}
  ]
}
```

| `op` | Fields |
|---|---|
| `hit` | `when`: `last`, `next` |
| `model` | `who`: `own`, `partner1` to `3`, `enemy1` to `3`. `do`: `idle`, `motion` (`n`, from 2), `wait_motion`, `show`, `hide`, `move` (`to` [x, y, z], `time`), `turn` (`to`), `jump` (`n` 1 to 6; `distance` with 4), `wait_jump`, `add_fighter` (`fighter`), `home` (`time`), `home_offset` (`time`), `remove` |
| `effect` | `mode`: `load`, `play`. `effect`: its number, or `own`. `at` [x, y, z] to play |
| `stage` | `mode`: `wait`, `change`. `stage`: its number, or `own`; `fade_out`, `fade_in` to change |
| `camera` | `time`, and `shot` (1 to 8) or `at`, `look`, `aim`, `turn`, `rz`, `projection` |
| `effect_model` | `mode`: `wait`, `play`. `model`; `at`, `turn` to play |
| `flash` | `mode`: `start`, `end`. `time` |
| `sound` | `sound`: a name of `sounds.json`, 1 to 89, `hit` or `hit_last` (the technique's own). `time`. `"hit": true`: a hit of result 3 plays the game's own |
| `wait` | `ticks` |
| `end` | the last one, always |
| `raw` | `words`: one command as the game stores it |

500 commands at most, and no time over 600 ticks. The numbers are the words the game stores, as the viewer lists them. A file with one mistake is rejected whole, and the line says in which command it is.

## Species

What the classic-edit battle HUD and Scan say of a Digimon, and what the rules with elements go by. The zip brings `species/00-base` with 240.

<!-- mods/species/50-mine/species.json -->
```json
{
  "schema_version": 1,
  "enabled": true,
  "species": [
    {"nameId": 76, "name": "Airdramon", "attribute": "Vaccine", "element": "Viento", "weak": ["Oscuridad"]}
  ]
}
```

- `nameId`: 1 to 255, its name's place in the game's list. `name` is for whoever reads the file.
- `attribute`: `Vaccine`, `Data`, `Virus`, `Free`, `Variable` or `null`.
- `element` and `weak`: `Fuego`, `Agua`, `Hielo`, `Viento`, `Trueno`, `Máquina`, `Oscuridad`, `Tierra`, `Luz`, `Naturaleza`, written like this in every language; `null` hides it.

The folders are read in the order of their names and a later one's entry takes the place of an earlier one's. An entry with a mistake is left out alone.

## Equipment

The numbers, the price, who can wear it and what it does, of the game's weapons, armour and accessories. `dw2003.exe --dump-equipment > equipment.json` writes your disc's 268 in this form, to start from.
An entry changes only what it names:

<!-- mods/equipment/mine/equipment.json -->
```json
{
  "schema_version": 1,
  "enabled": true,
  "items": [
    {"id": 92, "attack": 40, "effect": "poison", "chance": 32, "power": 32, "bonus": {"speed": 5}}
  ]
}
```

- Everything has `price`, `sell`, `charisma`, `partners` (the names of who can wear it) and `bonus`: up to two stats, one for an accessory
  (`strength`, `defense`, `spirit`, `wisdom`, `speed`, `charisma`, `all`, an element's resistance and, on accessories, `poison`,
  `paralysis`, `confusion`, `sleep`, `knock_out`).
- Weapons: `attack`, `accuracy`, `effect` (`none`, `poison`, `paralysis`, `confusion`, `knock_out`, `drain`, `critical`), its `chance` out of
  128 and its `power` (128ths). Armour: `defense`, `evasion`.
- Accessories: `effect` (`triple_hit`, `critical`, `counter`, `run_guard`, `auto_recovery`, `exp`, `bits`, `mp`, `damage_cut`, `steal`,
  `gauge`, `accuracy`, `evasion`, `run`, `training`, `element`) with its `power`, and `element` (`fire`, `water`, `ice`, `wind`, `thunder`,
  `machine`, `dark`) for the last one. An accessory gives an effect or a bonus, and two with the same effect aren't worn together.

The names and texts stay the disc's, and there are no new items: a save has room for the game's own. The folders are read in the order of their names, a later one's over an earlier one's. An entry with a mistake is left out alone.

## Battles

`data/mods/battles.bin` says who is in each of the game's 335 battles, with their level, HP, MP and strength. It is what the battle builder's page
exports ("Export .bin"), and it isn't written by hand. One made for v3.0.1 works as it is: its special `dw2003.fill` isn't needed any more, and the
game's own goes back with the update. A file that is cut short or names an enemy that can't be is left out whole. The randomizer, when it is on, draws over it.

## Sprites

A character of the field from a PNG of yours.

1. `dw2003.exe --export-sprites` (or *Export sprite sheets* in the launcher) writes every character's sheet into `data/sprite_sheets/`.
2. Paint over it without changing its size. Each frame has 15 colours and clear; past those, the nearest is taken.
3. Put it in `data/mods/sprites/` with the same name: `0B.png`, the character's number in hexadecimal.

Junior's go in `data/mods/sprites/junior/` with any name, and *Junior's skin* (`junior_skin`) chooses. The Junior of the scenes is another sheet (`01.png`): with the same name, in `junior/scene/`.

## Stages and characters.json

`data/mods/stages/<stage>.json` changes a map of the field. The field editor writes it, with the map's drawing in files from 3000 on; by hand it is for moving who is there.
Each list takes the place of the game's whole, and one that isn't in the file leaves the game's.

<!-- mods/stages/wstag330.json -->
```json
{
  "schema_version": 1,
  "start": [131072, 98304],
  "startDir": 0,
  "actors": [
    {"id": 7, "image": 0, "x": 462, "y": 257, "dir": 1, "conditions": [], "talks": [{"entry": 867, "conditions": [], "actions": []}]}
  ]
}
```

- `actors`: who is there. `id`, `image` (a place in `images`), `x`, `y`, `dir`; `conditions` and `actions`, pairs of a code and a value; `talks`, the first whose conditions hold, with the `entry` of the map's texts.
- `objects` (14 numbers each), `slots` (12), `images` (8), `events` (`id`, `text`, `script`), `places` (the fights: `serial`, `id`, 4 `areas` with a `rate` and 8 `battles` of [encounter, stage, music]).
- `start` (256ths of a pixel), `startDir`, `music`, `soundBank`, `mapFile`, `sheetEntry`, `imageFile`, `imageEntry`, `mapFiles` (8).

`new<mode>.json` (`new2f0.json`) is a new map: it has all of this, `template` (the stage whose code it runs) and `modes` ([mode, file, area's name, place's name]).

`data/mods/characters.json` gives more characters to the maps, up to 256. Each is its number, from 406 on; its animations, the file times 65536 plus the entry; and its width:

<!-- mods/characters.json -->
```json
{"characters": [[406, 25624688, 32]]}
```

## Fight stages

`data/mods/fightstages/<stage>/props.json` puts plants, objects and things that fall in a fight's stage. The model viewer's Stages section writes it. The places are the game's units: y up, 0 the ground.

<!-- mods/fightstages/13/props.json -->
```json
{
  "wind": 1,
  "leaves": 0,
  "fog": {"color": [200, 210, 220], "amount": 0.4, "from": 0.3},
  "props": [
    {"image": "grass.png", "size": [240, 240], "tint": [255, 255, 255], "pos": [-2195, 0, -5518], "scale": 0.7, "sway": 0.5, "rot": 0, "facing": "camera"}
  ],
  "emitters": [
    {"image": "grass.png", "count": 20, "size": [60, 60], "area": {"center": [0, 0, 0], "radius": 3000, "top": 4000}, "fall": 1, "wind": 1}
  ],
  "models": [
    {"model": "tree.obj", "image": "grass.png", "pos": [3000, 0, -4000], "scale": 1, "rot": 0.5, "sway": 0.2}
  ]
}
```

- `props`: pictures standing up, 100000 at most. `facing`: `camera`, or `fixed` with its `rot`. `sway` is how much the wind bends them.
- `emitters`: what falls, 64 at most, each with up to 5000 pieces.
- `models`: an OBJ with its PNG, 64 at most.
- `wind`: how many times the stage's own. `leaves`: how many of the stage's leaves fall. `fog`: its colour, how much and from where. All can have `fog` of their own, 0 for none.
- 128 pictures at most, all in the folder.

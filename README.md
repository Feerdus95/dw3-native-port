<p align="center">
  <img src="docs/images/logo.png" alt="Digimon World 2003: native PC port" width="360">
</p>

# Digimon World 2003: native PC port

The PlayStation game (Europe, SLES-03936) running natively on Windows, built from the
[dw3_decomp](https://github.com/ReGame-Labs/dw3_decomp) C code. It is not an emulator: the game's own code runs as a
PC program, with the console's hardware rewritten around it. It is free; donations are optional.

**Bring your own disc.** None of the game's content ships with the port: no graphics, sound, text or data tables. The
exe holds the game's logic as the decompiled C describes it, compiled anew; everything else comes from your own copy
of the game, read into a disc image.

## A native port, not a recompilation

There are two good ways to bring a PlayStation game to the PC, and both take a lot of work:

- **A static recompilation** translates the game's original MIPS machine code into C, instruction by instruction, and
  runs it next to an emulation of the console's hardware (GPU, sound chip, CD drive). It needs no understanding of
  the code, so it reaches the whole game quickly and plays it 1:1 from the start. It is the faster, safer road, and
  the projects that take it do real, valuable work.
- **A native port**, this one, starts from a *decompilation*: the game rewritten as readable, named C
  ([dw3_decomp](https://github.com/ReGame-Labs/dw3_decomp), someone else's work, without which this port wouldn't
  exist). That C is compiled by a modern compiler, and the console's hardware isn't emulated: the drawing,
  sound, files, pad and memory card are rewritten for the PC (OpenGL, SDL).

What the second road gives:

- **The game can be changed as source code**, not only as patched bytes: tables can grow, fields can be added (the
  [field editor](https://github.com/Feerdus95/dw3-field-editor) makes new ones), and fixes are written in C.
- **Files by name, of any size.** The game reads `data/files/NNNN.bin`, not sectors of a disc, so a mod's file can be
  bigger than the original.
- **Drawing made for the PC.** The 3D is drawn at up to 8 times the resolution with its exact points, and the battle
  models through a depth buffer, instead of the console's pixels scaled up.
- **Room to grow.** Nothing in it is tied to the MIPS processor, so other systems are within reach, and nothing of the
  game's content is in the exe.

The price is that every difference from the console has to be found and fixed by hand, which is why the port is
tested by playing it through.

## Requirements

- Windows 10 or 11.
- A graphics card with OpenGL 3.3 (any from the last decade).
- Two zips: `dw2003-native-x64.zip` for 64-bit Windows (Direct3D 12 or OpenGL, FSR 3.1, DLSS, DirectStorage), and
  `dw2003-native.zip`, the 32-bit build (OpenGL only) for any other. Saves and `native.ini` work in both.
- About 900 MB free: the game read from your disc goes next to the port.
- Your disc of *Digimon World 2003 (Europe) (En,Fr,De,Es,It)*, as an image. A `.cue`/`.bin` pair is best; an `.iso`
  may cause issues (a plain 2048-byte one loses the movies' sound).

### The disc it was tested with

| | |
|---|---|
| Title | Digimon World 2003 (Europe) (En,Fr,De,Es,It) |
| Serial | SLES-03936 |
| Track | 1 data track, MODE2/2352 |
| `.bin` size | 692,146,560 bytes |
| `.bin` CRC32 | `007df18e` |
| `.bin` MD5 | `da76a5685b875c353343102b7587fded` |
| `.bin` SHA-1 | `457cb233349ba841e03b33d8060f8fbcadd45cb3` |
| `SLES_039.36` CRC32 | `3334ed7a` |
| `SLES_039.36` SHA-1 | `d1b7e4d646e3a9c2b88fdb25d20b5f7116bbb06d` |

The port checks the game's executable inside the image (`SLES_039.36`), not the image itself: another good dump of
the same disc works even if its `.bin` hashes differ. The American (*Digimon World 3*) and Japanese versions are
different games for the port and are refused.

## Setup

1. Unzip the port anywhere you can write (a folder of your own, not `Program Files`).
2. Run `dw3launcher.exe` (or `dw2003.exe`, which opens it while there's no data). The first time, it asks for your disc
   image: drop the `.cue` (or `.bin`) on it, or click **Browse...**. It checks the version and reads the disc into
   `data/` next to the game, in a few seconds. It speaks English, Spanish, French, German and Italian (top right; it
   starts in your system's language).
3. From then on, the launcher's **Play** starts the game, and `dw2003.exe` starts it straight away. The image isn't
   needed any more.

The launcher's top bar has **Play** (with your team and the last save, read from the memory card), **Settings** (the
options below, before you start, with the controls' keys and buttons and a description of each mod), **Saves** (see
below), a notice when a newer port is out, and **Tools**: the
[model viewer](https://github.com/Feerdus95/dw3-model-viewer) and the
[field editor](https://github.com/Feerdus95/dw3-field-editor), downloaded from GitHub on request into a folder of their
own next to the port, set up to read `data/`, and opened from there. When a newer release of one is out, an **Update**
button beside its Open replaces its program files and leaves its settings and data alone. A viewer or editor already beside the port is used
instead of downloading. If `data/` was read by an older version, the viewer asks for the disc image once, for the
file names (`data/names.txt`).

The port's folder then holds:

| | |
|---|---|
| `dw2003.exe`, `SDL3.dll` | the port |
| `dw3launcher.exe`, `launcher.ini`, `launcher.log` | the launcher, its language and what it reports |
| `dw2003.fill` | where the game's own tables are in `data/`: the exe reads them from there at startup. Keep it next to the exe |
| `data/` | the game read from your disc. Yours: don't share it |
| `saves/card1.mcd` | your memory card |
| `saves/rando-*` | the Randomizer's runs: each one's memory card and what its seed changed |
| `saves/backups/` | the cards the launcher kept before an import or a restore |
| `native.ini` | your options, written by the options menu |

Saves go to `saves/card1.mcd`, a standard memory card image, created formatted on the first run. The launcher's **Saves**
page shows what each of the card's slots holds, and can **Export** the card (a backup, or to play on another computer),
**Import** one (a PlayStation or emulator `.mcd`: DuckStation, ePSXe...) and **Restore last copy**; every import or
restore first keeps the card you had in `saves/backups/`.

**Extra Digimon and your saves.** The game's slots stay as the original game writes them, so a card from the port loads
in the original game or an emulator. The Digimon the port adds beyond the game's 44 (BladeGarurumon, Agunimon, AncientGreymon and the Digimon mods) are
kept beside the card in `saves/card1.dw3x`, tied to the save they were made with, so the original game doesn't see them
(BladeGarurumon and the mods of ids 472 to 475 also in a separate area of the card file, where older versions of the port
look). A Digimon mod that isn't installed keeps its Digimon in the saves until it is back.
If a slot is saved again by the original game, an emulator or another card, those Digimon are left out of it (the
launcher marks it) and the port keeps a copy as `saves/card1.pre-stale.mcd` before its next save (the last three different ones, as `.1` and `.2` after it). Older versions of the port
don't see them either: copy your `saves/` folder before updating.

## Controls

| Keyboard | PlayStation |
|---|---|
| Arrows | D-pad |
| Z / Space | Cross |
| X | Circle |
| A | Square |
| S | Triangle |
| Q / W | L1 / R1 |
| E / R | L2 / R2 |
| Enter | Start |
| Backspace | Select |
| F11 or Alt+Enter | Fullscreen |
| F10 | Performance meter in fights and on the field (`perf = 1` starts it on); writes `battle_<time>.csv` and `field_<time>.csv` in `perf/`, in a folder per run, with `reads.csv` (the disc reads) and, with `perf = 1`, `log.txt` |
| Tab (gamepad: R3) | Fast forward: x2, x3, x5, off |
| Esc (gamepad: Back) | Options menu |

A gamepad works too (an Xbox pad or any SDL knows: A cross, B circle, X square, Y triangle, triggers L2 / R2, analog
sticks), with vibration. It can be plugged in or swapped while playing. Every button's keys (two each) and gamepad
button can be changed in the options menu, under Controls.

## Options

**Esc** (Back on a gamepad) opens the options menu; the game pauses while it is open, and what you change is saved to
`native.ini`. Its categories (Display, Graphics, Controls, Interface, Battle, Cards, World, Digimon, Difficulty) turn with **L1 / R1** (Q / E or
Page Up / Down); each option has its explanation and default beside it, a yellow dot marks the ones you changed and **Square / X**
(R) puts one back. The menu is in the game's language (English, Spanish, French, German or Italian).

| | |
|---|---|
| Frame rate | 50 (the European original) or 60 (the game's own 60 Hz mode; walking speed follows at the next area) |
| Preset | the Graphics options at once: Original (the PlayStation's picture), Enhanced (the port's defaults) or Remaster (those, with soft shadows, the battle sky, SMAA and some sharpening); Custom when the options are at none of them. Brightness, gamma and saturation stay as set |
| Resolution | the 3D drawn 1 to 8 times finer than the PlayStation's 320x240, on the graphics card |
| Sub-pixel 3D | the 3D's points at their exact place at higher resolutions, without the PlayStation's wobble |
| Depth buffer | the battle models' polygons in the right order at higher resolutions |
| Widescreen | battles and the field in 16:9, seeing a third more at the sides; in battles the menus keep their shape at the edges and the HP panels and messages stretch. A map narrower than the picture has black at its sides. The window turns 16:9. Off by default, experimental on the field |
| Perspective 3D | the 3D's textures in perspective, without the PlayStation's warping (with Sub-pixel 3D) |
| Smooth 3D textures | the 3D models' textures smoothed when enlarged, not in blocks; sprites and text stay sharp (with Sub-pixel 3D) |
| Models by the graphics card | the 3D models are placed, lit and drawn by the graphics card instead of the processor, which leaves it freer. With Sub-pixel 3D, Depth buffer and Perspective 3D; taken from the next fight or map. On by default |
| True colour | the colours at 8 bits a channel, without the PlayStation's 5-bit banding (dithering then has no use) |
| Dithering | the PlayStation's dithering on shaded polygons |
| Soft shadows | the shadows under the characters on the field darken the ground, with smooth edges, instead of the original's grey disc. Off by default |
| Battle shadows | the Digimon in battle cast their shape on the ground, as the light from above falls (with Sub-pixel 3D and the Depth buffer) |
| Battle sky and fog | battles get a sky behind the stage and their far side fades into a fog, each stage by its kind (open air, night, rooms, water) in `stages.ini` by the exe, which can be edited; digital, space and technique backdrops are left as they are |
| Sharpen, Brightness, Gamma, Saturation | a pass over the game's picture (not the movies or this menu): contrast-adaptive sharpening after AMD's FidelityFX CAS, and the colours. All 0 by default, the game's own picture |
| Scanlines | dark lines between the game's rows. Off by default |
| SMAA | the picture's jagged edges smoothed, the rest left sharp (SMAA 1x). Off by default |
| Upscaling | FSR 1: with the Resolution below the window's size, the battles' 3D enlarged by AMD's FSR 1 instead of plain smoothing. x64 build, Direct3D 12 only: FSR 3.1 (AMD's two DLLs next to the exe) or DLSS (an NVIDIA RTX card and NVIDIA's four Streamline files), temporal upscalers fed with the game's depth and motion; the launcher's Tools screen downloads their files, the port carries none; turning them on needs a restart. Off by default |
| Upscaler mode | with FSR 3.1 or DLSS: DLAA, Quality, Balanced or Performance, which sets the render size instead of Resolution |
| Smooth movies | the movies smoothed when scaled up, or with sharp pixels |
| VSync | each frame shown whole, at the screen's refresh: no tearing |
| Picture frame rate | Original (the game's 50 or 60), Screen (as many as the screen's), 90, 120 or 144: the pictures between two of the game's are drawn with everything on its way from one to the other, in the fields, battles and menus. The game's speed, controls and sound stay as they are; movies and fast forward keep the game's own pictures. With VSync, never more than the screen has |
| VRR | for a G-Sync or FreeSync screen (on in Windows too, in full screen): each picture shown when it is ready, a little under the screen's most |
| Renderer | x64 build: Auto (Direct3D 12 where the card has it, else OpenGL), Direct3D 12 or OpenGL; OpenGL takes over if Direct3D 12 fails. Needs a restart |
| Inactive window | what the game does while its window is not in front (minimised, or another window has the focus): nothing, mute the sound, or pause everything until it is back |
| Fullscreen, Window size | the window fits the screen it is on, centred |
| Integer scaling | the picture a whole multiple of the game's 240 rows, with bars around it: every pixel the same size on screen. Off by default |
| Controls | each PlayStation button's two keys and gamepad button: pick a slot, press the key or button (Esc / Back cancels); Del / Y clears it, the second to last line swaps Triangle (the game's cancel) and Circle, to cancel on B; the last puts the defaults back. A key or button set to one leaves any other it was on |
| Button icons | the menu's icons: PS1 (the game's own in its texts), PS3, PS4, PS5 (the default), Xbox 360, Xbox One, Xbox Series, Switch, Keyboard, or Auto (the keyboard or the gamepad you used last, by its maker). The game's texts show their buttons (✕ ○ □ △) the same way, as the key or button each is bound to. By [Xelu](https://thoseawesomeguys.com/prompts/) |
| Menus in fast forward | with fast forward on, a menu's cursor keeps its normal pace while a direction is held, instead of racing at x2, x3 or x5 |
| Menu cursor wraps | up from the first row goes to the last and down from the last to the first, in the field menu, the item lists, the shops, the techniques list, the battle's menus and the cards of a card battle; the others keep stopping at their ends |
| Quick battle messages | "Attack!", "Evade!" and your technique's name aren't shown, damage and healing are numbers over the Digimon instead of messages, and the battle's messages (technique names, EXP, bits) close by themselves; new techniques and items still wait for the button. After [Flawe's Mod](https://www.romhacking.net/hacks/9376/), by Flawe. `battle_quick_messages`, off by default |
| Remember battle command | the battle's command menu opens on the command picked the turn before instead of Fight, so that a fight is repeated with one button. Each battle starts on Fight. `battle_cursor_memory`, off by default |
| Skip PRESS START | the title screen shows New game / Continue at once, without waiting for Start (and without its ten seconds' timeout) |
| Game language | `game_language` (Interface, launcher): `en`, `fr`, `de`, `it`, `es`, `ja` or `retrad` (the Spanish retranslation) skips the language screen at start and opens the game in that language; `unset` shows the screen. Takes effect on restart. Unset by default |
| Skip scenes | square held about two thirds of a second in a cutscene that takes the controls skips the rest of its dialogues and moves; what the scene does (story flags, poses, a map change) still happens. One hold goes on through the scenes and movies that follow, until you have the controls back, the name entry screen opens or a battle starts, so a new game goes straight to the name entry. A cue at the bottom left fills while it is held. Battle summons and a few scenes the game runs in code are not skipped yet. Off by default |
| Vibration, Stick deadzone | the gamepad |
| Fast text | holding X advances the texts, outside battles and card games. After [Dmw2003FastText](https://github.com/markisha64/Dmw2003FastText), by markisha64 |
| Fast travel | on the map screen (the field menu's Map), X on a visited area asks, and Yes takes you there at once, through one of the game's own doors into it that is open at that point of the story. It only works from where you could walk out to another area at that moment (not from a room only an event lets you leave). Once you have been to Amaterasu, Square switches between the two servers' maps, and either's areas can be travelled to. The Login Rooms switch servers too: once you have been to the other one's, press X on any of the four pads, and the login's beam takes you there. In the post-game it uses the extra chapter's own doors where it has its own maps. Off by default. After [Flawe's Mod](https://www.romhacking.net/hacks/9376/), by Flawe |
| Objective on map | the map screen blinks the area where the story's next step happens (visited or not); on the other server's map when the step is there. Off by default |
| Digilog | a last row of the field menu, DIGILOG: a journal in the item list's own panels, two tabs turned with left / right. Active: the story's current step and the side quests found (8 DDNA bosses, the old weapons, the dungeons' knights and masters, the Black Kings, the Undersea Base's two (while the story is there), the 15 legendary cards and a few errands, each titled with its reward's name); Done: what is behind. Each with the place it happens at and what to do; L1 / R1 turn the pages, X shows the place on the map. Off by default |
| Minimap | `minimap = 1`: a map of the field in the top right corner, drawn from the game's own walking map: the player, the exits open now, the people and, with Objective on map, the exit toward the story's next step. L2 shows the whole map, then hides it, then brings the small one back. Chests are left out. Two looks: the original interface's is the Tree Boots' radar, classic-edit's is its own. Off by default |
| Encounter sensor | with the minimap: rings round the player that pulse faster as the next battle comes nearer (far, about 6 seconds' run, about 2), where there are battles. The Tree Boots' hint shows in the map too, from the tree kicked, in place of its own panel. `encounter_sensor = 0` turns the pulse off |
| Cardmon zone | with the minimap and the Tree Boots: a circle round the tree Cardmon is in, where this map has one now, and a card at the minimap's side toward it while it is out of sight. The tree isn't its middle: the boots' hint finds it. It moves to another tree once found, as Cardmon does. The whole map's legend says which booster it gives there ("Cardmon 9b"). One kick in five at the right tree is another Digimon, as in the original. `cardmon_zone = 0` turns it off |
| Auction alert | the story's auctions happen at one step each, with enough BIT, at Asuka City's Cargo Tower, and are lost once the story moves on. `auction_alert = 1`: the first field you enter during one plays the satellite's animation and opens the game's message box for a few seconds with what is on and the BIT to bring, while you walk on. With `journal`, the Digilog lists it too, with or without this |
| Interface | `ui_theme = classic-edit` (launcher: Interface) redraws the field menu, Digilog, battle HUD and menus, and the card screens and card battle, sharp at any resolution and fitted to 16:9; the original look stays the default |
| Randomizer | a new game out of a seed, from the launcher's Randomizer page. See [Randomizer](#randomizer) |
| Fast forward | x2, x3 or x5 (Tab or R3 while playing); the music keeps its speed. Not saved |
| Extra starter packs | three more packs to pick in a new game: Dragon (Agumon, Guilmon, Veemon), Tactical (Kotemon, Monmon, Patamon), Mystic (Kumamon, Renamon, Veemon) |
| BladeGarurumon | a 45th Digimon every partner can learn, with Growlmon and Grizzmon at level 40: its own model (made at start from your disc's), techniques and signature, Solar Laser. Saves stay standard memory cards: its progress sits in the card file's spare space (see *Extra Digimon and your saves*), and an older save is carried over |
| Agunimon | a Digimon every partner can learn, with Dinohumon and Kyubimon, or Hookmon and Greymon, at level 40: its own model (made at start from your disc's), techniques and signature, Pyro Tornado |
| AncientGreymon | the same, with Agunimon and MetalGreymon at level 40; its signature is Omega Burst |
| Sprite skins | your own field characters, Junior included. *Export sprite sheets* (launcher, Interface; or `dw2003.exe --export-sprites`) writes every character's sheet into `data/sprite_sheets`. Paint over it, keeping its size, 15 colors and clear per frame, and put it in `data/mods/sprites` under the same name (`0B.png`), or in `data/mods/sprites/junior` for Junior and choose it with *Junior's skin* (`junior_skin`). The scenes' Junior is its own sheet (`01.png`): put a skin's in `junior/scene/`, under the same name, and it follows the choice |
| WarGreymon's attacks | Dramon Cutter at level 50 and Great Tornado at 70 join Terra Force, animated as in Digital Card Battle (`wargreymon_attacks`). Make them once in the launcher (Digimon, *Get Card Battle attacks*) and give it your Digital Card Battle disc (USA, SLUS-01328; `.cue`, `.bin` or `.iso`); the first time it downloads Python's embeddable package from python.org (11 MB) to run the converter. The files (`data/custom/0506.bin`, `data/mods/7130-7132.bin`) are made on your PC and never shipped |
| Phoenixmon's attacks | Crimson Flare at level 50, Life Force at 70 (it gives Phoenixmon the HP it takes) and Starlight Explosion at 85 (Digital Card Battle's Crimson Flame, a name the game's own signature already has) join the signature it has in the game, animated as in Digital Card Battle (`phoenixmon_attacks`). The same row of the launcher makes them, from the same disc, with WarGreymon's (`data/custom/0682.bin`, `data/mods/7133-7138.bin`) |
| Seven more Digimon's attacks | Imperialdramon (Eternal Zeal, Shining Blade and Mega Fire), Omnimon (Garuru Cannon, Double Shot and Transcendent Sword), MetalGarurumon (Garuru Tomahawk, Giga Cross Freezer and Metal Wolf Claw), Seraphimon (Rising Halo, Divine Breaker and Seventh Heaven), Rosemon (Rose Spear, Fascination and Thorn Whipping), GranKuwagamon (Grand Darkness, Z Black Hole and X-Scissor Claw) and Diaboromon (Tentacle Bug, Lost Paradise and Inferno Missile) get three attacks each, at levels 50, 70 and 85, animated as in Digital Card Battle, besides the signature each has in the game, which stays as it is. An option each (`imperialdramon_attacks`, `omnimon_attacks`, `metalgarurumon_attacks`, `seraphimon_attacks`, `rosemon_attacks`, `grankuwagamon_attacks`, `diaboromon_attacks`). The same row of the launcher makes them, from the same disc (a model in `data/custom` and six effect files each, `data/mods/7139-7180.bin`) |
| Full EXP Share | every party partner still above 0 HP at battle end gets the full partner EXP, even if benched; its selected or used digivolutions get full Digimon EXP. Knocked-out partners get neither. Each partner gets the whole reward, not a share, so with three partners the party earns three times the EXP. Off by default |
| Tamer level | the EXP of all your partners together levels up the Tamer (up to 99): a point a level, and more for achievements, for a tree of 58 skills in six branches (combat, technique, raising, exploration, trade, fishing). TAMER, a row of the field menu, shows it; the badges open the tree's four tiers and give the Tamer's rank, some levels bring a gift, and the points can be taken back for BIT. Stats and resistances then go up to 9999, HP, MP and damage to 30000, TP to 999. The memory card stays one the original loads: the skills and what is past its limits are in `card1.dw3x`. Off by default; turned off, the game is the original again. `tamer_level` |
| Fishing stops at once | X stops the fishing gauge's cursor where it is; the original lets it slide on first, sometimes longer. `fishing_precise`, off by default |
| Card ranks | gives the spare copies of a card a use: X in the album fuses them into R, SR, SSR and UR (2, 3, 4 and 5 copies; 4 always stay, so a whole UR takes 14 and leaves 4 to play with), square fuses every card at once and then shows the ones that went up, and a booster's card has a small chance of coming with a rank. The 15 legendary cards, those no booster gives, are UR from the start. Each has its own look, moving, in the album, the folders, the boosters and your cards in the duel. Only the looks change, not the card's strength. The memory card isn't touched: the ranks are in `card1.dw3x`. In both interfaces. `card_rarities`, off by default |
| Ranked card shine | with card ranks on, a soft glint crosses the ranked cards of the folder editor every 7 seconds. `card_shine`, off by default |
| Open boosters anywhere | CARDS, in the field menu, gets a third option that opens the boosters in the bag, without going to a card shop. Grey without any. `boosters_anywhere`, off by default |
| Sell spare cards | a fourth option of the card shops: they buy your spare cards at 10% of their price, or 100 BIT for those they don't sell, as many copies at a time as you like. One of each always stays, and so do the copies in your folders. `sell_cards`, off by default |
| Difficulty | random battles at 0 / 50 / 100 / 250 / 500%; every defeated enemy drops its item; gym tries always work; a roulette showing each gym training try, the bonus one with its "BONUS!!" sign, on the game's own roll or decided by when you stop it (`gym_roulette`); no cap on a battle's DV EXP; EXP and DV EXP from x0 to x100 (above x1 the DV EXP cap goes too); BIT likewise apart; HP and MP (Mega) Proxy cut 10% / 20% instead of a fixed amount; every card battle won as it starts, with its prize (`card_auto_win`); the card opponent's deck shuffled like yours (`card_random_hands`); HP under 0 in card battles, and a drawn round played again instead of lost (`card_fair_draw`); Netska's rebalanced decks for the six last card duellists, on Duel Island at LV 87-92 (`card_rebalance`). In the menu (Esc / Select) and the launcher; all at the original by default |
| Manual blast (R2) | the player chooses when a partner blasts: a full gauge waits, from battle to battle and in the saves, and R2 on the battle's command menu (or the confused one) starts the blast without using the turn; no hit starts it on its own. R2's button shows beside the full gauge. The Blast items and Blast gauge per turn fill the gauge whole. `blast_manual`, off by default |
| Scan command | a seventh battle command, Scan, between Item and Run: the camera stays on the enemy and a panel shows its level, attribute and element, its five stats, its resistance to each element (weak ones in orange, strong ones in blue, from the game's own damage formula) and the item it can drop with its chance. It doesn't use the turn; the cancel button goes back. Needs the classic-edit interface. Off by default |
| Technique power | the description of a technique that attacks says its power on its second line, and how many times it hits (Power 240x3): in battle, in the digivolution panel and in the Digilab, in both interfaces and every language. The numbers are the ones the game uses, so they follow the mods. `tech_power`, off by default |
| Turn order | battles show who acts next, under the partner's picture: the turn now, with a gold edge, and the three after it, worked out from both speeds as the game does. With the cursor on a technique or an item that changes a speed, the portraits slide to the order it would leave. In both interfaces; hidden in the digivolution, tag and Scan lists, which use that place. `turn_order`, off by default |
| Tech visual upgrade | player techniques using prepared scripts 9 and 13 take their projectile, launch, impact and stage choices from `technique_visuals.ini`. Off uses the original values. Switches in game from the Battle category for the next technique; on by default |
| Items while confused | Wizardmon sells Sober Disk in all ten city item shops, and confused partners get a fixed Item row below the six confused commands. Reopen a shop after switching the option. Off by default |
| Heal on level up | a partner that levels up in a battle (not its Digimon) gets its HP and MP back in full, so grinding needs no trips to an inn |
| Save anywhere | a SAVE row in the field menu (before QUIT): save wherever you stand, not only at save points, and loading puts you back in the same spot. It uses the game's own memory card screen and the same save format, so the save also loads with the option off. |
| Custom effects | on by default: the battle effects' own images (`data/mods/effects/`, see below) play instead of the game's. Off plays the game's own; it switches in game, from the Battle category, and shows at the next effect |
| Dynamic impacts | the hit that every attack plays, Fight's included, and the techniques' impacts, yours and the enemies', are put together as they play from a few drawn pieces, so they change with the attack: bigger and wider from rookie to mega, a moment's pause and shards on a critical hit, something of its own with the advantage (a column of flames, a geyser, a golden bolt, a black hole...), dull and short against a resistance. Every element has its own (earth, light and nature too, with their battle rules), and the hit under a technique takes its colours. So do the states (poison, sleep, paralysis...), healing, boosts and drops, drains and the flourishes of physical techniques, and the attacks from afar and magic's ball take the element's colours and the stage's size. `effect_recipes`, off by default; it switches in game, from the Battle category |
| Custom sounds | on by default: the sound an effect's `effect.json` gives (see below) plays instead of the game's hit sound (an effect without one keeps the game's), and so do the sounds of the sound library that replace one of the game's. It switches in game, from the Battle category |
| Custom scripts | on by default: the battle scripts of `data/mods/scripts/` (see below) play instead of the game's for the fighters that have one. Off plays the game's own; it switches in game, from the World category |

**3D models of your own.** None is shipped, and their options show under Digimon (in the menu and the launcher) only with the files in
`data/custom/` that make them do something, looked for when the game starts: `<file id>.bin`, battle models that play instead of the disc's
(Agumon 499, Veemon 526; `custom_digimons`, `custom_agumon`, `custom_veemon`); `0499-field.bin`, the partner Agumon in 3D on the field
(`field_model3d`); and `8180.bin` on, NPC Digimon in 3D on the field (`field_npc3d`), which `tools/dw2_npc.py` and `tools/dw1_npc.py` make from your
own Digimon World 2 and Digimon World discs. A file in `data/mods/` still wins. Experimental.

`native.ini` can also be written by hand (see `native.ini.example`); every line is optional:

    data = data          ; where the game read from your disc is (relative to the exe)
    fullscreen = 0       ; 1 to start in fullscreen
    scale = 4            ; window size in 320x240 steps (unset: the biggest that fits the screen)
    render_scale = 4     ; 1-8: the Resolution option (unset: as the window, up to 4)
    fps = 50             ; 60: the game's own 60 Hz mode
    widescreen = 0       ; 1: battles and the field in 16:9 (the window too)
    perspective = 1      ; 0: the 3D's textures warp as on the PlayStation
    smooth_3d = 1        ; 0: the 3D's textures in sharp blocks
    gpu_models = 1       ; the 3D models drawn by the graphics card; 0: by the processor, as up to v3.0
    pixel_light = 1      ; those models lit at each pixel; 0: between each polygon's corners, as the PlayStation
    true_color = 1       ; 0: the colours at the PlayStation's 5 bits a channel
    dither = 1           ; 0 turns off the PlayStation's dithering
    sharpen = 0          ; 1-10: contrast-adaptive sharpening of the picture
    brightness = 0       ; -10 to 10; gamma and saturation the same
    scanlines = 0        ; 1-10: dark lines between the game's rows
    integer_scale = 0    ; 1: the picture a whole multiple of 240 rows
    smaa = 0             ; 1: the picture's jagged edges smoothed (SMAA)
    fsr = 0              ; 1: the 3D enlarged to the window by FSR 1, when render_scale is below it; 2: FSR 3.1 (Direct3D 12 renderer, needs AMD's two DLLs next to the exe: the launcher's Tools screen, **FSR 3.1 files**, downloads them); 3: DLSS (Direct3D 12 renderer, an NVIDIA RTX card, and NVIDIA's four Streamline files next to the exe: the launcher's Tools screen, **DLSS files**, downloads them)
    upscale_mode = 1     ; with fsr = 2 or 3: 0 DLAA, 1 Quality, 2 Balanced, 3 Performance (it sets the render size, not render_scale)
    battle_shadows = 1   ; 0: no shadows in battle
    battle_sky = 0       ; 1: a sky behind battles, the stage's far side fading into it
    battle_form_name = 0 ; 1: the battle HUD and messages name the partner's current form
    battle_quick_messages = 0 ; 1: the battle's messages close by themselves, "Attack!" isn't shown
    battle_cursor_memory = 0 ; 1: the battle's menu opens on the last turn's command
    soft_shadows = 0     ; 1: the field's shadows see-through and smooth
    vsync = 1            ; 0: frames shown at once, which can tear
    display_fps = original ; screen, 90, 120 or 144: pictures drawn between the game's own
    vrr = 0              ; 1: for a G-Sync or FreeSync screen
    renderer = auto      ; x64 build: auto, d3d12 or gl (OpenGL takes over if Direct3D 12 fails)
    smooth_movies = 1    ; 0 shows the movies with sharp pixels
    deadzone = 3277      ; how far the sticks and triggers move before they count (0-32767)
    rumble = 1           ; 0: no vibration
    fast_text = 1        ; 0: holding X doesn't advance the texts
    fast_travel = 0      ; 1: X on the map screen travels to the area
    map_objective = 0    ; 1: the map screen blinks the story's next area
    journal = 0          ; 1: the field menu's journal row
    minimap = 0          ; 1: a map of the field in the corner (L2: whole, hidden)
    encounter_sensor = 1 ; 0: the minimap without the pulse of the next battle
    cardmon_zone = 1 ; 0: the minimap without the zone of the tree Cardmon is in
    auction_alert = 0    ; 1: a field tells of the auction on
    extra_packs = 1      ; 0: only the game's three starter packs
    bladegarurumon = 1   ; 0: partners don't learn BladeGarurumon
    agunimon = 1         ; 0: partners don't learn Agunimon
    ancientgreymon = 1   ; 0: partners don't learn AncientGreymon
    wargreymon_attacks = 1 ; 0: WarGreymon as the original, even with the Digital Card Battle files
    phoenixmon_attacks = 1 ; 0: the same for Phoenixmon
    imperialdramon_attacks = 1 ; 0: the same for Imperialdramon
    omnimon_attacks = 1 ; 0: the same for Omnimon
    metalgarurumon_attacks = 1 ; 0: the same for MetalGarurumon
    seraphimon_attacks = 1 ; 0: the same for Seraphimon
    rosemon_attacks = 1 ; 0: the same for Rosemon
    grankuwagamon_attacks = 1 ; 0: the same for GranKuwagamon
    diaboromon_attacks = 1 ; 0: the same for Diaboromon
    full_exp_share = 0   ; 1: full EXP and Digimon EXP for non-KO party members
    scan_enemy = 0       ; 1: the Scan battle command (needs ui_theme = classic-edit)
    dv_exp_share = 0     ; 1: Digimon EXP for the selected digivolution of non-KO partners that did not fight
    blast_per_turn = 0   ; 1: the blast gauge charges a little each partner turn
    blast_manual = 0     ; 1: a full blast gauge waits for R2 on the battle menu
    technique_visuals = 1 ; 0: original player technique visuals
    sober_disk_shops = 0 ; 1: Sober Disk in every city shop and Item while confused
    save_anywhere = 0    ; 1: a SAVE row in the field menu, to save anywhere
    fix_equip_stacking = 0 ; 1: Search and Counter Crest also work with special weapons
    fix_original_bugs = 0 ; 1: the original's bugs put right (in battle: growths of 5, field techniques, critical hits, how long effects last, kills that drain or steal, the enemy's first turn; the card shuffle, the item shop's preview, the cameras)
    rules = default      ; the battle rules: default, rebalance (turn order, accuracy, magic and the added techniques' costs and powers), default_elements (earth, light and nature as elements of battle, by the species mod) or rebalance_elements
    steal_pity = 0       ; 1: each failed steal against a kind of enemy adds 1% to the next try
    tamer_level = 0      ; 1: the Tamer's level and skill tree, and stats up to 9999, HP and MP up to 30000, TP up to 999
    fishing_precise = 0  ; 1: X stops the fishing gauge at once
    card_rarities = 0    ; 1: spare cards fuse in the album into the ranks R, SR, SSR and UR (looks only)
    boosters_anywhere = 0 ; 1: CARDS in the field menu opens the bag's boosters
    sell_cards = 0       ; 1: the card shops buy your spare cards
    custom_effects = 1   ; 0: the game's own effect images, not data/mods/effects'
    effect_recipes = 0   ; 1: hits, techniques, states and boosts that change with level, critical hits and advantage
    custom_sounds = 1    ; 0: no effect sounds from data/mods/effects
                         ; F12 in game saves the picture to screenshots/ by the exe, a PNG named by its date
    debug = 0            ; 1: F1 debug stage select, F3 sound test, F4 vibration test, F2 dump of the game state,
                         ;    F5 / F9 save / load a state (saves/quick.state)
    log =                ; extra logs: cd, snd, pad, mc, ovl, gpu or all (into log.txt when started from the launcher)

**DirectStorage** (x64 build): with Microsoft's `dstorage.dll` and `dstoragecore.dll` next to the exe, the game reads its files through DirectStorage; without them, or if it fails, it reads them as before. There is no option: the launcher's Tools screen, **DirectStorage files**, downloads the two DLLs from Microsoft's NuGet package, each checked by its SHA-256. The same goes for **FSR 3.1 files** and **DLSS files**: the launcher counts them as installed only while their SHA-256 matches, so a damaged or different DLL is offered for download again, and the download replaces it.

### Randomizer

`randomizer = 1` (the launcher's **Randomizer** page) makes a new game out of a seed, eight hexadecimal digits to copy and paste. The same seed
with the same options is the same game for everybody. Each run has a memory card of its own, `saves/rando-<seed>-<id>.mcd`, so
`card1.mcd` is never touched: another seed, or other options, is another run with another card, and going back to a run's settings brings
its save back. What went where is in `saves/rando-<seed>-<id>.spoiler.txt`, written as the game starts (or by `dw2003.exe --rando-spoiler`,
which doesn't open it). The options, in the page's groups:

| | |
|---|---|
| Partners | the starter packs (the extra ones are left out of a run); the partners' stats, their resistances, their starting HP and MP (`rando_hp_min` to `rando_hp_max`, `rando_mp_min` to `rando_mp_max`) and how fast they level up; the techniques each Digimon learns, and the signature ones; the digivolutions and what they ask for, with the stages in order, and the blasts |
| Encounters | wild Digimon change species and keep the level, HP and reward of the place, Cardmon with them or not; the same for the event battles. Galacticmon, Zanbamon and the Arena's stay |
| Maps | chests: an item or bits (`rando_chest_bits`, in %, from `rando_gift_min` to `rando_gift_max`), and the text names what is really inside. Key items and the Epic Weapons' pieces stay. The fields' music and the battles' (both off by default) and the random battles' backdrops |
| Shops and auctions | the item shops' stock, every item's price, the inns' and the auctions; prices go from `rando_price_min` to `rando_price_max`, in % of the game's. The Epic Weapons' parts stay in their shops |
| Card game | the card shops with their prices, the boosters and the starter deck |

`rando_exp`, `rando_dv_exp` (the digivolutions' EXP) and `rando_bits` change what battles give, in %, also halfway through a run. The Digilog and the characters still speak of the original's bosses and items.
After [dmw3-randomizer](https://github.com/markisha64/dmw3-randomizer) by markisha64, written anew: its seeds give other games here.

### Effects' own images (mods)

**Species mod.** The classic-edit interface's battle HUD and Scan panel show a Digimon's attribute, element and weaknesses from
`data/mods/species/<folder>/species.json`; the zip ships `00-base` (240 species, made by `tools/ui_digimon.py`). Each entry is
`{"nameId": 76, "name": "Airdramon", "attribute": "Vaccine", "element": "Viento", "weak": ["Oscuridad"]}` (attribute or element `null`
hides it); folders are read in name order and a later one's entry replaces an earlier one's. `"enabled": false` in the file (or deleting
the folder) turns it off, and the HUD and Scan panel then show no attribute or element. An entry with an unknown name is left out and
`--check-mods` says why.

**Equipment mods.** `data/mods/equipment/<folder>/equipment.json` changes the game's weapons, armour and accessories: their numbers, their
price, who can wear them and what they do. Any weapon can poison and any accessory give EXP. `dw2003.exe --dump-equipment > equipment.json`
writes your disc's 268 in this form, with their numbers and names, to start from. An entry changes only what it names:
`{"id": 92, "attack": 40, "effect": "poison", "chance": 32, "power": 32, "bonus": {"speed": 5}}`.
- Everything has `price`, `sell`, `charisma`, `partners` (the names of who can wear it) and `bonus`: up to two stats, one for an accessory
  (`strength`, `defense`, `spirit`, `wisdom`, `speed`, `charisma`, `all`, an element's resistance and, on accessories, `poison`,
  `paralysis`, `confusion`, `sleep`, `knock_out`).
- Weapons: `attack`, `accuracy`, `effect` (`none`, `poison`, `paralysis`, `confusion`, `knock_out`, `drain`, `critical`), its `chance` out of
  128 and its `power` (128ths). Armour: `defense`, `evasion`.
- Accessories: `effect` (`triple_hit`, `critical`, `counter`, `run_guard`, `auto_recovery`, `exp`, `bits`, `mp`, `damage_cut`, `steal`,
  `gauge`, `accuracy`, `evasion`, `run`, `training`, `element`) with its `power`, and `element` (`fire`, `water`, `ice`, `wind`, `thunder`,
  `machine`, `dark`) for the last one. An accessory gives an effect or a bonus, and two with the same effect aren't worn together.

The names and texts stay the disc's, and there are no new items: a save has room for the game's own. `"enabled": false` turns a file off,
a later folder's entry goes over an earlier one's, and `--check-mods` says what was left out and why.

**Digimon mods.** Any folder `data/mods/digimon/<name>/` with a `digimon.json` adds one more Digimon partners can digivolve into, with no
change to the port (up to 1000 at once). The mod is on while its model, the file `data/mods/<fid>.bin`, is there and `"enabled"` isn't `false` or 0;
the launcher and `native.ini` have no switch for it. The model and the manifest come from a converter (the model viewer's DW2 tab, or
`dw2-extractor/flame_dcb.py`, which makes Flamedramon's from your own Digimon World 2 and Digital Card Battle discs), or you write them.
The manifest is JSON (numbers, strings, `true`/`false` and lists). Every manifest is checked when the game starts: one that would make
the game read what isn't there, or holds a number its field can't take, is left out and the reason is written to the log
(`digimon mod <folder>: rejected, ...`); what is only unusual loads with a `warning`. Two mods with the same identity (`uid` or `id`), the same fusion pair
or the same effect id are all left out (none wins by the order of the folders). Add `"schema_version": 1` (what a manifest without one is) and, for
whoever shares it, `"author"` and `"version"`:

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

A battle's 2D effect can be drawn from your own PNGs: put them in `data/mods/effects/<id>/`. Each is the 320x240
screen around the effect's point, as the model viewer's Export PNGs saves an effect, or a bigger image of the same
shape for finer detail; their alpha blends them over the battle. A critical hit's go in `critical/` inside that folder
(without it, criticals use the others). A Digimon level's go in `rookie/`, `champion/`, `ultimate/` or `mega/` inside
it, each with its own `effect.json` and `critical/`, and `data/mods/effects/stages.json` says which partner is what:

    {"rookie": [3, 145], "champion": [5, 259], "ultimate": [12], "mega": [213]}

A partner plays its level's images, else the nearest lower level's, else the base ones, else the original; one the file
doesn't list, and every enemy, plays the base ones. In each folder a critical hit plays its `critical/`, else the plain
images. `"active": 0` in an `effect.json` leaves that folder out. An effect.json can also give the folder a sound,
played when the effect starts, in place of the game's hit sound of that attack (a folder with only this needs no PNGs):

    {"sound": {"file": "hit.wav", "volume": 1}}

`file` is a WAV of the folder (any rate or channels; up to 10 s) and `volume` goes from 0 to 4. Battle's Custom effects
and Custom sounds switch the images and the sounds while the game runs. The folders are read when the game starts. Effect 2 is
the Fight command's hit. The ids are the model viewer's Effects tab's, which also does all of this for you: it imports the
PNGs, plays them, sets the levels and writes the folder's `effect.json`:

    {"frames": [["00.png", 2], ["01.png", 3]], "x": 0, "y": 0, "scale": 1, "blend": "alpha"}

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

**The sound library.** `data/mods/sounds/sounds.json` names WAVs of its folder and says which of the game's battle sounds each
replaces (the numbers the model viewer's Effects tab shows beside "Original"), wherever the game plays them:

    {"sounds": {"punch": {"file": "punch.wav", "volume": 1}}, "replace": {"57": "punch"}}

A name is 1 to 32 of `a-z 0-9 _ -`, a file a plain file name of the folder, the volume 0 to 4, a replaced number 1 to 89. A
sound the game has no number for, a name that isn't in the library or a WAV that can't be read leaves the game's own sound (the log
says why). It is read when the game starts, each WAV when it first plays, and Custom sounds switches it while the game runs.

**Script mods.** `data/mods/scripts/<fighter>/<script>.json` is the whole battle script of one fighter (the fighter's number and the
script's position in its archive, as the model viewer's Fighter tab shows them: 5 is the basic attack, 2 a hit reaction, 3 a KO):

    {"schema_version": 1, "commands": [
      {"op": "model", "who": "own", "do": "motion", "n": 3},
      {"op": "sound", "sound": "punch", "time": 0, "hit": true},
      {"op": "effect", "mode": "play", "effect": 2, "at": [0, -384, 5120]},
      {"op": "wait", "ticks": 10},
      {"op": "end"}]}

The commands are `hit`, `model`, `effect`, `stage`, `camera`, `effect_model`, `flash`, `sound`, `wait`, `end` and `raw` (one command's
words, for anything else); `docs/script-and-sound-mods.md` lists their fields. A sound is a name of the sound library, a game sound's
number (1 to 89) or `"hit"` / `"hit_last"` (the technique's hit sound); `"hit": true` makes a hit of result 3 play the game's own sound
instead. The numbers a command carries are the words the game stores, as the viewer lists them. A file with anything wrong in it is
rejected as a whole and the game's script plays (`dw2003.exe --check-mods` and the log say why). The folders are read when the game
starts, and Custom scripts switches them while the game runs.

Each frame is a PNG and its ticks. The battle counts time in ticks of 1/60 s (on PAL too), so an effect lasts its
ticks / 60 seconds; the original hit is 11 ticks, 0.18 s. `x`, `y` move the images in screen pixels, `scale` sizes
them, and `blend` is `alpha` or `add` (added, for glows). Without the file, the PNGs play in their names' order, 2
ticks each (30 a second).

## Troubleshooting

- **"The game's data doesn't match this version of the port"**: `data/` was read with another version of the port, or
  got damaged. Delete `data/` and start the game: it asks for the disc again.
- **"Can't write to the data folder"**: the port is somewhere Windows protects (`Program Files`, a read-only drive).
  Move the folder somewhere of your own.
- **No sound in the movies**: the disc was read from a plain `.iso`. Delete `data/` and read it again from a
  `.cue`/`.bin`.
- **The window doesn't open**: the graphics card needs OpenGL 3.3; update its driver.
- **It crashed or froze**: the game says so and leaves a report next to `dw2003.exe`: `crash.txt` (where, and which
  version) with `crash.dmp` or `hang.dmp`, and `vram.bin` (the game's graphics memory); a freeze is reported after about 15 seconds. Please open an issue with those
  files (zipped) and `log.txt` (written when the launcher starts the game), and a memory card from just before if you can.
  Nothing is sent by itself. A `.dmp` holds part of the game's memory and the paths of its folder, which can include your
  Windows user name. Never attach the game's files.
- **Broken graphics**: press **F8** while they are on screen, without closing the game. It saves `report.dmp`, `vram.bin` and a
  line in `crash.txt` next to `dw2003.exe`, and the picture in `screenshots/`; attach them all, zipped.

For scripts: `dw2003.exe --extract "path/to/image.cue"` reads the disc without the window, and the `DW3_DATA`
environment variable points the port at a `data/` elsewhere. `dw2003.exe --check-mods` lists what the loader makes of each
folder of `data/mods/digimon` (loaded, disabled, rejected and why, warnings), then the script and species mods, without opening the game; the exit code is
how many of the listed ones were rejected (the folders past the report's room are counted apart, not judged).
`dw2003.exe --render-sounds DIR [28,0x2A]` renders the game's own battle hit sounds (indexes of its battle sound table, a technique's
`scriptSound`; all of them without a list) to `DIR/<index>.wav` with the window hidden, in about three seconds. The launcher does it
once into `data/sounds` after it reads the disc (or when the folder is missing), for the model viewer's Original buttons.

## Building

For developers; players only need the release zip.

- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (its `i686-w64-mingw32-clang`): set `LLVM_MINGW` to its folder,
  or put its `bin/` on the PATH.
- Python 3.10 or newer, and GNU `patch` on the PATH (Git for Windows has it).
- [dw3_decomp](https://github.com/ReGame-Labs/dw3_decomp) cloned **next to** this repository, at the commit in
  `DECOMP_COMMIT` (`build.py`):

      some-folder/
        dw3_decomp/      git checkout <DECOMP_COMMIT>
        native/          this repository (any name)

- SDL 3.4.16's MinGW development files (`SDL3-devel-3.4.16-mingw.zip` from the SDL releases), unzipped into
  `third_party/SDL3-3.4.16/`.

Then:

    python build.py                      # build/dw2003.exe (incremental; --clean for all)
    build/dw2003.exe --extract "path/to/Digimon World 2003 (Europe) (En,Fr,De,Es,It).cue"
    python build.py                      # again: now it takes the game's tables out of the exe
    python tools/package.py              # dist/dw2003-native.zip, refused if any of the game is in it

`python build.py --x64` builds the 64-bit exe into `build-x64/` (llvm-mingw's `x86_64-w64-mingw32-clang`), with
OpenGL and Direct3D 12 in one exe; `python tools/build_launcher.py --x64` its launcher, and
`python tools/package.py --x64` its zip, `dist/dw2003-native-x64.zip`. The game's code is built with `-O2`;
`--O0` builds it unoptimised, into a folder of its own (`build-o0/`, `build-x64-o0/`), to tell whether a bug is the
optimiser's. `python tools/release.py X.Y.Z` does a whole release, from the changelog to the published zips
(`--dry-run`: builds, packs and checks them alone).

The first build has no `data/` yet, so its exe keeps the game's tables and can read the disc into `data/`; every build
after that takes them out (`tools/asset_scan.py`) and writes `dw2003.fill`. `python tools/smoke.py` builds and boots the
game unattended for 20 seconds; `python build.py --sanitize` builds with UBSan into `build-san/`.

`build.py` refuses a `dw3_decomp` that isn't at `DECOMP_COMMIT` (`--allow-decomp-mismatch` goes on anyway) and a PsyQ
stub that `tools/stubs.baseline` doesn't list (`--update-stub-baseline` rewrites the list); `build/report.md` says what
each build was made of. `python tools/run_tests.py` builds and runs the unit tests that need neither the game nor its
data, and puts the platform layer through the compiler (GitHub Actions runs it, the launcher's build and the self-tests
on every push); `python tools/run_tests.py --x64 renderers`, by hand as it needs a graphics card, draws the same scenes
with OpenGL and Direct3D 12 and compares the pictures.

## Credits

The port stands on [dw3_decomp](https://github.com/ReGame-Labs/dw3_decomp) (ReGame-Labs, juandav). Also:
[ddw3](https://github.com/markisha64/ddw3) (markisha64, Zenithsiz) for the game's text format;
[Dmw2003FastText](https://github.com/markisha64/Dmw2003FastText) (markisha64) and
[Flawe's Mod](https://www.romhacking.net/hacks/9376/) (Flawe) for the ideas of Fast text and Fast travel;
[dmw3-randomizer](https://github.com/markisha64/dmw3-randomizer) (markisha64) for the Randomizer;
[dw2_decomp](https://github.com/Wyrelade/Digimon-World-2-Decomp) (Wyrelade) and
[dcb_decomp](https://github.com/ReGame-Labs/dcb_decomp) (ReGame-Labs) for Flamedramon's model and attacks;
[SDL 3](https://libsdl.org), [Xelu's prompts](https://thoseawesomeguys.com/prompts/) for the button icons,
[psx-spx](https://psx-spx.consoledev.net) for the hardware, and the Pixel Digivolve font (Pixel Sagas) in the launcher.
What each one gave, with its license, is in [`CREDITS.md`](CREDITS.md).

## Legal

© 2026 Feerdus. The port's own code is under the MIT License (`LICENSE`); what it builds on, and their licenses, is in
`CREDITS.md`.

A fan project, not affiliated with or endorsed by Bandai Namco. Digimon World 2003 is © Bandai / Bandai Namco; Digimon
is © Akiyoshi Hongo, Toei Animation. The port carries nothing of the game: everything comes from the disc you own.

---

## En español

Port nativo para PC de Digimon World 2003 (Europa, SLES-03936), compilado desde el C de
[dw3_decomp](https://github.com/ReGame-Labs/dw3_decomp). No es un emulador: el código del juego corre como un programa de
PC. Es gratis; las donaciones son opcionales.

**Necesitas tu propio disco.** El port no trae contenido del juego: ni gráficos, ni sonido, ni textos, ni tablas. El
exe tiene la lógica del juego tal como la describe el C descompilado, compilada de nuevo; todo lo demás sale de tu
copia.

**Port nativo, no recompilación.** Una recompilación estática traduce el código máquina original del juego a C,
instrucción por instrucción, y lo corre junto a una emulación del hardware de la consola: llega antes a todo el juego y
lo reproduce 1:1, y es un trabajo valioso. Este port parte de una *descompilación* (dw3_decomp, trabajo ajeno sin el
que no existiría): el juego reescrito como C legible, compilado con un compilador moderno, y el hardware de la consola
reescrito para PC en vez de emulado. Eso permite cambiar el juego como código fuente (tablas que crecen, campos nuevos
con el editor), archivos de cualquier tamaño, 3D dibujado hasta 8 veces más fino y, a futuro, otros sistemas. El
precio: cada diferencia con la consola hay que encontrarla y corregirla a mano, por eso se prueba jugándolo entero.

**Requisitos:** Windows 10 u 11, una tarjeta gráfica con OpenGL 3.3 (el zip x64, para Windows de 64 bits, suma
Direct3D 12, FSR 3.1, DLSS y DirectStorage; el de 32 bits es solo OpenGL), unos 900 MB libres y tu disco de *Digimon World
2003 (Europe) (En,Fr,De,Es,It)* como imagen: mejor `.cue`/`.bin`; una `.iso` puede dar problemas. El disco con el que se
probó y sus sumas (CRC32, MD5, SHA-1) están en la tabla de arriba. El port comprueba el ejecutable del juego
(`SLES_039.36`), no la imagen: otra copia buena del mismo disco sirve. Las versiones americana y japonesa no.

1. Descomprime el port en una carpeta tuya donde se pueda escribir (no en `Program Files`).
2. Ejecuta `dw3launcher.exe` (o `dw2003.exe`, que lo abre mientras no haya datos). La primera vez te pide la imagen:
   arrastra el `.cue` (o el `.bin`) o pulsa **Buscar...**. Comprueba la versión y lee el disco a `data/`, en pocos
   segundos. Está en español, inglés, francés, alemán e italiano (selector con banderas arriba a la derecha).
3. Desde entonces, **Jugar** en el launcher arranca el juego, y `dw2003.exe` lo arranca directamente. Deja `dw2003.fill`
   junto al `.exe`: el port lee de `data/` las tablas del juego al arrancar. El launcher también tiene Ajustes, Partidas
   y Herramientas (el visor de modelos y el editor de campo).

Las partidas se guardan en `saves/card1.mcd`, una imagen de memory card estándar (se crea formateada la primera vez):
sirven las de emuladores. La página **Partidas** del launcher exporta e importa la tarjeta y restaura la última copia,
guardando antes la que tenías en `saves/backups/`. Los Digimon extra que añade el port se guardan aparte, ligados a su
partida: el juego original no los ve, y las versiones antiguas del port tampoco (copia `saves/` antes de actualizar).
La página **Randomizer** del launcher arma una partida nueva a partir de una semilla para compartir, con su propia tarjeta
(`saves/rando-*`): tus partidas no se tocan.
**Esc** abre el menú de opciones (se guarda en `native.ini`); F11 o Alt+Enter, pantalla completa. Controles y
opciones: arriba.

Si sale **"The game's data doesn't match..."**, borra `data/` y arranca el juego: vuelve a pedir el disco.

© 2026 Feerdus, licencia MIT. Proyecto de fans, sin relación con Bandai Namco. Digimon World 2003 es © Bandai /
Bandai Namco.

**Créditos.** Lo que usa el port y de quién (dw3_decomp, ddw3, markisha64, Flawe, dw2_decomp, dcb_decomp, SDL 3, Xelu...) está en
la sección [Credits](#credits) y en [`CREDITS.md`](CREDITS.md).

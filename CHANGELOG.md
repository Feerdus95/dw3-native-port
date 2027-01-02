# Changelog

## Unreleased

## v3.1.1

- **Changed**: with Enemy tactics on, Galacticmon's last form no longer repeats the technique it copied whatever it does. Each turn it takes that one or
  its own attack, which has no element, by the damage and the effect each would have now, and both hit at least 1 time in 4, as enemies'
  physical attacks do. Its stats, its counter and what it copies are the same, and so is the fight with the option off. Netska's idea
- **Fixed**: the game could close when a field technique (Ice Field and the like) changed a fight's stage again right as the previous change was
  ending. The original has this error too; fast forward made it much likelier
- **Fixed**: with Frames per second above Original, a field character could flicker, drawn for a moment with another image

## v3.1.0

- **Changed**: the 3D models of fights and of the field are placed, lit and drawn by the graphics card (`gpu_models`, Models by the
  graphics card under Graphics; 0 is the drawing as up to v3.0). The processor's work for a fight's frame is about a quarter of what it
  was, flames and other effects right by the camera no longer come out with holes, and a flash against a body is cut by pixels instead of by
  triangles. Mods have about 1.3 MB more of the game's memory in a fight. The fights play the same
- **Changed**: the 3D models' textures no longer shimmer from afar: several of a texture's texels in one pixel are averaged, and the high-resolution
  skins keep smaller sizes of themselves (`smooth_3d`). Seen from near nothing changes
- **Added**: the 3D models can be lit at each pixel, not between a polygon's corners (`pixel_light`, Light at each pixel under Graphics, off by
  default). The same three lights and the same colours, going round a body smoothly
- **Added**: attacks light the Digimon (`attack_lights`, Attack lights under Graphics, on by default). Fire, thunder, light, darkness and
  explosions give light in their own colour, from where they are and for as long as they shine, projectiles included; rock, water, leaves
  and poison give none. Only the picture changes. It needs Models by the graphics card
- **Added**: fight models with PNG textures, at up to 8 times the disc's size and with materials: relief, shine and light of its own.
  `dw2003.exe --export-models` writes every fight model's texture as a PNG with its `model.json`; repaint it and put the folder in
  `data/mods/models`. The model stays the disc's or a mod's, its blinks included, and nothing of it takes the game's memory
- **Added**: enemies that choose (`enemy_ai`, in Difficulty, off by default). Each one picks, among the attacks and techniques it already had, by
  what it would do now: the damage with its accuracy and element, a status the Digimon lacks, a heal it needs, a finishing hit, bringing
  in another enemy. It looks only at the field, never at the command, the items or the other Digimon; bosses keep their scripted turns.
  Battles are harder; nothing else of the enemies changes, and off is the original turn by turn
- **Added**: a guide to making mods, `docs/mods.md`: a section for each folder of `data/mods`, with an example that works, its limits and which
  one wins. `dw2003.exe --check-mods` now checks every folder, and names what nothing reads. All the mod files take `schema_version`, and
  the scripts no longer need it
- **Changed**: the game's memory no longer has to sit in the first 16 MB, a limit of the PlayStation's graphics chip: what is drawn is now
  reached up to 64 MB. Nothing looks or plays differently; it is room for the mods and features to come
- **Changed**: Battle rules apply the moment they change in the menu, in the middle of a fight too. Turns already queued keep their
  wait
- **Fixed**: Rebalance gave Omnimon's Double Shot 480 power on each of its two hits; it is 240 a hit
- **Fixed**: a save that can't be written (a full disk, a read-only folder, an antivirus) no longer says "Saved". The game shows
  "Cannot access MEMORY CARD" and the save that was there stays as it was, with its extra forms
- **Fixed**: a memory card file that is cut short or damaged is copied to `saves/<card>.damaged.mcd` before the game formats it.
  Until now accepting the format lost it
- **Fixed**: a damaged save is told apart from a good one in all but 1 case in 256; the original let 1 in 10 through
- **Changed**: a save is written before its summary and is on the disk before it replaces the old one, so a crash or a power cut
  leaves one whole save. The card's format is the same
- **Fixed**: when the game's memory is full (big models or stages from mods) it says so, and what fills it, where it used to crash.
  A rare case that broke the memory's list is fixed too
- **Changed**: `fix_original_bugs` (Original bug fixes) puts six more of the original's bugs right:
  - when the player goes first, the enemy's first turn waits by the enemy's speed. The original used the player's.
  - auto recovery used again by the second or third partner makes it last longer, as the first one's does. The original queued a
    second end for it.
  - the player's cards are shuffled whole. The original's 40 swaps left the top card where it was more often than chance does.
  - the item shop's preview counts the bonus of a complete equipment set, so it says what the status screen will.
  - the field's camera slides to its spot. It jumped the rest as soon as it arrived across or down.
  - the battle camera's moves last what they were given (300 ticks were 316).
- **Added**: `data/mods/battles.bin`, the enemies of every battle from the battle builder's page, is read by the game itself. The one made for
  v3.0.1 works as it is, without its special `dw2003.fill`. Without the file the battles are the game's own
- **Added**: equipment mods. `data/mods/equipment/<folder>/equipment.json` changes what weapons, armour and accessories do, their
  numbers, prices and who wears them, and `dw2003.exe --dump-equipment` writes your disc's to start from (README)
- **Changed**: limits of the PlayStation raised, for mods: 64 characters on a map (15; more crashed the game), 256 tasks (100),
  sound bank headers of 256 KB (40 to 56), and pictures and animations of any length. Going past one is said in the log
- **Changed**: a debug savestate (F5) made by another version of the port is told apart by the exe's code and not loaded
- **For developers**: `tools/replay.py` plays the same input on two builds and says at which frame their state or their picture
  first differs. `visual_random = 1` in `native.ini` gives what is only seen (blinks, battle camera shots) random numbers of its own

## v3.0.1

- **Fixed**: leaving a field by its right edge no longer paints thin lines over the fonts and icons, which stayed wrong in the
  menus (odd colours in the text, broken icon borders) for the rest of the session. Thanks to Netska for the reports.

## v3.0.0

- **Fixed**: switching a Digimon's Card Battle attacks on or off from the menu during a fight now takes effect after the fight.
- **Fixed**: with dynamic impacts, a physical technique with an element now shows its advantage only against a low resistance, and
  shows the disadvantage against a high one. Counterattacks show both too, and a magic one no longer looks weak
  for a difference of a few points. Only the drawing changes, not the damage.
- **Fixed**: closing the launcher while it makes the Card Battle attacks no longer leaves its window frozen.
- **Battle rules, one choice of four** (Battle tab and the launcher; `rules`, read when the game starts): Default, Rebalance,
  Default + elements and Rebalance + elements. It takes the place of the `extra_elements` switch, which an older `native.ini`
  still turns into Default + elements. Card Battle's techniques, the added Digimon and the original's bug fixes keep their own
  switches.
- **Rebalance** (`rules = rebalance` or `rebalance_elements`), the simulator's set of that name:
  - the faster side acts 1.5 times to the slower one's 1 at most (it was 2): a turn waits 816 to 1225, not 707 to 1414.
  - a physical hit gains a point of accuracy in 128 for 16 of speed over the target's (it was 8).
  - magic deals its power by 75% of the spirits' ratio and 25% fixed (it was 50 and 50): spirit weighs more.
  - the Tamer's Speed skill adds 2% a rank (it was 3; its panel still says 3).
  - 27 of the added techniques get new costs and powers: Card Battle's (Terra Force 320; Great Tornado 90 MP, 280; Mega Fire and
    Starlight Explosion 560; Garuru Cannon 560; Double Shot 480; Transcendent Sword 640; Inferno Missile 180 MP, 640; Lost
    Paradise knocks out 48 times in 128, not 80...), Agunimon's Pyro Tornado (80 MP, fire 32) and Flamedramon's Express Claw (120).
  - with the elements too, a technique they give less power keeps the rebalance's cost and loses the same share of its power:
    Shining Blade 280, Transcendent Sword 498, Divine Breaker 298, Rose Spear 242, X-Scissor Claw 611.
- **Earth, light and nature as elements of battle** (part of the battle rules above: Default + elements or Rebalance + elements). The species
  mod named them, and so far that was all. With either of those, and the species mod on:
  - every Digimon resists them. An enemy takes its highest resistance of the game's seven for its own element, its lowest for one
    it is weak to and the middle one for the rest, the first and the last no more than twice what an ordinary enemy of its level
    has (a boss with 430 to everything would shrug them off); a partner starts at 115, 60 or 100 and grows with its level up to 40, and its
    Digimon adds a Champion's, an Ultimate's or a Mega's part. Light hits dark Digimon hard, earth those of thunder and machine,
    nature those of water and earth; a weakness to one of the three in a species mod counts too.
  - dark hits Digimon of light hard, as light hits those of dark: in battle an enemy of light resists dark by its lowest
    resistance, and a partner of light by no more than 60 and half a point a level up to 40, without what a Digimon of light it
    has become adds. Known limit: the panels outside battle (status, digivolution, the gym, the lab), the weaknesses beside an
    enemy's name and Scan still show the game's number.
  - 23 techniques are of them: of light, Solar Laser (machine without the option), Hand of Fate, Celestial Arrow, Gate of Destiny,
    Golden Ripper, Seven Heavens, Final Purification, Omega Blade, KongouKaimandara and Card Battle's Rising Halo, Divine Breaker,
    Seventh Heaven, Shining Blade and Transcendent Sword; of nature, Thorn Whipping (both), Spiking Strike, Dimension Scissors, Rose
    Spear and X-Scissor Claw; of earth, Maul Attack, Lizard Dance and Bear Fist. The physical ones that had no element gain what it
    adds: the common ones have some less power for it (Bear Fist 80, Lizard Dance 90, Spiking Strike 180, Omega Blade 450, Divine
    Breaker, Shining Blade and Rose Spear 210, Transcendent Sword and X-Scissor Claw 420; Final Purification answers with 64), and
    Golden Ripper, Seven Heavens, Dimension Scissors, both Thorn Whippings and Maul Attack keep theirs. The technique menu shows
    the three elements' icons.
  - their hits have impacts of their own with Dynamic impacts (below); without it they look like thunder's, wind's and machine's,
    and the background of the attack still does. Nothing is saved: the card and its side file are as they were, and
    without the option the game's damage is the same to the point. The gym, the equipment and the menus don't know them yet.
- **Dynamic impacts for everything else a battle plays** (`effect_recipes`, off by default). Only the hits and the seven elements'
  techniques had them; now these are drawn as they play too, larger and richer from rookie to mega:
  - earth's, light's and nature's techniques: slabs of rock that stand up and boulders, bursts and columns of light, a storm
    of leaves and thorned vines. They come with the technique's hit: Dinohumon's Lizard Dance is a sword's and has none.
  - Dinohumon's sword in Lizard Dance: the cut that rises, the one that falls and the last, double, drawn anew where the game's go.
  - Grizzmon's claws in Maul Attack, of earth: three gashes from the ground, with stones and dust, in place of the green flash.
  - the attacks from afar (Imperialdramon's, Omnimon's, Diaboromon's, Gallantmon's, Seraphimon's...) and the ball that magic
    throws: the game's own model in the colours of the technique's element, or of the Digimon's with a species mod when it has none,
    and of a size by its stage. What it leaves the hand with takes them too.
  - poison and its damage each turn, paralysis, confusion, sleep, the knock-out, HP and MP drained, the curse, no running away, no
    switching (the bars of a cell), no digivolving (a digivice whose light is cut short), items stolen.
  - healing, cures, the three boosts and the three drops of strength, defense and speed, and the ones that boost an element.
  - the critical techniques, the watery one and the flourishes of the physical ones (wings, aim, flurry, sword).
  - left as the game has them: the purple circle under a signature, every other Digimon's own signature art and projectiles, and the digivolutions.
- **Agunimon, BladeGarurumon and AncientGreymon weigh what their stage does**: the stats each adds were a Mega's or more for all
  three. Agunimon now adds a Champion's (strength 20, defense 0, spirit 10, wisdom 10, speed 50: as fast as the fastest Champion, with
  no defense; fire 80, water 0), BladeGarurumon an Ultimate's (10, 0, 45, 25, 55: the fastest Ultimate, no defense) and AncientGreymon
  a Mega's (75, 60, 20, 15, 30: the strongest Mega, slow and no mage). Their resistances to status go down to what the game's Digimon
  have. Nothing is kept in the save: a partner that already has them gets the new numbers.
- **Agunimon learns Heat Cutter first** (level 5) instead of Flame Ball: with a Champion's spirit its magic did little, and its
  strength is what its attacks go by. A partner that already has the technique has the new one in its place.
- **Pyro Tornado is a Champion's signature**: power 200 (was 340), 40 MP (was 55), fire 48 (was 64), learnt at level 60 (was 70).
- **BladeGarurumon learns Heaven Hit** (level 70; physical, power 160, thunder) instead of Lightning Slash, whose power 90 was
  less than its plain attack's. A partner that had already learnt Lightning Slash keeps it.
- BladeGarurumon's panel says light, weak to darkness (it said ice).
- **AncientGreymon fights with its strength**: its plain attack is WarGreymon's (power 240, was 100), and half its techniques are
  physical: Burn Slash (level 10), Soul Charge (20), Flame Breath (35), Impact Rush (50), Giga Fire (70) and Omega Burst (85), which
  is now a physical attack (power 360, 150 MP, fire 48; it was magic, power 550, 90 MP, learnt at 75), so Soul Charge is for it. A
  partner that already has them has the new ones in their places.
- **Phoenixmon's Digital Card Battle attacks** (Digimon tab; `phoenixmon_attacks`, on by default, shown only with their files):
  Crimson Flare (level 50), Life Force (70, which gives Phoenixmon the HP it takes) and Starlight Explosion (85, Digital Card Battle's
  Crimson Flame under its other name, as the game's own signature has that one) join the signature it
  has in the game, which stays as it is, so it has four. The launcher's row that made WarGreymon's attacks is now *Get Card Battle
  attacks* and makes both Digimon's from the one disc; with WarGreymon's already made, it makes Phoenixmon's by itself from the
  disc used last time, or says "Update".
- **Seven more Digimon with their Digital Card Battle attacks** (Digimon tab, now under its own heading, *Card Battle attacks*; an
  option each, on by default, shown only with their files): Imperialdramon (Eternal Zeal, Shining Blade, Mega Fire), Omnimon (Garuru
  Cannon, Double Shot, Transcendent Sword), MetalGarurumon (Garuru Tomahawk, Giga Cross Freezer, Metal Wolf Claw), Seraphimon (Rising
  Halo, Divine Breaker, Seventh Heaven), Rosemon (Rose Spear, Fascination, Thorn Whipping), GranKuwagamon (Grand Darkness, Z Black
  Hole, X-Scissor Claw) and Diaboromon (Tentacle Bug, Lost Paradise, Inferno Missile) get three each, at levels 50, 70 and 85,
  besides the signature each has in the game. *Get Card Battle attacks* makes them all from the one disc; a Digimon whose attacks
  can't be made no longer keeps the others from being installed (`wargreymon_install.log` says which). A mod of one of these models (`data/mods/0604.bin` for Omnimon, say) is kept: the attacks are made on it.

## v2.9.0

- Fast forward keeps its pace in the gym: from x3 on it slowed down, as the frames no one sees were still drawn.
- **Gym roulette** (#31, idea of justinrowe25-sudo): every training try shows on a roulette of O and X cells that you
  stop with the X button, the bonus try on a "BONUS!!" one. Off by default (`gym_roulette`), with two ways to play: *Game's
  roll* shows the game's own roll, odds unchanged; *Your timing* has no roll, and the try works if the marker stops on an O,
  seven cells past where you pressed. The cells follow the game's odds, in other places each try, and the gains are its own either way. The moment before the outcome plays in slow motion, more so on the bonus try; while
  it waits for your X the partner keeps hitting, and once you press it the picture zooms in on them.
- The field's map no longer shows blue tiles while it loads: each map is read whole as you enter it.
- With DLSS the game starts sooner: NVIDIA's start-up checks run while the game reads its files.
- Shorter hitches as a fight begins on a stage with props: what they need is made at start, and a second fight on the same
  stage doesn't load them again.
- The first fight no longer stutters while it loads: with the game on a hard disk, its small files are read ahead in the background, and
  DLSS is made ready on the first screens instead of in the fight.
- 16:9 with DLSS or FSR 3.1: no more thin black vertical lines on the field as you walk.
- With `display_fps` on, the game no longer runs at half its speed for a while after fast forward.
- Direct3D 12 keeps one picture waiting for the screen instead of three: after the start, fast forward or a hitch the game went on
  at the limit, held by the screen in every frame, with late frames and more input lag.
- DLSS and FSR 3.1 run on every frame of a fight: after its first moments the picture went back to SMAA.
- The first impact of the first fight no longer hitches: the effect recipes are read at the start.

## v2.8.0

- The load and save screens keep their pace in fast forward: from x3 on they stuttered, as the frames no one sees were still
  drawn.
- 16:9: the save slots' rail reaches the right edge on the load and save screens.
- Widescreen in the Digi-Lab: the forms list reaches the right edge, and in the digivolve chart the description's bar spans
  the picture instead of half covering the arrows and their keys, which hide under it.
- The forms list's "Skill LV" no longer touches a two-digit level.
- The battle report now says when WarGreymon learns Dramon Cutter (level 50) and Great Tornado (70), with its Digital Card
  Battle attacks on.
- **EXP and BIT multipliers from x0 to x100** (#39, asked by mdshot10): the menus step through them, finer near x1, and
  `native.ini` takes any value. x0 gives none, DV EXP included.
- Broken message boxes and menu icons in long sessions: whatever writes over their part of the game's graphics memory is now
  undone on the spot, and noted in `crash.txt` (where the game was), so the cause can be found.
- WarGreymon's Dramon Cutter and Great Tornado no longer vanish from the battle menu when the techniques loaded from other forms
  filled it (learning Terra Force, for one). Nothing was lost: the save is the same.
- Digilog: the card duelists' Charisma entries read clearer; items and places now carry the game's own names in every
  language, and a few grammar slips are fixed.

## v2.7.0

- **F8 reports broken graphics**: a dump, the game's graphics memory (`vram.bin`) and the picture, without closing the game.
  Crash and freeze reports save `vram.bin` too.
- **More save files**: each memory card slot has five pages of three saves. Leaving the three slots by either side turns the
  page, around from the last to the first; arrows and a page indicator show it, and the screen opens on the page saved to last.
  Each page is its own card in `saves/` (`card1.mcd`, `card1-2.mcd`, ...), in the original's format.
- **Memory card slot 2 works** (`saves/card2.mcd` and its pages).
- **The launcher's Saves page reaches every page and slot 2**: a row picks the card that export, import and restore act on, and
  the home screen's team is of the save made last.

## v2.6.0

- **Remastered title screen pictures**: PNGs of your own in `data/title_hd` stand for the title screen's background, logo and
  texts, keeping its animations. None ship: they are the game's art.
- **The Digi-Lab's technique list reaches the right edge in widescreen** (Original interface), like its title.

## v2.5.1

- **The launcher's "New version" keeps the 64-bit version**: it downloaded the 32-bit zip over it, which lost Direct3D 12, FSR 3.1, DLSS and DirectStorage. If it happened to you, extract the x64 zip over your folder.

## v2.5.0

- **More of the original interface in widescreen**: the map fills the picture, and the card album's panels, the folder
  name's title, the new game's title bar and side lines, the DIGILOG's lines and the lists' page arrows are where they belong.
- **The equipment and Digi-Lab lists' scroll bars stay at their list's edge in widescreen.**
- **The Digi-Lab's technique card stays together in widescreen** (Original interface): its resistances, techniques and level
  no longer drift off it.
- **Full-width bars and dialog boxes reach the sides in widescreen** (Original interface), like the lines beside the account
  registration box of a new game.
- **The stages' menus and the inn use the whole width in widescreen** (Original interface): the Main Lobby's guide, the other questions and topic lists of Asuka and Amaterasu, and the inn had their panels cut at the 4:3 edge.
- **Sprite skins**: draw your own characters for the fields, Junior included. `dw2003.exe --export-sprites` writes every character's sheet into `data/sprite_sheets`; paint over it and drop it in `data/mods/sprites` (`0B.png`), or in `data/mods/sprites/junior` for Junior and pick it in Options > Interface (`junior/scene/` holds its sheet for the scenes' Junior). Requested by Fiore, jaomentos and Netska.

## v2.4.2

- **Classic-edit works again after updating from a version before 2.4.0**: a file left behind by the old version stopped the whole theme from loading, and choosing it did nothing. It also took away the minimap and the other extras of the Original interface. Reported by Netska.

- **Button icons keep their shape in widescreen** (Original interface): inside the game's own text they were a third wider than tall. Reported by Netska.

## v2.4.1

- **Widescreen menus use the whole width** (Original interface): the field menu and its screens, the Digimon Lab, the gym, the shops, the card album and deck folders, partner naming and the memory card had their panels in the 4:3 middle, or a background cut at one side; they now sit at the edges of the screen. The interface can still be changed while playing.

## v2.4.0

- **Item shops in the Classic-edit interface**: buying and selling, the list, the item's details, what each partner's stats would become, the quantity and the questions, in the same style as the card shop; with widescreen on, the shop's background fills the sides and what each partner's stats would become is always shown. With the Original interface the only change is in widescreen, where the shops' backgrounds now fill the sides.
- **The damage numbers last as long with fast forward**: at x2 or x3 they were gone too soon to read. Reported by Netska.
- **The area name banner's sides** in widescreen are drawn by the game, so scanlines and the picture's other effects cover them too.
- **Netska's decks**, a new Cards option, off by default: the six last card duellists (Duel Island, LV 87-92) play decks rebalanced by Netska.
- **WarGreymon's attacks are kept up to date**: when a new version changes them, the launcher makes them again by itself from the disc used last time. For files made before this, *Get WarGreymon attacks* shows "Update": pick your disc once more.
- **Widescreen covers the field too** (experimental). The option that was "Widescreen battles" is now "Widescreen": the map shows a third more at the sides, and a map narrower than the screen has black there. Asked by Dukemon1627 (#38).
- **Card battle: Start opens the battle menu too**, where Surrender is, as Circle always did, and in the Classic-edit interface "Menu" with its button joins the hand's hint in one bar under the cards whenever it can be opened. The bar no longer covers your HP and AP. That menu now opens over the middle of the board instead of clearing it, with its buttons at the foot and without its Cancel row (Triangle closes it); questions show their Accept button too; Hand, Field and Trash take you back to where you were when you leave them. With widescreen on, the card battle's picture is 16:9 and its background fills it, and the field's message and question panels reach its sides.

## v2.3.1

- **The left stick moves through the options menu**: a push steps once, and held up or down it goes on. Reported by Netska.
- **No stall going into the first battle**: BladeGarurumon's model was built right then, about a second. It's built as the game starts, in less than half the time.

## v2.3.0

- **A new options menu.** On a wide screen: categories on the left, their options under headings, and on the right what the chosen one does and its default; in 4:3, one column with the explanation under it. It is in the game's language (English, Spanish, French, German or Italian) instead of English alone, follows the Original or Classic-edit interface, marks with a yellow dot what you changed and puts an option back with Square / X (R). "Mods" is split into Interface, Battle, Cards and World. The launcher's Settings have the same categories, in a column on the left, with the same headings and dots.

- **Fairer card battles** (Difficulty tab and the launcher, off by default). `card_random_hands`: the opponent's deck is shuffled, as yours is, instead of always drawing the same cards. `card_fair_draw`: HP goes under 0, so -1 beats -6, and a round that is still drawn is nobody's and is played again, instead of your loss. Reported by Netska; ideas by Fiore.

- **WarGreymon's attacks end with a sudden cut** to the target, as DW3's own signatures do, instead of a pan. **Terra Force's ball** is bigger, fills at once, grows as it is thrown and no longer crosses WarGreymon's head. With the files already made, they have to be made again.
- **WarGreymon's attacks have their elements**, with his Digital Card Battle attacks on: Terra Force is fire (it had none) and Great Tornado is wind, with less power so they hit as hard as before against an average enemy. Dramon Cutter does half again the damage to dragons and every -dramon (Machinedramon included), as the Dramon Killers do. The three attacks have new descriptions, and only Terra Force ends in fire: Great Tornado hits with the game's wind and Dramon Cutter with a plain blow.
- **Damage and healing as numbers** with quick battle messages: they drop in over the Digimon, like in Final Fantasy VII, instead of a message (white damage, green HP, blue MP; one for each hit). Damage shows on the hit itself, with the HP bar, and the turn goes on without waiting for it. Idea by Fiore, who also asked for the shorter quick messages.
- **No black gaps in the signature intro above the original frame rate** (`display_fps`): the blue band showed cut into blocks while it grew. Reported by Netska.
- **Quick battle messages hide more**: besides "Attack!", "Evade!" and your own technique's name aren't shown; the enemy's technique still is.
- **BladeGarurumon lies flat when knocked out**: its front paws and head stayed in the air.
- **The turn order has its own panel** (classic-edit): the four portraits sit inside the camera's frame, under the picture, with pointers from one turn to the next, instead of floating over the battle. With the cursor on a command that changes a speed, the portraits slide to the order it would leave (in both interfaces); the sooner and later arrows are gone.

## v2.2.1

- **WarGreymon's attacks can be installed.** v2.2.0 had them but no way to make their files. The launcher's Digimon tab now has *Get
  WarGreymon attacks*: pick your Digital Card Battle disc (USA, SLUS-01328) and they are made on your PC (the first time it
  downloads Python's embeddable package from python.org, 11 MB). Nothing from either game is shipped or downloaded.
- **The launcher notices when a program it runs fails** (unpacking a download, preparing the field editor): it always read success.

## v2.2.0

- **Crash and freeze reports**: a freeze now leaves a report too (`crash.txt` and `hang.dmp` next to the exe), a crash adds `crash.dmp` and the version, the game tells you where they are, and nothing is sent by itself. 64-bit reports list the callers properly.
- **Fuse all** (`card_rarities`): square in the card album fuses every card as far as its spare copies go, after asking with how many cards and copies it is. The album then shows just the cards that went up, each with the rank it had and the one it has now. Idea by Netska.
- **Ranked cards keep their look in the folders** (classic-edit): after a while in the album, fusing or opening boosters, the folder editor's cards showed with no rank until the game was restarted. Reported by Netska.
- **Quick battle messages** (options menu, Game tab; `battle_quick_messages`, off by default): "Attack!" isn't shown and the battle's messages close by themselves; new techniques and items still wait. After Flawe's Mod.
- **The battle's messages name the form** too with `battle_form_name` on, instead of the base name ("Kotemon Attacked").
- **A Digimon tab** in the options menu and the launcher: the playable Digimon and the custom models moved there from Mods.
- **WarGreymon's Digital Card Battle attacks** (Digimon tab; `wargreymon_attacks`, on by default, shown only with their files): Dramon Cutter (level 50) and Great Tornado (70) join Terra Force, animated as in that game. The files are made from your own discs; none is shipped.
- **Agunimon and AncientGreymon no longer freeze the battle** with Speed Up and Soul Charge: the game picks what a support or item technique does by its id, and theirs are new ones. The same for a Digimon mod's techniques copied from one of those. Reported by Netska.
- **The looping sound of their signatures stops**: AncientGreymon's stop was lost while another sound of the attack still played.
- **The auctions announce themselves.** A new option, `auction_alert` (Mods tab and the launcher, off by default): during an auction the first field you enter plays the satellite's animation and opens the game's message box with the item and the BIT to bring to Asuka's Cargo Tower; it closes by itself and doesn't stop you. The Digilog lists the one on. Without either, an auction is missed for good once the story moves on.
- **The Digilog tells of the trophies and the one-off chains.** New side quests for the Sun Trophy (with Etemon's Mic step by step: Duel Island, the BK Agumon in Jungle Grave, the BKZ Leader, back to Etemon), the Asuka and KoC trophies, the Platinum Card, the Fishing Pole and the El Dorado ID. The Tree Boots and Folder Bag entries close when the extra chapter gives the item. The mic quest reported by Netska.

## v2.1.0

- **The Digilog tracks the 15 legendary cards**: a quest for each card no booster gives, with who to beat, where, and the Charisma the player asks for (2277 or 2472 between your three Digimon; the game never says it). Before the post-game a card appears once you hold the Folder Bag and the Duel Island trophy its player wants; each shows the area to go to (for the Circuit Board players, the field with the hole that leads to them, on its server). In the post-game all of their players are in the deep tunnel and each entry shows the nearest way down, on the Amaterasu server.
- **The legendary cards are UR from the start** (with card ranks on): the 15 that no booster gives (Sacred Spear, Tidal Wave, Wield Aura, Volcanic Cannon, Darkness Gale, Delete Matrix, Fortune Gate, Misery Gate, Desire Access, Anti-Power, RosemonII, MarineAngemon, SaberLeomon, Gryphonmon and Creepymon). Nothing to fuse.
- **Card texts stay in their boxes**: in a card battle, long effects (Gold Aura's) and card names ran past the card's panel, and in 4:3 the last row touched its border. A long list of boosters in the album scrolls instead of being cut. Reported by Netska.
- **Ranked card shine** (Mods tab and the launcher; `card_shine`, off by default): with card ranks on, a soft glint crosses the ranked cards of the folder editor every 7 seconds. After Netska's idea.
- **Menu cursor wraps in card battles** too (`menu_wrap`): left on the first card goes to the last and right on the last to the first, in your hand, when picking cards and on the table. Reported by Netska.
- **Agunimon and AncientGreymon** (Mods tab and the launcher; `agunimon` and `ancientgreymon`, on by default): the other two DNA forms can be learnt. Agunimon with Dinohumon and Kyubimon, or Hookmon and Greymon, at level 40; AncientGreymon with Agunimon and MetalGreymon at level 40. Their models are made at start from your disc: Agunimon moves as GrapLeomon, AncientGreymon as Imperialdramon (Dragon Mode), each with its own attack as signature (Pyro Tornado, Omega Burst). Their progress is saved beside the card (`saves/card1.dw3x`).
- **BladeGarurumon's paws stay on the floor**: in its digivolution, and in the motions it takes from MetalGarurumon, its legs went through the ground, also between one motion and the next.
- **Win card battles** (Difficulty tab and the launcher; `card_auto_win`, off by default; #34): a card battle is won as it starts, with the win's jingle and its prize. No folder to choose, no card to play. After Aidilmuzar's idea.
- **Technique power** (Mods tab and the launcher; `tech_power`, off by default; #26): the description of a technique that attacks says its power, and how many times it hits (Power 240x3), in battle, in the digivolution panel and in the Digilab. After j0an2's idea.
- **Turn order** (Mods tab and the launcher; `turn_order`, off by default; #26): battles show four portraits under the partner's picture, the turn now and the three after it. With the cursor on a technique or an item that changes a speed, arrows say who would act sooner or later. After j0an2's idea.
- **Smoother battles** with Digimon whose mouth or other parts of the face move all the time: every sixth picture came late, as moving them redrew thousands of polygons on the processor.

## v2.0.0

- **Card ranks** (Mods tab and the launcher; `card_rarities`, off by default): a use for the cards left over. X in the album fuses spare copies of a card into R, SR, SSR and UR, each with its own look, moving: shine, mesh, gold, iridescent with sparks.
  - They take 2, 3, 4 and 5 copies. 4 always stay, so nothing leaves the folders.
  - A booster's card can come with a rank. From SR up it stays face down to the end and is turned with a flash.
  - They show in the album, the folders, the boosters and your cards in the card battle, in both interfaces. Only the looks change: the cards are as strong as before.
  - **Saves**: the memory card stays the original's. The ranks go to `saves/card1.dw3x`: keep it with the card.
- **Open boosters anywhere** (Mods tab and the launcher; `boosters_anywhere`, off by default): CARDS, in the field menu, opens the boosters in the bag, without going to a card shop.
- **Sell spare cards** (Mods tab and the launcher; `sell_cards`, off by default): the card shops buy cards, at 10% of their price or 100 BIT for those they don't sell. Left and right choose how many. One of each always stays, and so do the copies in your folders.
- **The interface no longer opens itself again after the game stands still** (the window out of focus, the options menu, a hitch): its screens stay as they were.
- **The card menus open and close smoothly** (classic-edit): the interface goes dark with the game's fade instead of staying lit and vanishing, the next screen comes in from the dark, and the panels close as they opened. The CARDS page, the album, the folders and the card shops.
- **The album turns its pages at once** in classic-edit: the cursor moves right away, and holding L1 or R1 runs through them. The original interface waits about a third of what it did.
- **The cards have the back of the real ones**, blue with the Digimon logo: Digital Card Battle's picture, in the place of the original's green one. In the album (the cards not seen yet), in the card battle (face-down cards, and the little pile of the deck to match) and as Cardmon's sign on both minimaps and their legend. In both interfaces.
- **The album says which boosters a card comes in** ("Booster 02a, 3b, R01"), or that none has it, under its details. In both interfaces and every language, and with the randomizer's boosters in a run. Suggested by Netska.
- **The whole map's legend says which booster Cardmon gives there** ("Cardmon 9b"), with the minimap and the Tree Boots. It is the map's usual one, in the post-game too; the rare R boosters are not told. In both interfaces.
- **Tamer level: texts that said the wrong thing**, in every language. What the skills do is the same.
  - "Card packs" is now **Card shops**: it lowers the price of the cards those shops sell. Packs are never on sale.
  - Shops and Wholesaler are for the item shops.
  - Streak counts every battle won until you sleep at the inn; escaping doesn't end it.
  - Catch-up is for 10 levels or more below your highest partner.
  - An achievement named BK MegaGargomon "BK MagnaGargomon".

## v1.9.1

- **The TAMER screen moves** (both interfaces). A skill's rank fills, the line from it lights up to the next skill and that one opens; taken back, the same the other way. The cursor slides, the pages come in from their side, the points count up and down, and the cost shakes when there are no points for it. The buttons never wait for it.
- **The Sewers are on the map**, in both servers and both interfaces, with an icon of their own beside Dum Dum Factory. The original counted them, and their Secret Room, as part of the factory. Fast travel takes you straight there once you have been, and the Digilog's goals in them (Numemon and the hideout, KingNumemon's BIT Adapter, two of the Epic Weapons' smiths) now blink on them, not on the factory. Saves don't change: if you have already been there, the icon is there too.

## v1.9.0

- **Tamer level** (Mods tab and the launcher; `tamer_level`, off by default; #33). After justinrowe25-sudo's idea. The EXP of all your partners together levels up the Tamer, and the points go into a skill tree:
  - **58 skills in six branches**: combat, technique, raising, exploration, trade and fishing. Each has four tiers, opened by the badges (Seiryu, Byakko, Genbu), and ends in one of two last skills. A point a level, up to 99, and 15 more for things done once.
  - **TAMER**, a new row of the field menu: a summary and a page for each branch, in the original interface and in classic-edit. Points can be taken back for BIT: a skill's in its page, or all of them in the summary.
  - **The battle report** tells a new level, a new rank (Rookie, Champion, Ultimate, Mega) and the gifts of levels 10, 25, 40, 55, 70, 85 and 99.
  - **Higher limits**: stats and resistances up to 9999, HP, MP and damage up to 30000, TP up to 999. Every menu has room for the extra digit.
  - **Saves**: the memory card keeps the original's limits and still loads in the original game. The skills and what is past the limits go to `saves/card1.dw3x`: keep it with the card. After playing on in the original game, the points come back unspent. Turned off, the game goes back to its own limits.
- **Fishing stops at once** (Mods tab and the launcher; `fishing_precise`, off by default): X stops the fishing cursor where it is. The original lets it slide on, one time in four for longer.
- Interface themes can write Japanese: the screens with texts of the port show them in that language too.
- Classic-edit in 4:3: the icons of the equipment and the techniques and the cursor's ball show again in the status, equipment and digivolution screens. They were drawn under their panel.
- Randomizer: the auctions' amounts written with a space in French ("1 600 BIT") change as one number.
- **The Difficulty tab is saved from the in-game menu.** v1.8.0 applied its changes but never wrote them to `native.ini` (the launcher did), so they were gone the next time.
- **Digilog in the post-game: the Epic Weapons' smiths you can reach.** The original's extra chapter has no Shadramon at Shell Beach or Protocol Forest and no Ponchomon at Protocol Ruins, and the Digilog sent you to the underground ones, who ask for all 8 partners at Lv 45+. It now names a partner whose smith is still there: Agumon in the Sewers, then Guilmon at Asuka's Shell Beach for Invincible, Renamon at Mirage Tower for Eternally. Reported by Netska, who also suggested the wording.
- **A save made underground in the post-game loads into the same tunnels.** The port has two copies of the underground there (the normal one and the extra chapter's), and loading from the title could open the other one, without its smiths. The side file (`card1.dw3x`) now keeps which one it was; the card itself doesn't change. A save from before this version doesn't have it.
- **The post-game no longer closes four quests of Amaterasu.** The original's extra chapter has its own version of Duel Island, the Control Room, Protocol Ruins and Tyranno Valley, without the Etemons (the microphone quest and the Sun Trophy) nor BK WarGreymon, BK MegaGargomon and BK Imperialdramon. Each of those maps is now the normal one until you win the trophy or beat its boss; the extra chapter's version, with its leaders and duelists, opens the next time you enter. In the post-game the BKZ Leader waits where BK Agumon was, as nothing led to his own tunnel, and the Digilog says so when a leader's map still has its boss. The Etemons reported by Netska.
- Digilog in Japanese: the texts of two post-game smiths were missing.

## v1.8.0

- **Randomizer** (the launcher's new page, last in the bar): a new game out of a seed that can be shared. Partners, encounters, maps, shops and auctions and the card game are groups that open, each with its own options and ranges (HP and MP, prices, the bits in chests), plus the battles' EXP, digivolution EXP and bits in %. Enemies are as strong as the place they take, chests and auctions name what they really give, and what the story needs stays where it was. Each run has its own memory card, so your saves aren't touched, and a spoiler file. After dmw3-randomizer by markisha64 (MIT), written anew.
- **Original bug fixes** (Mods tab and the launcher; `fix_original_bugs`, off by default; #26). Reported by j0an2. With the option:
  - a stat or resistance growth of 5 gains more than a 4. The game read past the row of its table, so a 5 gained less. It counts from the next level on: levels already gained stay as they are.
  - each field technique boosts its own element. The game always boosted Thunder and weakened Darkness.
  - magic without an element keeps the base chance of a critical hit. The game took the target's speed for its resistance.
  - lowered stats last by the spirit of who lowered them, and paralysis, confusion and sleep by the attacker's spirit against the target's resistances. The game had the two sides swapped.
  - a hit that knocks its target out still drains HP and steals the item.
- **Steal pity** no longer starts again when a steal works but the same hit knocks the enemy out and the item is lost.
- **Difficulty tab** in the in-game menu (Esc / Select) and the launcher, after j0an2's suggestions (#26; the DV EXP cap and multiplier ideas come from the Harmony mod) and mdshot10's request for EXP multipliers (#32). Everything starts at the original:
  - **Random battles** at 0, 50, 100, 250 or 500%. At 0 only random battles stop; the story's and events' still come. The minimap's encounter sensor follows.
  - **Always drop items**: every defeated enemy holding an item drops it, one after the other in the report, and Scan shows 100%.
  - **Gym always works**: every training try, the bonus one too, even one that repeats the last bonus. The other stat's loss is still drawn.
  - **No DV EXP cap**: a digivolution keeps the whole Digimon EXP of a battle, not 10 at most (50 past its EXP level), and can gain several levels at once.
  - **EXP multiplier** (EXP and Digimon EXP) and **BIT multiplier**, apart: x1, x1.2, x2, x5 or x20. Any EXP multiplier lifts the DV EXP cap too.
  - **Proxy cuts in %**: the HP Proxy and MP Proxy cut 10%, their Mega versions 20%, of the damage or MP cost, instead of a fixed 10 / 20 damage and 5 / 10 MP.

## v1.7.0

- **Digilog: the Epic Weapons.** Each of the five (Invincible, Eternally, Super Nova, Punishment, Muramasa) is a side quest from its first piece on. It names the next step and its place: the part to buy and where (shown as needed), the smith for the partner in the party (on the Seabed, the pier to call Submarimon from), MetalEtemon last, and his order (the weapon to forge first). In the post-game it points to the underground smiths where the story's are gone.
- **Digilog in the post-game:** forge the five Epic Weapons, then each leader still to fight, with its place, then Kurt at the Arena.
- **Zanbamon fights again in the post-game** (Catacomb, Amaterasu): the character from the story's last state, back since v1.6.0, marked him beaten with no fight and no Rusty Katana.

## v1.6.1

- **Fast travel reaches the other server again.** v1.6.0 kept it within the server you were on, and X on the other one's map did nothing. Reported by Netska.
- **The Login Rooms' pads switch servers** (with Fast travel on), in place of the clerk. Standing on any of the four shows the exclamation balloon, X asks, and the light beam of the first login takes you away and brings you out on the same pad of the other server's Login Room.
- **Post-game characters talk again.** Since v1.6.0 opened the normal areas after the story, about 130 characters there only said "43", the disc's stand-in for lines it never used. They now say their last real line of the story, and the 25 or so with none say "...".

## v1.6.0

- **The post-game world is alive.** After Galacticmon, the extra chapter has its own maps for only part of the world; the rest stood empty (nobody there, the crisis music still on). Those maps now show their last story state: their people, shops, card players and rematches come back, and the crisis music is over. The save keeps the original's value, so the card still loads in the original game.
- **Change servers at the Login Rooms** (with Fast travel on). Talking to the clerk in Asuka's or Amaterasu's Login Room asks whether to log in to the other server, once you have been to its Login Room. Fast travel now stays within the server you are on; Square still shows the other server's map.
- **Fast travel in the post-game** arrives through the extra chapter's own doors where it has its own maps.
- **No more crash underground or underwater in the post-game.** Going down a hole from a map the extra chapter doesn't cover sent the player to the extra chapter's copy of the underground, which doesn't know that way in: its exits went round in circles and its battles were read from past their list. The normal underground is used then.
- The Admin Center B1F's way to the Asuka sewers is open again in the post-game.
- Digilog: the side quests whose people are back in the post-game show again.

## v1.5.1

- The Scan's Steal row shows again: it never came up, as no technique was taken for one that steals.

## v1.5.0

- **Train Chip V can be stolen** from the Scorpiomon that carries it (Lv 54): the original blocks stealing in that battle, so the chip could only drop (1.7%). The Scan shows its Steal row there too.

## v1.4.0

- **Steal pity** (Mods tab and the launcher; `steal_pity`, off by default): each failed steal (Picking Claw, Snapping Claw) against a kind of enemy adds 1% to the next try against it, until a steal works. It is kept in memory only, so saves are untouched and closing the game starts it again.
- **Scan tells the real chances.** The drop is shared among the enemies holding items (the game draws one of them), and a tree's prize, which always replaces it, shows at 100%. With Picking or Snapping Claw, a new row gives the chance a landed hit steals, with the steal pity bonus in green.
- **Ladders and ledges on the minimap**: each ladder, drawn as a ladder from its foot to its top, and the ledges the player can jump down from (a violet triangle), in both looks of the minimap and in the whole map's legend. Only those open now are shown. Kulon mountain is full of them.

## v1.3.0

- **Dynamic impacts** (Mods tab and the launcher; `effect_recipes`, off by default): the hit that every attack plays and the impacts of every element's techniques, the player's and the enemies', are drawn from a few pieces that the port moves and colours as they play, so one recipe shows the attacker's level (rookie to mega), a critical hit, the advantage and the disadvantage. Under a technique the hit takes its colours and the impact grows out of it. The recipes (`effects/recipes.json`) and their pieces (PNGs) can be edited.
- **No more crackles in loud moments.** The battle music and the hits add up to more than the sound can hold, and what didn't fit was cut off. Those peaks are now turned down for an instant; everything else sounds as before.
- **The area name banner fills the 16:9 window**: its bands stopped at the edges of the 4:3 picture. The thin line down its right side no longer runs through long place names.
- **The inn in classic-edit**: drawn in the theme's look in 4:3 and 16:9, where the original's panels are cut off. It shows the party, so the player sees who needs the rest, and the price for all of them.
- The map's Travel hint keeps its distance from the end of its frame (classic-edit).
- The fighters' shadows no longer darken the effects in front of them.
- **Digilog: the Staff Pass quest no longer gives itself away.** After the hideout it said that Asuka City was shut, and how to get in, before the player had been there. It now says to go to Asuka City; that it is shut, and to try the sewers, once its door has been tried; and the pass, in the quest's title too, when Datamon asks for it. The map and minimap follow.

## v1.2.0

- **90, 120 and 144 pictures a second** (Options and the launcher; `display_fps`, Original by default): the pictures between two of the game's are drawn with everything on its way from one to the other, in the fields, battles and menus, on Direct3D 12 and OpenGL. Screen gives as many as the screen has, so the 50 of the PAL game are even on a 60 Hz one too. The game's speed, controls and sound stay as they are; movies and fast forward keep the game's own pictures.
- **VRR** (`vrr`, off by default): for G-Sync and FreeSync screens, each picture shown when it is ready, a little under the screen's most. Not yet tried on such a screen.
- **Minimap** (Options, Mods tab, and the launcher; `minimap`, off by default): a map of the field in the top right corner, with the player, the exits open now, the people and, with Objective on map, the exit that leads to the story's next step (at the map's side when it is out of it). L2 shows the whole map, then hides it. It is drawn from the game's own walking map, so it covers every field, those of the field editor too. The original interface draws it as the Tree Boots' radar, with that radar's own rings; classic-edit has its own look, the same in 4:3 and 16:9.
- **Encounter sensor** (`encounter_sensor`, on with the minimap): rings on the minimap that pulse faster as the next battle comes nearer. The Tree Boots' hint shows on the minimap too, from the tree kicked; without the minimap it is the game's own panel, as before.
- **Cardmon zone** (`cardmon_zone`, on with the minimap): once the player has the Tree Boots, the minimap circles the zone of the tree Cardmon is in, with a card at the side toward it while it is out of sight. The tree isn't marked: the boots' hint still finds it. For themes: `minimap.has_cardmon`, `minimap.cardmon_label`, `minimap.legend_x[]`.
- **Remember battle command** (Options, Input, and the launcher; `battle_cursor_memory`, off by default): the battle's command menu opens on the command picked the turn before instead of Fight. Each battle starts on Fight.
- **Menu cursor wraps** now covers the battle's menus: up from Fight goes to Run, and down from Run to Fight; the same in the techniques, items, digivolve, switch and confused menus.
- **Manual blast** (Options, Mods tab, and the launcher; `blast_manual`, off by default): the player chooses when to blast. A full gauge no longer starts it at the next hit: it waits, from battle to battle and in the saves, for R2 on the battle's command menu (or the confused one), and the turn goes on after it. The button shows beside the gauge while it is full, and when it can be pressed it beats in a burst of light and sparks, in the original interface and in classic-edit. With it the Blast items and Blast gauge per turn fill the gauge whole. For themes: `blast_button`, `prompt.r2`, `prompt.r2_img`, `prompt.has_r2_img` and the screen `battle_blast`.
- **The blast gauge comes alive in classic-edit**, as the original's does: sparks run along it while it charges, a burst tells it is full, and then orange and white bolts leap out of it. With Manual blast they reach the button.
- **Button icons**: the shoulders and triggers of every pad are drawn anew, light and with a letter as big as the button, and so are the D-pad, Start and Select of the pads that had them dark grey: they were lost on the menus' dark panels.
- **Digilog: the Staff Pass quest, step by step.** After the hideout it said to wait for Nick, who comes much later: it now leads to Datamon in the Asuka sewers, back to Lisa, to Keith and Nick in Suzaku's lake, to the hideout for the pass and to Datamon again, and the map and minimap point to each place. The steps around it (Lucky Mouse, Control Room, Game Master) say what they ask for too.
- **Digilog: the whole story checked against the game's events.** Fourteen steps asked for the wrong thing or named the wrong foe or place (Zanbamon, Vemmon, the General, Bulbmon, Qing Long City, the chiefs of Zhu Que, Bai Hu and Xuen Wu, the Genbu Leader, the Juggernaut...), and six now go moment by moment, with the map and minimap: Zanbamon in the Jungle Grave, the cave under Byakko City, the Suzaku Leader in the Catacomb, the Resistance, Amaterasu City and the cure for the Oinkmon. The Rusty Katana's quest is also found and completed in the Catacomb of later in the story, where it used to stay open for good.
- **The Digimon's eyes follow the fight in fast forward.** From x2 on, a change of the eyes that fell on a tick not shown was lost: a Digimon left weak by a hit could stay with its eyes shut, and blinks got stuck half way.
- **The partners move again in the field menu** with the classic-edit theme: the party cards' sprites play the game's own idle animation, at its pace, instead of standing on its first frame. For themes: the picture `disc:status/portraits_idle`, and `frame_anim` now also runs from a `frame` that is an expression.
- **Fast forward no longer makes repeated sounds louder.** At x2, x3 and x5 a sound played on every tick, as the card battle's count, started two, three or five times at once, and was that much louder. It now starts once for each time the sound goes out, as at normal speed.
- **Battle sky and fog: the forests.** The fog looked pasted on the trees, which stand at the stage's far side against a clear horizon: in the two forest stages it is lighter and takes the colours behind them, and the forest clearing's pale sky no longer turns grey at the top.
- **The options of the player's own 3D models show only with their files.** Custom Battle Digimons, Custom Agumon, Custom Veemon, 3D Agumon and 3D NPCs do nothing without models in `data/custom`, which aren't shipped: without them they are now out of the options and the launcher. The 3D Agumon of the field needs its own file, and no longer slides about in the battle model's idle pose without it.

## v1.1.1

- **Battles at x2 no longer freeze the picture.** Fast forward drew the frame meant for one screen buffer and showed the other: at x2 that was always the same one, so the picture stood still while the fight went on. x3 and x5 showed a picture one step late. The options menu opened in fast forward also waits for a frame that was drawn.

## v1.1.0

The new interface: the classic-edit theme draws the field menu, Digilog, battle HUD and menus, and the card screens and card battle, sharp at any resolution and fitted to 16:9. It is opt-in: `ui_theme = classic` (the original) stays the default; pick Classic-edit in the launcher's Interface row or set `ui_theme = classic-edit`. Also in this release: the Scan command, 3D NPCs, custom Battle Digimons, the species mod and RETRAD.

- **Battle portraits ship with the theme.** The battle HUD's Digimon pictures (203 of them, framed by `portraits.json`) are four pages of 256 colours in `ui/classic-edit/portraits/`, in a format like the PSX's TIM (`.uit`: the colours, then a byte a pixel) that goes to the card as it is read, in a quarter of the memory. Themes can use `.uit` pictures of their own; the UI Studio writes the portraits' pages. They are cut from Digimon World DS sprite sheets by `tools/ui_portraits.py`. A Digimon without one has an empty frame.
- **The UI Studio has its own zip** (`dw2003-studio-vX.zip`, and `-x64-` for the 64-bit game): unzip it next to the launcher, from the game zip of the same bits, and the launcher's UI Studio button opens it. It is no longer inside the game zips.

- **Card screens and the card battle in the classic-edit theme**: the card folders, deck editor, name entry, album, shop (buying, packs) and the card battle are drawn by the theme (docs/ui-cards-deck.md, ui-cards-shop.md, ui-cards-duel.md). The battle in 16:9 has side panels along a board of slots: the opponent's cubes, hand and PV / PA on the left, the player's below a VS strip, deck, trash and win lamps at the right; the game's cards are moved to the slots by the patched sprite drawing. Messages, questions and the card info are windows sized to their text, at the places the original uses; the question uses the game's cursor, the Pass sign says the word in full, and the played card's name sits beside the board. 4:3 keeps the two strips. New bindings `cardgame.*` (msg_y, wide, q_x, q_kind, tag, tag_on, hint_on) and the port's texts RIVAL / PLAYER / PASS in the six languages.
- **Skip cue redrawn**: the Skip prompt (#15) is a 23x10 chip above the fast forward's, built like it, with the button of the pad or key in use (the pad's own picture, the game's square with the PS1 icons) and a bar that fills while the button is held, full and orange while it skips. It no longer has a word to translate.

- **Field menu in the classic-edit theme**: the field menu and its submenus are drawn by the theme, in the battle HUD's style: the party cards with the game's own partner sprites, the main menu and quit question, item lists, use on a Digimon, order, field techniques, the card folder, Status, digivolution and equipment (ten elements: the three beyond the game's seven show "--" until there is data), and the map (area banner, fast-travel question, Digilog objective). The original draws when the theme is not classic-edit. New `disc:status` pictures (the status sheet's partner portraits, backdrop and map), `x_bind`/`y_bind` and stack layouts for themes, and a higher screen limit. Bindings `field.*` (see docs/ui-field-menu.md). Its screens are drawn on a 16:9 canvas in widescreen, with the status backdrop scrolling behind them, and open and close as the game's do: bands, then cards and panels, then the help, each stretching from its edge (new `sx`/`sy` animation keys), with the cursor ball sliding between rows. In widescreen the map shows its whole width and only scrolls vertically. The Digilog (the quest journal mod) is drawn by the theme too (`field_journal`), with the place's picture at its size, a caption with the place and a badge with the kind of entry. The text atlases of the interface now upload only the rows a new glyph touches (GL and Direct3D 12), which removes a 4 MB upload per glyph; with `DW3_UI_DEBUG=1` the interface logs its frame time, GL time, new glyphs and uploads.

- **The game's arrows stay arrows.** "Button icons" swapped the four arrows of the game's texts for D-pad prompts, so "Strength up!" and the name entry's keys showed a controller button; only the face buttons are swapped now.
- **Fast forward in battle, lighter at x5.** The ticks of a fight that no vsync will show (four of every five at x5) no longer draw their frame; only the one that is shown does, which keeps the frame inside its time and the music from stuttering. With `perf = 1` (or F10) a fight at x2 or more prints to stderr, every 120 shown frames, their mean and worst time.

- **Fast-forward marker moved and redrawn.** The x2, x3 and x5 marker no longer sits at the top right over the battle HUD and the menus' panels: it is a 23x10 pill at the bottom right, under every screen's panels, in the classic-edit frame colours, with a chevron that goes from cyan (x2) to yellow (x3) to orange (x5) and the speed in a small pixel font, the same under every theme.

- **Game language `retrad`**: `game_language` also takes `retrad` (Options, Input tab, and the launcher): it skips the language screen and opens the game in Spanish with the RETRAD retranslation, as the screen's seventh row does.

- **Battle menus redesigned in the classic-edit theme**, in the battle HUD's style (stepped pixel frames, navy fill, cyan bands): one panel for the commands with a hint bar that says what the highlighted one does; technique and item lists with the cost or count on every row, a page footer and the description in the message box's place (the element and damage multiplier for damaging techniques); Switch as two partner cards with portrait, element, attribute, state, level and HP/MP bars; Switch-in, Digivolve and DNA lists with element and level, beside the partner's stats and techniques; the battle report and the Scan panel in the same frames (the Scan panel without the name row the HUD already shows). The command menu hides while one of its menus is open, the cursor ball has no box behind it, a greyed-out row stays readable under the cursor, HP and MP use the game's words in each language, a missing portrait leaves its frame empty, and the partner's close-up keeps the game's own tinted glass under the model with the new frame over it (a theme screen `battle_view_frame` draws over the game's view instead of replacing it). The report's DV EXP display keeps its three choices. New bindings `hud.hp_label`, `hud.mp_label`, `techs.row[].element`, `switch.row[].species/level/element_id/attribute_id/state`, `switch_in.row[]` and `digivolve.row[]` `species/level/element_id/attribute_id`, `pair.species/element_id/attribute_id`, and the theme expression `filled(image, columns, rows, cell)`. The pages' L1 and R1 are the prompts of the pad or keys in use, there and in the field menu's item list.
- **Battle advantage in the classic-edit theme**: the technique menu marks each damaging technique with a green arrow pointing up, bobbing, when the game's own damage formula makes it hit the enemy in front for more than x1 (the enemy's resistance to its element and a family match, worked out as `FIGHTSTG_computeMagicDamage` and `FIGHTSTG_adjustDamage` do) and a red one pointing down when for less (the Scan panel's colours for weak and resists); heals, boosts and statuses get none. The matchup badge under the partner's portrait, which compared the species data's elements, is gone. The arrows read the battle as it is, so they work without the species mod or Scan and follow a rebalanced battle table; the game's damage doesn't change. New bindings `techs.row[].edge`, `techs.row[].mult` and `enemy.weak_elem` (the elements the enemy is weak to) for themes.
- **Species mod**: the attribute, element and weaknesses the classic-edit interface's battle HUD and Scan panel show come from a data mod, `data/mods/species/00-base/species.json`, shipped in both zips, instead of a table built into the exe, and now cover the enemies too (240 species, from `tools/ui_digimon.py`). A folder of your own replaces entries by nameId; `"enabled": false` turns one off, and without any the HUD and the panel show no attribute or element. An attribute or element can be missing on its own (the theme hides just that one); `--check-mods` lists the species folders and any entry left out.
- **Scan command** (Options, Mods, and the launcher; `scan_enemy`, off by default; #26). A seventh battle command, Scan, between Item and Run, with the classic-edit interface, which draws its panel. The camera stays on the enemy, its partner hidden, while the panel shows the enemy's level, attribute and element, its five stats, its resistance to each of the seven elements (green when the game's damage formula makes it weak, red when it resists, stronger the bigger the effect) and the item it can drop with its chance. All of it is read from the battle as it is, so a mod that changes the battle table shows there too. It doesn't use the turn; the cancel button goes back to the commands. Idea by j0an2.
- **3D NPCs on the field** (Options, Mods, and the launcher; `field_npc3d`, off by default). 22 NPC Digimon that Digimon World 2 has a model for (Wizardmon, Gatomon, Gomamon, Piximon, Agumon, Veemon, Leomon, Guardromon, Etemon, MetalGreymon, Garudamon, Datamon and more) can be drawn as 3D models in their idle loop instead of their sprites; each model has its own texture page and atlas, so several share the field with the 3D Agumon. The models are `data/custom/8180.bin` to `8201.bin`, made by the new `tools/dw2_npc.py` from the player's own Digimon World 2 extraction, plus `8202.bin`, the sleeping Airdramon of the Gale Tower, and `8186.bin` and `8187.bin`, the sleeping Gabumon and Biyomon of the Asuka inn, made by `tools/dw1_npc.py` from the player's own Digimon World disc (its model and sleep motion, eyes shut); none is shipped, and without them the sprites stay. Experimental.
- **Custom Battle Digimons** (Options, Mods, and the launcher; `custom_digimons`, with `custom_agumon` and `custom_veemon` one by one; on by default). The Cyber Sleuth Agumon and Veemon no longer replace the disc's models: they live in `data/custom/<file id>.bin` and play while their switch is on, so the original is one switch away. The field's 3D Agumon now has a file of its own (`data/custom/0499-field.bin`, the model with its field motions), so changing the battle model doesn't take its walk and run with it; without that file it uses the battle model in its idle motion.
- **`tools/text_sheet.py`**, the game's texts in a spreadsheet for a retranslation: `export` writes every text file's lines with the Japanese beside the Spanish and an empty Corrected column (`data/retrad/retrad-es.xlsx`, 5 tabs: events, talks, cards, data, menus), and a PT-BR tab with the Japanese, the English as a reference and an empty Portuguese column, with a guide in Portuguese, to hand to a translator (on a workbook that exists, export only adds the tabs it lacks); `check` and `build` take the corrected lines into `data/retrad` as the game's files, for the RETRAD row (below), refusing a line whose tags differ from the original's, a character the font hasn't or a Spanish that changed since the export, and warning about a line wider or a page longer than any in the same file; `restore` takes them out again.
- **RETRAD** on the language screen, a seventh row: Mexico's flag marked RETRAD. and ESPAÑOL. It is the Spanish game (saves, buttons, the port's texts) with the text files of `data/retrad` (`tools/text_sheet.py build`) read before the disc's; without them it is plain Spanish, which stays as it is. The language screen shows five rows, as the disc's, and scrolls to the highlighted one, with bobbing arrows at its right when there are more languages above or below. In RETRAD a line wider than the screen right of where it starts (or than its panel) is cut there and scrolls, held at its start and end, at the font's own size, so a retranslation longer than the original stays readable. Panels that hold a longer text grow to it (the shops' titles, hint bar and question banner, the technique menu's frame), and names that still do not fit their box are clipped to it and scroll (load and save screens, the Digilog, the technique menu).

- **Direct3D 12 draws the stage props and the field's 3D models.** The 64-bit game's default renderer left out the billboards, meshes, particles and falling leaves of the battle stages, and the 3D Agumon and 3D NPCs of the field (they were invisible there); they are now drawn as OpenGL does, hidden by the stage, with the grass trodden down under a fighter. In OpenGL, a field's 3D models can no longer be cut by the depth the last battle left.
- **The game's code is optimised** (`-O2`, it was `-O0`); `build.py --O0` builds it as before. The 32-bit exe has about 1.7 MB to spare below the 16 MB the GPU's tags reach.
- **Less work in fast forward**: the battle's queued software drawing ages only with the frames that are shown, and the fast forward marker, the Skip prompt and their 5 MB texture are redrawn and sent to the card only when they change.
- **Sound through long stops.** When the game stops for longer than the sound queued (a long load), the notes go on from the audio thread for up to a quarter of a second, fading out, instead of being cut.
- **Textures freed**: each reload of a 3D field model left its old atlas (8 MB) on the card.
- **`native.ini` is written whole or not at all**: the in-game options save to a temporary file first, so a crash or a full disk can't leave it cut short.
- **Screenshots (F12) are PNG files named by date and time**; they were BMP files named by the time since the start, which a later session could overwrite.
- **One table of options** (`platform/options_list.h`) for the game and the launcher, checked against `native.ini.example` by a test.
- **Tests**: the platform layer and the launcher are compiled on every push, with four more unit tests (stage effects, props cache, SPU, options) and the toolchain's downloads cached and checked by hash; `tools/run_tests.py --x64 renderers` compares the two renderers' pictures.

## v1.0.0

First stable release: the port's save format no longer has a ceiling for extra Digimon, and the saves stay compatible with the original game and with earlier ports.

- **Digimon mods without the four-mod ceiling.** A mod's form now has an identity of its own: its old `id` (472 to 475), or one made from a new `uid` in its `digimon.json` (made from `author` and `name`, with a warning, when it has none), so mods can be added, removed or reordered without their progress changing hands. The tables are sized at start by the mods present: up to 200 Digimon mods fit the fighters' file (the rest are rejected, and `--check-mods` says so). Also fixed: the Digimon lab's lists overran their memory with more than two extra forms.

- **Extra Digimon saved by identity, without a cap** (`saves/card1.dw3x`). The forms of every mod, their partners' chosen forms and the blast gauges are now saved in a side file beside the card, each slot's part tied to the save it was written with (the one before is kept too, so a cut while saving loses at most the last save); the card keeps its DW3X area for BladeGarurumon and the mods with an old `id`, so older ports read those as before, and existing cards load unchanged. A form whose mod is not installed is kept. The launcher's Export, Import and Restore carry the side file with the card.

- **Blast gauge per turn** (Options, Mods tab, and the launcher; `blast_per_turn`, off by default; issue #30). Each turn of a partner adds 50 to its blast gauge (of 1000); like the Blast items it stops at 999, so only a hit starts the blast. The gauge carries from battle to battle and is saved with the game (in `saves/card1.dw3x`). Asked by justinrowe25-sudo.

- **Fixed: the second copy before a stale save was never made.** When something else (the original game, an emulator, another card) saved a slot with extra Digimon, the port kept `saves/card1.pre-stale.mcd` once and never again, so doing it a second time lost the forms without a copy. It now keeps the last three different cards (`card1.pre-stale.mcd`, `.1.mcd`, `.2.mcd`); the same card read again makes no new copy.

- **DV EXP for the bench** (Options, Mods tab, and the launcher; `dv_exp_share`, off by default; issue #30). A partner still above 0 HP that did not fight gets the Digimon EXP of its selected digivolution after the battle, with its level-ups and skills, but no EXP of its own; the report lists it with 0 EXP. Full EXP Share already gives it, so with that on the option adds nothing. Asked by justinrowe25-sudo.

- **Game language** (Options, Input tab, and the launcher; `game_language` in `native.ini`: `unset`, `en`, `fr`, `de`, `it`, `es` or `ja`; #29). A language here skips the game's language screen at start and opens the game in it; `unset` (the default) shows the screen as before. Takes effect on restart. By Andrew McOlash (amcolash).

## v0.21.3 (beta)

- **Items while confused** (Options, Mods, and the launcher; `sober_disk_shops`, off by default; #24). Wizardmon sells Sober Disk in all ten city item shops, and a confused partner gets a fixed Item row below the six confused commands, which opens the battle's item menu (a healing item, Sober Disk or Energy Disk cures the confusion); cancelling it goes back to the confused menu. Reopen a shop after switching the option. By Zaw Htet Naing.
- **Japanese** on the language screen, as a sixth row (NIHONGO, with Japan's flag). The European disc has every text in Japanese too, and the game the option for it, which its screen never shows; the rows close up to make room, and the label is made of the other labels' letters. Saves stay the European ones and the buttons are the same as in the other languages (✕ confirms). The port's own texts (DIGILOG, the starter packs, the Quit menu) have a Japanese version in kana, like the game's.
- **`build.py --msvc`**: whoever builds the port can also make the 32-bit game's exe on the MSVC ABI (clang for `i386-pc-windows-msvc` with Visual Studio's link.exe, into `build-msvc/`), which gives it the Rich header and the CRT shape a Visual Studio program has. Needs the free Build Tools with the C++ x86 workload and the `SDL3-devel-*-vc.zip` in `third_party/sdl3-vc/`. What is published keeps being built with llvm-mingw, as before.

## v0.21.2 (beta)

- **Fewer false antivirus alarms** (#28). Five of VirusTotal's 74 engines flagged the 32-bit v0.21.0 zip with machine-learning and heuristic labels (no named malware), the kind an unsigned, hand-built exe without the usual marks of a released program gets. The released exes now carry them: a version resource (product, file description, version, company and licence in Explorer's Details tab), a manifest that runs them as the user who starts them, without administrator rights (the launcher had none), no debug info or symbol table (the 32-bit game's exe drops from 12.7 to 4.5 MB), and the PE checksum Windows computes, where it was zero. The game and the launcher behave as before. Reported by RecompLauncher.

## v0.21.1 (beta)

- **x64: no crash in the opening scene of a new game** (#25). An event kept the tasks of its script commands in 32-bit slots, so in 64 bits two of them shared one 8-byte child slot, and running the event's children read them together as one address; it crashed as soon as a scene ran two commands at once, right after Junior's first line. Reported by j0an2.

## v0.21.0 (beta)

- **Skip scenes** (Options, Input, and the launcher; `skip_scenes`, off by default; #15). Square held about two thirds of a second in a cutscene that takes the controls runs the rest of its script at once: no dialogues or waits, walks and the camera at their ends, and the scene's poses, commands, story flags and map changes as it has them. One hold goes on through the scenes, map changes and movies that follow, until the player has the controls back, the name screen opens or a battle starts. While it runs the screen stays black and silent and the game runs at x8; the picture fades back in once, where the player takes over. A cue at the bottom left (the skip button's icon in a ring that fills while it is held, and the word in the game's language) shows whenever a skip is possible, in a panel and font of the field menu's. A field's area banner ("Main Lobby") waits for the skip to end and shows as the picture comes back. The welcome text that opens the name entry screen ("Welcome to Digimon Online...") is skipped the same way. Suggested by Hucaru.
- **Fast forward's corner** in a panel and font of the field menu's, with two arrows before the speed, instead of the debug font on black.
- **Name entry's arrow keys** two pixels wider, with OK four pixels to the left to make room, so the arrows sit in their boxes.
- **Disc reads without a thread**: when the reader thread can't start, every read stays synchronous instead of hanging the next one.
- **Direct3D 12 start-up** releases what it made when a step fails, and the objects it no longer needs once it is up.
- **Launcher's DLL rows** (FSR 3.1, DLSS, DirectStorage) count a file as installed only while its SHA-256 matches; a wrong one is offered for download again.

## v0.20.0 (beta)

- **Sharpen, Brightness, Gamma, Saturation** (Options, Graphics; `sharpen` 0 to 10, `brightness`, `gamma`, `saturation` -10 to 10; all 0 by default, the game's own picture). A post-process pass over the game's picture on its way to the window, not over the movies or the options menu. The sharpening is contrast-adaptive, after AMD's FidelityFX CAS.
- **Scanlines** (Options, Graphics; `scanlines` 0 to 10, off by default). Dark lines between the game's rows, in the same pass.
- **Integer scaling** (Options, Display; `integer_scale`, off by default). The picture is a whole multiple of the game's 240 rows, with bars around it, so that every pixel of the game's is the same size on screen.
- **SMAA anti-aliasing** (Options, Graphics; `smaa`, off by default). The picture's jagged edges are smoothed and the rest is left sharp. Jimenez, Echevarria, Masia, Navarro and Gutierrez's SMAA 1x, as they publish it.
- **FSR 1 upscaling** (Options, Graphics; `fsr`, off by default). With the Resolution below the window's size, the frames with 3D in them (the battles) are enlarged to the window by the upscaling pass of AMD's FidelityFX Super Resolution 1.0 instead of plain smoothing; Sharpen does the rest. For slow graphics cards: at a Resolution that matches the window it has nothing to do.
- **Preset** (Options, Graphics, first row). Original, Enhanced or Remaster set the tab's options at once; it reads Custom when they are at none of the three.
- **Reads from the disc on their own thread.** The game asks for a file and goes on drawing while a thread reads it, as the console's drive did, instead of waiting for the disk. On a hard disk, the first battle no longer stutters when its files load.
- **No console window.** The game is built as a window's program: started from the launcher or Explorer, no black console window opens with it.
- **log.txt** (launcher, Tools): the game started from the launcher now writes what it reports there. The launcher pointed to it after a failed start, but nothing wrote the file.

**x64 build** (new: `dw2003-native-x64.zip`, for 64-bit Windows; the 32-bit `dw2003-native.zip` stays, OpenGL only). What only it has:

- **FSR 3.1** (Options, Graphics, Upscaling: Off, FSR 1 or FSR 3.1; `fsr = 2`; the Direct3D 12 renderer only). AMD's temporal upscaler over the frames with 3D in them, fed with the game's own depth, motion and jitter. It is loaded at run time from AMD's two FidelityFX DLLs, which the player puts next to the exe; without them it stays off.
- **FSR 3.1 files** (launcher, Settings, Graphics): downloads AMD's two DLLs from the FidelityFX SDK's tag v2.4.0 next to the game, each checked by its SHA-256. The port itself carries none of AMD's binaries.
- **DLSS** (Options, Graphics, Upscaling: Off, FSR 1, FSR 3.1 or DLSS; `fsr = 3`; the Direct3D 12 renderer, an NVIDIA RTX card). NVIDIA's temporal upscaler through Streamline, over the frames with 3D in them, fed with the same depth, motion and jitter as FSR 3.1. The mode is a row of its own (Upscaler mode, `upscale_mode`: DLAA, Quality, Balanced or Performance, Quality by default) and, for DLSS and FSR 3.1, it sets the render size instead of Resolution: 100, 67, 58 or 50 % of the picture's height, rounded to whole 240 rows of the game's (at 1440p: 6x, 4x, 3x, 3x). DLSS gets the picture in the game's 4:3 with square pixels, stretched over the window when shown, and is told the mode nearest to the real render ratio, since it refuses sizes outside a mode's range. It is loaded at run time from NVIDIA's four Streamline files next to the exe; without them, or on another card, it stays off. Needs a restart to take effect.
- **DLSS files** (launcher, Tools): downloads NVIDIA's Streamline SDK release v2.14.16 from GitHub and keeps the four DLLs next to the game, each checked by its SHA-256. The port itself carries none of NVIDIA's binaries.
- **Renderer** (x64 build; Options, Display, and the launcher; `renderer`: Auto, Direct3D 12 or OpenGL, Auto by default). The 64-bit exe carries both renderers and picks one at start: Auto takes Direct3D 12 where the graphics card has it, else OpenGL, and OpenGL takes over on its own if Direct3D 12 fails to start. Direct3D 12's DLLs are loaded at run time, so the exe starts on a system without them. Needs a restart. The 32-bit build stays OpenGL only, and the launcher shows neither this row nor Direct3D 12's extras (FSR 3.1, DLSS, DirectStorage) next to it.
- **DirectStorage reads** (Windows, x64 build). With Microsoft's `dstorage.dll` and `dstoragecore.dll` next to the exe, the reader thread asks DirectStorage for the files instead of reading them itself; without them, or if it fails, the thread's plain reads stay. Measured on a hard disk, a SATA SSD and an NVMe, the game's small reads take the same either way today; it is there for the larger files mods will bring. The port carries none of Microsoft's binaries, and DirectStorage's usage reports to Microsoft are switched off.
- **DirectStorage files** (launcher, Tools): downloads Microsoft's two DLLs from the DirectStorage 1.3.0 NuGet package next to the game, each checked by its SHA-256.
- **The boot image while Direct3D 12 starts** (x64). DLSS takes a few seconds to start (NVIDIA's Streamline); meanwhile the window shows the game's own boot image, with a line saying what is starting, instead of nothing. Upscaler mode is listed only while FSR 3.1 or DLSS is picked.

## v0.19.7 (beta)

- The Digilog no longer gives away the Qing Long Chief while the Digi-Egg of Sincerity is still being looked for: the step is titled after the egg, and once the swamp's wall is down it only says to go through it.
- The Digilog's titles that are wider than their box (the list's rows, the entry's title) are cut at the box's edge and scroll left, then start over (the chosen row's, and the entry's).

## v0.19.6 (beta)

- **Tech visual upgrade** (Options, Mods; on by default; `technique_visuals`). The players' magic techniques that use the scripts 9 and 13 take their projectile, launch sprite and sound, impact and stage from `technique_visuals.ini`, next to the exe, instead of the generic light ball. Off plays the game's own, and it switches in game for the next technique. Also in the launcher's Mods tab. The scripts are prepared at start from your own disc into `data/generated/`; your `data/mods` files win over them. Thanks to Zaw Htet Naing (#21).

## v0.19.5 (beta)

- **Crest fix** (Mods, off by default; `fix_equip_stacking`). The game switches off Search Crest and Counter Crest when the partner wears a weapon that poisons, paralyses, confuses, knocks out, drains or hits critically. With the option they work beside such a weapon, except Search beside a critical weapon, which sets the same bonus. Triple Crest is unchanged: a triple hit skips the weapon's effect.
- The options menu (Esc / Select) scrolls a tab with more rows than fit, with a white thumb like the game's own scroll bars.
- The options menu looks like the game's own menus: its navy panel and frame, the chosen row's bar and the game's font, also from the language selector, where the game has not loaded it yet.

## v0.19.4 (beta)

- The Digilog's DDNA quests send you to the DRI agent first (Johann, Jimmy, Kazuki, Michael, Ken, Yuji, Yang, Bob) with the party level total the agent asks for, and to the Digimon once the agent has made the request. They show up when the agent's field has been visited.
- **Form name in battle** (Graphics, off by default; `battle_form_name`). The battle HUD names the partner's current form, which follows a digivolution, instead of its base form. It changes when the digivolution swaps the model, not when the form is chosen. A name wider than the name box is shrunk to fit.
- The item shop's confirmation shows "Comprar" and "Vender" in Spanish; the disc has "Buy" and "Sell" in English there.
- The Digilog follows Sepikmon's mask after it is found: who knows of it in Asuka City, who holds it in the Asuka Sewers, then back to Sepikmon for the Smelly Herb.

## v0.19.3 (beta)

- The Digilog follows more of the story's steps within a step: the Seiryu Leader (Tom's word, the Protocol Ruins, MasterTyranno), the Blue Card (the Guilmons, the fake, the Trickster), Nami's word on the Symbol of Sincerity, the Agumon Suits (Master John, the couple, the man in the sewers, Kail), the search for Teddy in the Admin Center and the Staff Pass (Keith and Nick, then the hideout). The TNT Ball's step points at Tyranno Valley.
- The Digilog shows the Crony ID's quest as soon as it can be done and only while it can (one step of the story), so that it isn't missed; before, it showed once it was too late.

## v0.19.2 (beta)

- The Digilog follows the steps within a quest: its description, its place's picture and the map's objective show what it asks for now, by the game's own flags. For now the Tree Boots (Hide's card, Debbie, Veemon's hide and seek), Sepikmon's mask and the bomb for Bios Swamp's wall. The Tree Boots show up once Plug Cape has been visited.

## v0.19.1 (beta)

- Fast travel takes you there at once: Yes on the map screen fades to the area's field, instead of waiting for the menu to be closed.
- Fast travel only works from where you could walk out to another area at that moment: not from a room only an event lets you leave, nor from a place the story has shut. There, X on the map sounds the cancel.
- The Digilog's keys at the foot no longer run into each other when the map's key shows: the tabs' key reads LIST.

## v0.19.0 (beta)

- The Digilog's pictures of the fields are JPEG: about 8 MB in `data/postcards` instead of 29. The game makes them again by itself the next time it starts and removes the PNGs.

## v0.18.11 (beta)

- The Digilog's pictures of the fields make themselves: the first time the game starts it draws each field (its map and its objects) from your own game files into `data/postcards`, apart from the game, in a few seconds; the journal shows each one as soon as it is there. Nothing to run by hand, and none ship. Delete the folder to have them made again.

## v0.18.10 (beta)

- The Digilog has a layout of its own, in the menus' colours: a title and the tab at the top, the list on the left with its count and page, the chosen entry on the right (its field's picture with the place's name on it, the title and its kind's badge, how it stands, and a side quest's reward), its description below and the keys at the foot.
- The Digilog's pictures of the fields come from your own disc: `python tools/postcards.py <dw3fe.exe>` draws each field with the field editor into `build/data/postcards` (a build from source; they are the game's art, so the release has none). Without them the frame shows a cross.
- The Digilog marks a side quest that needs an item first: while you lack it, its status shows NEEDS and the item's name. Tree Boots (Veemon) asks for the Folder Bag.
- The D-pad's arrows in the game's own texts follow the icons chosen, as the face buttons do: the keys bound, or the pad's D-pad.
- The shops' lists name the key or button that turns the page (Q / E, LB / RB, L / R...) instead of always L1 and R1.
- Cancel on B shows On when either the swapped keys or the swapped gamepad buttons are in place, so a custom binding on the other half no longer leaves it showing Off.

## v0.18.9 (beta)

- The launcher moves with the arrows where it makes sense. On the home screen, Left and Right walk the bar (Play, Settings, Saves, Tools, language) and Up and Down move between it and the buttons under it, where Left and Right swap Play and Quit. In Settings, Up from the first row reaches the tabs, and Left and Right switch them.
- **Menu cursor wraps** (Options, Input; off by default). Up from the first row goes to the last, and down from the last to the first, in the field menu, the item lists and shops, and the techniques list (who uses it, which, and whom it heals). The other menus keep stopping at their ends. Also in the launcher's Input tab. Thanks to Hucaru (#14).
- **Cancel on B**: a row in Controls (options menu, Input tab; and the launcher's Input tab) that swaps Triangle and Circle, keys and gamepad buttons, so the game's cancel is on B. It is a remap: the icons in the game's texts follow it, and pressing it again undoes it. The row, before the list of buttons, shows On or Off. Thanks to Hucaru (#14).
- The launcher's settings list scrolls with the wheel by itself (three rows a notch) and the selection goes to the row under the pointer, instead of the selection jumping row by row and fighting the pointer; its scroll bar is wider, leaves the values clear and can be dragged with the mouse, its thumb lighting under the pointer and when held.
- **Menus in fast forward** (Options, Input; off by default). With fast forward on, a menu's cursor repeats at its normal pace when a direction is held, instead of at the game's speed. Also in the launcher's Input tab. Thanks to Hucaru (#19).
- **Skip PRESS START** (Options, Input; off by default). The title screen shows New game and Continue as soon as its intro ends, without waiting for Start. Also in the launcher's Input tab. Thanks to Hucaru (#17).
- **Heal on level up** (Options, Mods; off by default). A partner that levels up in a battle gets its HP and MP back in full; its Digimon's levels do not heal. Also in the launcher's Mods tab. Thanks to Hucaru (#18).
- **Inactive window** (Options, Display; off by default). While the game's window is not in front, nothing happens as before, the sound is muted, or the game is paused until the window is back. Also in the launcher's Display tab. Thanks to Hucaru (#16).

## v0.18.8 (beta)

- **Script mods** (`data/mods/scripts/<fighter>/<script>.json`): a fighter's battle script (its attack, hit, KO and evade scripts) as a list of commands that replaces the game's, e.g. `{"schema_version": 1, "commands": [{"op": "sound", "sound": "punch"}, {"op": "end"}]}`. A sound command can play a sound of the library, one of the game's (1 to 89), the hit's sound, or the game's own on a result 3 hit. A file that is wrong is rejected with the reason and the game's script runs; `--check-mods` lists them. Options > Mods > Custom scripts switches them off in game (also `native.ini` and the launcher's Mods tab). The model viewer (v0.18.5) edits the scripts in its Fighter tab and saves these files.

## v0.18.7 (beta)

- **A sound library** (`data/mods/sounds/sounds.json`): WAVs of that folder, each with a name and a volume, and a `replace` table that says which of the game's battle sounds (1 to 89) each one replaces, e.g. `{"sounds": {"punch": {"file": "punch.wav", "volume": 1}}, "replace": {"57": "punch"}}`. A replaced sound plays the WAV wherever the game plays it (hits, steps, falls, effects' casts), to its end. Options > Mods > Custom sounds switches it off in game, and `--render-sounds` never replaces, so the game's own stay available. WAVs load when they first play, or a frame at a time at start-up for the ones that replace a sound. The model viewer (v0.18.4) has a Sounds tab to import, name and assign them.

## v0.18.6 (beta)

- **An effect's sound replaces the game's hit sound** (v0.18.5 mixed it with the game's). With Custom sounds on and a sound in the effect's folder, only that sound plays; with it off, or no sound in the folder, the game's own plays. A hit that is a result 3 always keeps the game's. WAVs load the first time they are needed, not at start-up, so nothing stalls a hit.
- `dw2003.exe --render-sounds DIR [list]` plays the game's battle sounds with its own sound code and writes each as `DIR/<index>.wav`, with no window or audio device. The launcher does it for all of them into `data/sounds` after reading the disc, and once at start-up on an install that doesn't have them (or whose `data/sounds/version.txt` is older), in the background. A render that fails is not retried at every start. The model viewer (v0.18.3) uses them for its Original sound buttons.

## v0.18.5 (beta)

- **Custom effects and Custom sounds** (Options, Mods; on by default). Custom effects plays the battle effects' own images (`data/mods/effects/`) instead of the game's; off plays the game's own. An `effect.json` can also give the folder a sound (`{"sound": {"file": "hit.wav", "volume": 1}}`: a WAV of up to 10 s, any rate or channels, volume 0 to 4) that plays when the effect starts, mixed with the game's own; a folder with only a sound needs no PNGs. Both switch in game and show at the next effect. They are also in `native.ini` and in the launcher's Mods tab.
- The launcher's Tools tab shows an **Update** button, with the new version, to the right of Open on the model viewer's and the field editor's rows when a newer release of that tool is out, instead of one row for both. Left and right move between the two buttons; the mouse picks by where it clicks.

## v0.18.4 (beta)

- **Save anywhere** (Options, Mods; off by default). The field menu gets a SAVE row that opens the game's memory card screen from wherever you stand; loading that save puts you back at the same spot. The slot shows the area and the place's name. Cancelling returns to the field. A save made this way can show a wrong place name in the original game or an emulator. Thanks to Hucaru (#2).
- **Quit** in the field menu asks "Do you wish to quit the game?" with TITLE MENU, DESKTOP and CANCEL (shown in the game's five languages), and the options menu (Display tab) has a Quit game row. Thanks to Hucaru (#1).
- The launcher's Mods tab has the Full EXP Share and Save anywhere rows.
- Fixed: the launcher's "Your team" showed the slot with the most play time instead of the last one saved.

## v0.18.3 (beta)

- **Full EXP Share** (Options, Mods; off by default). Every party partner still standing at the end of a battle gets the full EXP, even if it did not fight, and its selected or used digivolutions the full Digimon EXP; knocked-out partners get neither. Thanks to Zaw Htet Naing (#13, #12).
- For mod authors: `dw2003.exe --check-mods` lists the Digimon mods in `data/mods/digimon` (loaded, disabled, rejected or skipped, with the reason and any warning) and exits with the number rejected. It prints to standard output, so redirect it to a file (`dw2003.exe --check-mods > mods.txt`).
- If the game cannot allocate memory at start-up it now says so in a message box and exits, instead of crashing.
- For builders: `build.py` stops when `dw3_decomp` is not at the commit the port was made against, or has uncommitted changes (`--allow-decomp-mismatch` overrides it); it also fails on a new unimplemented PsyQ function (`tools/stubs.baseline`), records what built it in `build/report.md`, and the repository's tests run on GitHub Actions (`tools/run_tests.py`).

## v0.18.2 (beta)

- **A Digimon mod's `like` is checked.** It must be a partner of the game's fighters' file (259, ExVeemon's, by default); a mod that points at one that isn't there is rejected and the log says so, where before it loaded and its record was silently left out.
- The effects' and the stage props' JSON files (`effect.json`, `stages.json`, `props.json`) are read by the same strict reader as the manifests: a name twice, a malformed number, text after the value or a file over 4 MB is now reported in the log, with its line, instead of being let by.
- Fixed: looking up a fighter in the fighters' file could read outside it when the file's list started at a word near 4 GB.

## v0.18.1 (beta)

- Fixed: the launcher's updates (the port's and the tools') never unpacked: the path of Windows' tar had a tab in it, so tar never started. Versions before this one still can't update from the launcher; unpack this release by hand once and they can.

## v0.18.0 (beta)

- **Digimon mods are checked.** Each `digimon.json` is read by a stricter JSON reader (`platform/json.c`: limits on size and depth, every
  allocation checked, real escapes and UTF-8, JSON's number grammar, a name twice in an object refused, `true`/`false`, nothing after the value) and validated: a wrong type, a number out of its
  field's range, fewer than six techniques, a model that isn't there, isn't a model file or has fewer entries than `subs` asks for, `pair.scripts` past its scripts, a name or help that isn't plain ASCII, a missing English help, or a `fid` that is a file of the
  game's disc rejects the mod, and the log says why. Folders are read in the order of their names, and mods that clash on id, fusion pair or
  effect id are all left out. `schema_version`, `author` and `version` are accepted; `enabled` takes `true`/`false`.
- Fixed: a manifest with fewer than six techniques read outside the techniques table; a `template` out of range and a Digimon's HP/MP above 255 or at 0
  are now refused or held in the byte they live in.
- Fixed: the stage mods' files were read without checking the file's size or a failed read.
- New tests: `tools/test_json.c`, `tools/test_mods.c`; `test_effect_stages` now runs on the real JSON reader.

## v0.17.8 (beta)

- **The launcher updates the port.** When a newer version is out, the "New version" chip downloads it, installs it over the old files and
  restarts the launcher; settings, saves and data stay. It asks to close the game first and never stops it.

## v0.17.7 (beta)

- **Digimon mods are folders now.** `data/mods/digimon/<name>/digimon.json` adds a Digimon partners can learn (stats, techniques with
  their texts, what it is learnt with, an optional fusion), with no change to the port; the README lists the fields. Flamedramon is the first:
  `dw2-extractor/flame_dcb.py` writes its manifest beside its model. BladeGarurumon stays built in, made from the game's own files.
- Changed: to turn a Digimon mod off, set `"enabled": 0` in its manifest (or move its folder); `flamedramon = 0` in `native.ini` no longer
  does anything. Flamedramon has no switch in the options menu or the launcher.
- Fixed: the DNA fusion into Flamedramon left the end of its attack's sound looping until the next map or fight; it now stops with the attack.

## v0.17.6 (beta)

- Changed: the Mods tab no longer shows the Flamedramon row. Its model can't be shipped, so players found a switch they couldn't turn on.
  If you make `data/mods/7120.bin` yourself the game still offers it; `flamedramon = 0` in `native.ini` turns it off.

## v0.17.5 (beta)

- Fixed: Check for updates could say it couldn't reach GitHub when GitHub's API was refusing the request. The launcher now reads
  the public releases feed instead, so it no longer uses the API at all.

## v0.17.4 (beta)

- Fixed: downloading or updating the model viewer or the field editor could fail at once at 0%, depending on the connection.
  The launcher no longer needs GitHub's API for them, which limits how often an address can ask.
- If a request still fails, `launcher.log` now says why (its HTTP status or WinHTTP error).

## v0.17.3 (beta)

- **Launcher: tool updates.** It now also checks for new versions of the model viewer and the field editor, at start and with
  Check for updates. If one is out, Tools shows an **Update tool** row; your settings and the tool's data stay. Close the tool
  first. Tools the launcher downloaded before this version are offered the latest release once, as it can't tell their version.

## v0.17.2 (beta)

- Fixed: 3D lines, like the wireframes of a digivolution, were wide and blocky at higher render scales. They are now thin and
  follow the model smoothly; 2D lines in menus stay as they were.

## v0.17.1 (beta)

- Fixed three crashes, reported by players and fixed by j0an2:
  - walking to an exit before the partners are called (a balloon drawn without its actor);
  - opening the Weapons list of the item menu (the category of no item);
  - calling Digmon or Submarimon (the field's saved position read from the player's missing actor).

## v0.17.0 (beta)

- **Extra Digimon belong to the save they were made with.** If a save slot is written by the original game, an emulator or a
  card from elsewhere after the port's, the port no longer attaches the old forms to the new save: it leaves them out and keeps
  a copy of the card as `saves/card1.pre-stale.mcd` before its next save. A save that has extra Digimon still loads in the
  original game, but without them.
- **Launcher** (`dw3launcher.exe`): the disc's first reading moves here from the game, with Play, Settings (every option
  with its description, the controls' keys and gamepad buttons, the mods with their credits), a notice of new versions
  and Tools.
- **Saves page** in the launcher: what each slot of the memory card holds and whether its extra Digimon still belong to the
  save, **Export card** (a backup, or to play on another computer), **Import card** (a PlayStation or emulator `.mcd` works)
  and **Restore last copy**. Every import or restore keeps the card you had in `saves/backups` first.
- The launcher has a language picker with flags at the end of its top bar, and a DW3 icon (also the icon of `dw3launcher.exe`
  and `dw2003.exe`).
- **Tools**: the launcher downloads the model viewer and the field editor from GitHub, sets them up to read the port's
  data and opens them; one already beside the port is used as it is.
- Fixed: the game couldn't start from a folder with accents or other non-English letters in its path (Windows 10 1903
  or later).
- Reading the disc also writes `data/names.txt`, the disc's file names, which the model viewer reads.
- **Effects by Digimon level**: a mod can have images for Rookies, Champions, Ultimates and Megas
  (`data/mods/effects/<id>/champion/` and so on), each folder with its own timing, and `stages.json` says which partner is
  what. A level with no images plays the nearest lower level's, then the base mod, then the original. The model viewer's
  Effects tab makes them: pick the level and drop the PNGs on the window.
- `"active": 0` in an `effect.json` leaves that folder out.
- Fixed: critical hit images could show on an item's or a missed attack's effect, after an earlier critical hit, and a
  double-magic technique only counted its last hit's critical.

## v0.16.0 (beta)

- **Flamedramon as a DNA fusion in the Tag menu**, like Paildramon: a partner with ExVeemon tags a partner with Greymon
  (either way round) and the pair fuses into Flamedramon, using the game's own DNA animation (dark stage, entrance, the
  form's attack, the white flash back). The attack is one of its three signatures, chosen at random, played inside that
  same stage. The fusion costs 100 MP each and is fire. It needs the same `data/mods/7120.bin` as Flamedramon itself.
- **More than one pair per Digimon**: the game's data holds a single Tag partner per form; the port now keeps a table of
  extra pairs, so a form can fuse with several.

## v0.15.1 (beta)

- Fixed: Flamedramon's eyes were half shut in its normal pose. They stay half shut only in the weak pose (a quarter of its HP or less).

## v0.15.0 (beta)

- **Flamedramon's signatures** are Digital Card Battle's three fire attacks, with the animation, camera and effects of that
  game: Fire Rocket (60 MP, power 300), Knuckle Fire (84 MP, 480) and Express Claw (four hits of 150, 110 MP), learnt at
  levels 50, 70 and 85 and shown as signature techniques with their own descriptions. It now needs ExVeemon and Greymon at
  level 40, and its model is `data/mods/7120.bin` (made by dw2-extractor).
- **Textured fire that moves**: Digital Card Battle's effect models scroll their texture as the original did, in their own
  VRAM page. Only those effects (452-458) do; every effect of the game is as it was.
- **Flamedramon** (options menu, on while its model is in `data/mods/7120.bin`): a 46th Digimon of its own, from Digimon
  World 2. A quick fire attacker (strength and speed high, fire-immune, weak to water) with six techniques of its own
  (Ember Jab to Express Claw); learnt with ExVeemon and Greymon. The port
  now holds a list of extra forms rather than one. `--give 472` gives it to every partner on a load (a development aid:
  it goes into the card on the next save, so use a copy).
- **BladeGarurumon's progress is kept in the save file's own spare space.** The memory card file has 2 KB at its end that
  the game never reads or writes; each save slot now has an area there for the forms the port adds (BladeGarurumon, and
  the ones to come), with a checksum and a version. The game's own bytes are unchanged, so a card is still a standard one.
- **Saves made before this are carried over**: loading one reads BladeGarurumon from where it was kept before, and the
  next save writes it into its area. It is also still written where it was, so such a save still loads in the previous
  version with its progress. The first time a save without an area is read or saved, the card is copied once to
  `saves/card1.pre-dw3x.mcd`.
- The memory card is written to a temporary file and renamed over `card1.mcd`, so a crash while saving can't leave a
  half-written card.

## v0.14.0 (beta)

- **Faster drawing**: the game's own 1x picture (the PlayStation's VRAM, which the game reads back for some textures)
  is no longer drawn in software for every primitive. Primitives are queued and drawn only when something reads or
  writes that part of the VRAM, and only those the read depends on; a frame the next clear covers is dropped. In battle
  the CPU's drawing went from 7 ms a frame to 1.6 ms, and the late frames of a fight from about 12 to 2-7.
- What still has to be drawn in software is 2.7 times faster, pixel for pixel the same.
- Screens with no full clear (the title, loading screens, the step from the EXP screen back to the field) draw what is
  queued three frames later, a little each frame, instead of all at once when the queue fills.
- The first fight's props load faster: a stage's OBJ models are read in 2 ms instead of 26, so the fight no longer
  starts with a 78 ms frame.
- The performance meter's CSV notes why the queued VRAM was drawn on each frame it was.

## v0.13.0 (beta)

- **Props in the fight stages** (`data/mods/fightstages/<id>/props.json`, written by the model viewer's Stages tab):
  billboards (grass, flowers, rocks), falling-particle emitters (petals, snow, embers), the stage's own falling leaves
  and small 3D models (an OBJ with a PNG), placed anywhere in the stage. Up to 100000 billboards, 64 emitters of 5000
  particles, 5000 leaves and 64 models. They are hidden by the stage and by the fighters where those are nearer, bend in
  the stage's wind, and take its fog (or a fog of their own).
- **The grass is trodden down under a fighter**: a blade near a fighter's surface is flattened, so the feet no longer
  clip through it.
- All of it is drawn on the card from tables uploaded once: billboards, particles, leaves and 3D models (a mesh kept
  there, one instanced draw per mesh), so the props cost next to nothing: twelve trees of 6000 triangles take 0.07 ms
  of the CPU, where they took 4 ms.
- A stage's props list is baked into a cache (`data/cache/props_<id>.bin`) the first time it is read, and is read again
  only when the JSON changes. A fight keeps its props through a signature move's own stage.
- **Effects' own pictures no longer hitch** the first frames of a signature move: each effect folder of `mods/effects`
  is read when the game starts and its pictures are put on the card one a frame.
- **Performance meter** (F10, or `perf = 1` in `native.ini`): a corner graph while a fight runs, frames stacked by
  game, drawing and swap against the vsync budget, with late frames marked and the card's times for the scene and the
  props; every frame goes to `perf/battle_<time>.csv`.

## v0.12.0 (beta)

- Fight stages edited in the model viewer (v0.5.0 on: its Stages tab, parts moved, removed or taken from other stages,
  OBJs from Blender) play in battle: saved in the game's own format to `data/mods/`, read instead of the disc's.
- Widescreen battles: the whole interface keeps its shape. The HP panels each sit against their side, with a gap
  between them; the partner's picture, its frame and the gauge against the right edge; the messages in the middle.
- **Battle sky and fog** (options menu, Graphics tab, off by default): the battle's flat background becomes a sky,
  darker toward the top and the stage's own colour at the horizon, and the stage's far side fades into it with
  distance (the stages' painted horizon kept clear), so the arena's edge no longer ends against a flat colour. Each
  stage takes its kind's look from `stages.ini` by the exe: open air, night, rooms (fog toward black), water;
  digital, space and the techniques' backdrops are left as they are. Leaves fall through the forests and parks, carried
  by a gusting wind, among the fighters; the forests' trees sway in it and the clouds of East Wire Forest and Central
  Park drift. The game's own picture (1x) stays as it was.

## v0.11.0 (beta)

- Fast text waits for X to be held a third of a second: a tap shows the page whole, as in the original, and the next
  tap goes on, instead of the tap also skipping the page it finished.
- **Controls** (options menu, Input tab): each PlayStation button's two keys and gamepad button, set by pressing them,
  saved in `native.ini` (`keys_cross = Z, Space`, `pad_cross = a`).
- **Button icons** (options menu, Input tab): the menu's help line, tab ends and Controls page show the icons chosen
  there: PS1 (the game's own in its texts), PS3, PS4, PS5 (the default), Xbox 360, Xbox One, Xbox Series, Switch,
  Keyboard, or Auto by the device used last; from Xelu's free prompts pack (CC0), in `prompts/` by the exe.
- The options menu is drawn four times finer, its text and icons sharp at any window size.
- The game's own texts show the face buttons (✕ ○ □ △, as in "△ Button: Back") with the same icons: the key or the
  pad's button each is bound to.

## v0.10.0 (beta)

- **Effects' own images**: a battle's 2D effect drawn from PNGs in `data/mods/effects/<id>/` (the model viewer's
  export format, at any size, with alpha), and a critical hit's from `critical/` there, which the original doesn't
  tell apart. Drawn by the graphics card in the effect's place. The folder's `effect.json`, which the model viewer
  writes, gives each frame's ticks (1/60 s), an offset, a scale and the blend (alpha or added).
- **Digilog**, the journal (options menu, off by default): a last row of the field menu, its seven-row panel made of
  the game's own tiles. It lists the story's steps so far in the item list's panels and pages, the current one first:
  each with its place (the field banner's own name), whether it is done, and what to do, in the five languages; X
  shows its area on the map and comes back. Left / right turn two tabs: Active (the story's step, highlighted, and the
  side quests found, from places visited: DDNA bosses, old weapons, dungeons, Black Kings, errands) and Done.
- **Objective on map** (options menu, off by default): the map screen blinks the area where the story's next step
  happens, read from the stages' own story events.
- **Fast travel** (options menu, off by default): on the map screen, X on a visited area asks whether to travel there;
  on Yes the home mark moves to it and the menu, as it closes, takes you there. Once you have been to Amaterasu,
  Square switches between the two servers' maps, to travel from one to the other. You arrive through one of the game's own doors into the area that is open at that
  point of the story (or at its start, for the two areas no door leads into). After Flawe's Fast Travel hack; no part
  of it is used.
- The options menu in tabs, Display, Graphics, Input and Mods, turned with L1 / R1 (Q / E or Page Up / Down on the
  keyboard) beside the battle menu's own page arrows, read from your disc.
- **F12** saves the game's picture, as drawn, to `screenshots/` by the exe.
- **VSync** (options menu, on by default): frames wait for the screen's refresh, which ends the tearing in
  fullscreen.
- Battle shadows: the partner's shadow while its commands are chosen (its picture beside the menus turned it off).
- The window, resized from the menu or by Widescreen battles, fits the screen it is on and is centred there.
- **Widescreen battles** (options menu, off by default): battles shown 16:9 with the 3D a third wider, the way
  emulators' widescreen hacks do it; the fields stay 4:3. The window turns 16:9 with it. The menus keep their shape,
  against the left or the right edge; the HP panels, the partner's picture and the messages stretch with the picture.
- **Battle shadows** (options menu, on by default): the Digimon in battle cast their own shape on the ground, along a
  light from above, with soft edges (blurred as they darken the ground once), hidden behind them. The original has none.
- **Perspective 3D** (options menu, on by default): the 3D's textures in perspective, by the depth the GTE gave each
  point, without the PlayStation's warping as the camera moves.
- **Smooth 3D textures** (options menu, on by default): the 3D models' textures filtered between their texels when
  enlarged, their see-through texels left out; sprites, text and the backgrounds stay sharp.
- **True colour** (options menu, on by default): the graphics card keeps the colours at 8 bits a channel, without the
  PlayStation's 5-bit banding in shading and blending.
- **Soft shadows** (options menu, off by default): the shadows under the characters on the field darken the ground
  they fall on, with smooth edges at any resolution, instead of the original's grey disc.
- **Fast text** (options menu, on by default): holding X advances the texts, outside battles and card games. After
  markisha64's Dmw2003FastText.
- **Fast forward:** Tab or R3 cycles x2, x3, x5 and off, with ">> xN" in a corner. The music and the movies keep
  their speed.
- **Extra starter packs** (options menu, on by default): Dragon (Agumon, Guilmon, Veemon), Tactical (Kotemon,
  Monmon, Patamon) and Mystic (Kumamon, Renamon, Veemon), on a second page of the choice, with their own texts in the
  five languages. The lobby shows the pack's partners, each with a greeting, and Veemon celebrates with the others.
- **BladeGarurumon** (options menu, on by default): a 45th Digimon every partner can learn, with Growlmon and Grizzmon
  at level 40. Its DNA model gets MetalGarurumon's animations, retargeted at start from your own disc, and a signature
  of its own, Solar Laser: a technique of its own (444), named in every language. It is kept in save bytes the game doesn't use: cards stay standard, and a PlayStation
  simply doesn't see it.

## v0.9.0 (first public release, beta)

Digimon World 2003 (Europe, SLES-03936) as a native Windows program, built from the
[dw3_decomp](https://github.com/ReGame-Labs/dw3_decomp) C code with the console's hardware rewritten for the PC. A beta
until a full playthrough has been checked: see **Not checked yet** below.

**Setup**

- No Python, no tools: the first run opens a window that asks for your disc image (drop the `.cue`/`.bin` on it, or
  browse), checks it is the European game and reads it into `data/` in a few seconds. The window speaks English,
  Spanish, French, German and Italian.
- Nothing of the game's content in the download: the exe reads the game's own tables from your `data/` at startup
  (`dw2003.fill` says where).
- A formatted memory card on the first run, `saves/card1.mcd`; cards from emulators work.

**Graphics**

- OpenGL 3.3, the 3D drawn 1 to 8 times finer than the PlayStation's 320x240 with its exact points (no wobble), the
  battle models through a depth buffer (no flicker at high resolutions).
- The window sized to your screen (1280x960 on a 1080p one) and the 3D as fine, up to 4x, until you choose in the
  options menu.
- Fullscreen (F11 or Alt+Enter), the PlayStation's dithering on or off, the movies smoothed or sharp.

**Sound and movies**

- The sound chip rewritten: music, effects and reverb from your disc's own presets; the movies with their XA audio.

**Controls**

- Keyboard and gamepad (Xbox pads and any SDL knows): analog sticks with a round deadzone, vibration, plugged in or
  swapped while playing.

**Options**

- Esc (gamepad: Back) opens the options menu, saved to `native.ini`: 50 or 60 Hz (the game's own 60 Hz mode),
  resolution, sub-pixel 3D, depth buffer, dithering, smooth movies, fullscreen, window size, vibration, stick
  deadzone.

**For modders and testers**

- Mods as plain files: `data/mods/NNNN.bin` replaces a disc file, of any size; the
  [field editor](https://github.com/Feerdus95/dw3-field-editor) writes its changes there and in `data/mods/stages/`.
- `--field`, `--at`, `--party`, `--event`, `--progress`, `--set` start straight in a field for tests; `debug = 1` in
  `native.ini` turns on the developers' stage select (F1), the sound and vibration tests (F3, F4) and savestates
  (F5 / F9).
- `--extract IMAGE` reads a disc without the window.

**Not checked yet**

- A full story playthrough, battles in depth (DV, signature, DNA), the card game, and sound and music everywhere.
  Reports are welcome: see the issue templates.
- An `.iso` with 2048-byte sectors plays the movies without sound; a `.cue`/`.bin` is best.

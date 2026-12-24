# Field menu in the classic-edit theme

Sections: "disc:status" (engine), then one per adapter (bindings, patches). Append only; re-read before writing.

## disc:status

Pictures of the field menu (STSTATUS_*), read from the player's own disc at runtime (files/1028 + 1029 the status sheet and its
textures, 1945..1948 the map files), composed as the original draws them (sprite parts from the first to the last on top, nearest
filtering). Nothing of it is shipped. Source of an `image`/`nine`: `"src": "disc:status/<name>"`. Missing disc data: the theme
load names the picture, as for the other disc: sources. Pictures are made when the theme is read; a picture's pixels are the
original's (no scaling).

A "strip" is cells side by side of one size: use `"frames": {"grid": [cells, 1]}` and `"frame": <expression>`. A "box"
(bx, by, w, h) says where the picture sits against the game's own coordinates: place it at (game x + bx, game y + by).

| source | picture | use |
|---|---|---|
| `portraits` | strip of 8 cells of 34x38 (272x38), cell = PARTNER index 0..7 (STSTATUS_partnerAnims order), frame 0 of each, centred by its drawn box, feet kept | `frames: {grid: [8, 1]}`, `frame: "<partner>"` |
| `portraits_idle` | the same cells moving, 408x304: a row per partner, 12 steps of its idle round (STSTATUS_partnerAnims, a step every 13 ticks; rounds of 4 and 6 steps, both whole in 12) | `frames: {grid: [12, 8]}`, `frame: "<partner> * 12"`, `frame_anim: [12, 4.615]` |
| `portrait/N` | one cell (34x38), partner N | |
| `bg` | the backdrop's tile, 96x96, opaque (status sprite 0x1D: two crates and a gap, period 96 both ways) | a `nine` with `slice: [0,0,0,0]`, `tile: true`, any size (fills 4:3 and 16:9) |
| `bg/WxH` | the same tiled to W x H (at most 1024x1024; costs W*H*4 bytes) | a plain `image` |
| `map` | the map, frame 0 of file 1945 (392x352). Box (0, -16): the original draws it at (scrollX, scrollY + 16); the picture's top row is 16 above the map's y 0, so place it at (scrollX, scrollY) of the screen it is drawn on | |
| `map@1` | the same for the second half of the game (Amaterasu, file 1947) | |
| `spots` | strip of 38 cells of 25x25, cell = the sprite id of STSTATUS_spots[i].sprite (1..37, cell 0 empty): the area hexagon. Box (0, 0): place it at (spot.x + scrollX, spot.y + scrollY + 16) | `grid: [38, 1]` |
| `spot/N` | one sprite (N 1..37; 38 is the Sewers', the port's own, `include/native_sewers_icon.h`) | |
| `towns` | strip of 22 cells of 106x97, cell = town id - 1 (STSTATUS_towns index - 1). Box (0, 0), position (town.x + scrollX, town.y + scrollY + 16). Heavy (about 0.9 MB): prefer `town/N` | `grid: [22, 1]` |
| `town/N` | one town sprite, N = the town id 1..22, cropped to its drawn extent from the origin | |
| `pointer` | the free cursor, 3 frames (0x32..0x34, the game plays 0,1,2,1 every 4 ticks), strip of 13x21. Box (-2, 0) | `grid: [3, 1]` |
| `cursor` | the cursor over an area, 3 frames (0x38..0x3A), strip of 39x31. Box (-19, -15) | `grid: [3, 1]` |
| `home` | the "you are here" mark facing right, 3 frames (0x35..0x37, changes every 4 ticks), strip of 30x35. Box (3, -39) | `grid: [3, 1]` |
| `home_left` | the same facing left (0x3B..0x3D, used when the cursor is left of it). Box (-33, -39) | `grid: [3, 1]` |
| `frame/N` | any frame N (decimal) of the status sheet, cropped to its drawn box (the swap arrows are 40 and 41) | |

Every name takes `@1` for the second half where it differs (the spots, towns, pointer, cursor and home sheets come with the map:
files 1945 / 1946 for the first half, 1947 / 1948 for the second). The map's sprites are drawn over the map (z: map under towns
under spots under cursor), as STSTATUS_drawMapScreen does.

### Limits (theme loader)
UI_MAX_NODES 16384, UI_MAX_EXPRS 65536, UI_MAX_SEGS 16384, UI_MAX_STATES 8192, UI_MAX_ANIMS 2048, UI_MAX_TEX 512, UI_MAX_SCREENS 160 (see ui_int.h). A `nine` with `slice: [0,0,0,0]` and `tile: true` now repeats its source over the whole box (for `disc:status/bg`).

## Text (packs_text, the port's own strings)

Appended to the seven tools/packs_text/*.toml (lat.toml only holds RETRAD's differences: it takes spn.toml's for these) and generated into
platform/packs_text.h. Read with `native_packs_text(LANGUAGE)` (the file's offset table: text i at `file + ((u32 *)file)[1 + i]`).

| index | text (eng) |
|---|---|
| 248 | Travel (the cross button's hint on the map) |
| 249 | Asuka Server (square, on Amaterasu's map) |
| 250 | Amaterasu Server (square, on Asuka's map) |
| 251 | Back to Digilog (the triangle hint when the map came from the Digilog) |
| 252 | Back to Menu |

Later ones are listed in tools/packs_text.py's names. Next free index: 500. Whoever adds more appends here first.

## Map screen (screen "field_map", platform/ui_field_map.c)

`patches/src/menus/field_menu/map_screen.c` (STSTATUS_drawMapScreen, when the theme has the screen) pushes `NativeUiMap`
(include/native_ui_map.h) every frame and skips its own sprites, banners and the answers' ball; the screen shows while it keeps coming
and steps aside while the fade to the field runs. Positions are the game's screen coordinates (320x240, the map's top 16 included).
With widescreen on, the map shows whole in width (392 px in the 426 canvas, group `stage_wide`, 8 px down so the top strip does not cover it): the patch
keeps `scrollX` at 0 and the cursor walks the map's width (`native_ui_map_wide`); only the vertical scroll stays. Narrow keeps the game's. The
theme runtime got two small things for it: `x_bind` / `y_bind` (an expression added to an element's x / y) and `layout: "stack"`
(every child at the group's origin, for a repeat of absolutely placed items).

| binding | meaning |
|---|---|
| `field.map.half` | map shown: 0 Asuka, 1 Amaterasu |
| `field.map.scroll_x`, `.scroll_y` | the map picture's scroll: `disc:status/map` goes there |
| `field.map.hovering`, `.pointer` | on an area / the free cursor shown |
| `field.map.pointer_x`, `.pointer_y` | the free cursor (picture 2 px left of it) |
| `field.map.cursor_x`, `.cursor_y` | over an area: its centre (picture at -19, -15) |
| `field.map.frame` | cursor frame 0..2 (the game plays 0,1,2,1) |
| `field.map.home`, `.home_x`, `.home_y`, `.home_left`, `.home_frame` | the "you are here" mark (only on its half's map) |
| `field.map.spot` (list) `[].x` `[].y` `[].sprite` | the area hexagons drawn: visited ones and the Digilog goal while it blinks on; sprite 38, the Sewers, is not in `disc:status/spots`: draw `disc:status/spot/38` |
| `field.map.town` (list of 22) `[].on` `[].x` `[].y` | the towns by id - 1 |
| `field.map.bottom`, `.lines`, `.name1`, `.name2` | the area banner: at the bottom (cursor in the upper half), 1 or 2 lines (0 none), its text |
| `field.map.travel` | X travels (fast travel on and the player can walk out): shows the Travel hint |
| `field.map.asking`, `.choice`, `.question`, `.yes`, `.no` | fast travel's question; 0 yes, 1 no |
| `field.map.can_switch`, `.digilog` | square shows the other map; opened from the Digilog |
| `field.map.hint_back`, `.hint_travel`, `.hint_switch` | the top strip's texts with their button glyphs (switch empty when it can't be shown) |

## Area name banner (screen "field_banner", platform/ui_banner.c)

The game draws the banner on its 4:3 picture; in 16:9 the screen carries its bands on over the window's sides. `FIELDSTG_updateBanner`
pushes `NativeUiBanner` (include/native_ui.h) every frame: `field.banner.dark_up`, `.dark_down`, `.light_up`, `.light_down` (how far each band
reaches over and under y 87), `.line` and `.thin` (the two bright lines are on). Both shipped themes have it.

## Field menu screens (screens "field_menu" and "field_list", platform/ui_field_menu.c)

The game's own menus are replaced when the theme has the screen: `patches/src/engine/menu/field_menu.c` (the menu and the quit question)
and, in `patches/src/menus/field_menu/`, `item_screen.c` (item kinds, the item in use and the member to use it on), `item_list.c`
(the list), `sort_screen.c`, `tech_screen.c` and `card_screen.c` push a `NativeUiField` (include/native_ui_field.h, built with
include/native_field_ui.h) every frame they are up and skip their sprites; every text window of the game is hidden while they push
(`native_ui_field_hide_windows`, 80 ms lapse). Screen "field_menu" shows the cards with a panel beside them and the bands; "field_list"
is the item list. Texts are the game's own (TEXT_STATUS, item and skill names); nothing is a port string. Layouts are the mockups', wide
(426) and narrow (320). The sort popup of the mockups is not a game screen (the original never runs it): it is not drawn.

| binding | meaning |
|---|---|
| `field.panel` | beside the cards: 0 nothing, 1 rows (menu, item kinds, quit), 2 techniques, 3 the item in use, 4 a two-way choice |
| `field.title`, `.title_band` | the title band's text; 0 none, 1 short, 2 long (over 22 letters: the band widens) |
| `field.help_lines`, `.help1`, `.help2`, `.note` | the help band: lines (0 none), the two lines, the right of line 2 (a technique's MP) |
| `field.card` (list) `[].on` `.name` `.partner` `.species` `.level` `.hp` `.max_hp` `.mp` `.max_mp` `.element_id` `.attribute_id` `.health` | the party's cards; `partner` is the portrait: `disc:status/portraits_idle` from frame `{item}.partner * 12` |
| `field.sel`, `field.first`, `field.arrow` | the card under the cursor (-1 none), the card picked first on the order screen (-1), the swap arrow: 0 none, 1 cards 1-2, 2 cards 2-3, 3 cards 1-3 |
| `field.row` (list) `[].label` `.enabled` `.cost` `.icon`, `field.row_sel`, `.row_locked`, `.row_title` | the panel's rows, the one under the cursor, a pick made (cursor stops), the heading of techniques and the choice |
| `field.money`, `.money_on`, `.money_label` | BIT and its panel |
| `field.hp_label`, `.mp_label`, `.level_label` | the game's words |
| `field.item` (list) `[].name` `.icon` `.count`, `field.item_sel` | the list's page (two columns of eight; `icon` 72..99 of `disc:menu`), the cursor (0..15) |
| `field.page`, `.pages`, `.has_prev`, `.has_next` | the list's pager |
| `field.chosen`, `.chosen_icon`, `.equipped`, `.owned`, `.equipped_label`, `.owned_label` | the item in use / under the cursor |
| `field.bg`, `.bg_scroll` | the status mode's scrolling backdrop is up (the menu's first opening has none), its scroll 0..95: `x_bind`/`y_bind` of the tile |
| `field.price`, `.price_label`, `.total` | the inn: a night for each Digimon, its words, the price for the party |
| `field.panel_closing` | 1: the game took the panel away and it stays 240 ms, closing (`field.panel` is still the panel's); the panel groups' `when` animation stretches it out |

The member choice of Status ("Elige un Digimon.") is drawn by this screen too (`status_screen.c`, `nativeMembers`).

Screen "field_inn" is the inn (`patches/src/engine/menu/inn.c`, kind `NUF_INN`): the cards, the inn's name in `field.title`, the money, the
question (`field.panel` 4) and, without enough BIT, the message in `field.help1` while the question is away.

### View, animations

Every `field_*` screen is drawn on a forced 16:9 canvas (426x240) when widescreen is on and the window allows it (`ui_game_frame`, also while a
screen plays its hide animation), whether or not a battle is up; the `wide` / `narrow` groups of each screen pick the layout.

The screens open as the game's own do: bands, then cards and panels, then the help, each stretching from the edge it hangs on
(`anim` keys `sx` / `sy`, the width or height alone about the node's `pivot`), and close in the reverse order (`on: "hide"`; a screen's
data outlives its last push by 80 + 300 ms). The flat screens (list, Status, digivolve, equip) group their nodes in zones `z_top`, `z_left`,
`z_mid`, `z_right`, `z_help` for it. The row cursor's ball slides in and the selection bar fades in on `change` of `field.row_sel`.
`field_menu` and `field_list` replace each other without hide animations (`ui_screen_cut`).

A `when` animation with `out` (seconds) plays back once its condition no longer holds, and its node is drawn until then though its `visible`
no longer holds. Where the game fades the screen to black, the patched code calls `native_ui_dim(level)` every frame: the theme goes dark
with it, and at full black its closing screens are cut. The CARDS page, the album, the folders and the card shops do.

Components: `fm_card`, `fm_card_n`, `fm_row`, `fm_row_n`, `fm_tech`, `fm_tech_n`, `fm_choice`, `fm_item`. Frames: `fm_list_items.png`,
`fm_list_techs.png` (the mockups' panels; `g2_list_*` stay the battle's), `fb_card_first.png`.

## Status screen (screens "field_status", "field_digivolve", "field_equip", platform/ui_field_status.c)

`patches/src/menus/field_menu/status_screen.c` (the "¿Hacer?" hub), `digivolve_panel.c` and `equip_panel.c` push a `NativeUiStatus`
(include/native_ui.h, `native_ui_fstatus`) every frame they are up and skip their own drawing and text windows while the theme has the
screen: `mode` 1 shows field_status, 2 field_digivolve, 3 field_equip. The card is `field.status.card` (one item, same fields as
`field.card[]`; the screens use the MENU section's `fm_card` / `fm_card_n`, which also read `field.sel` and the `field.*_label` words).

| binding | meaning |
|---|---|
| `field.status.mode`, `.state` | mode as above; digivolution state 1 own entry, 2 slot, 3 question, 4 answer, 5 techniques; equipment 1 slots, 2 items |
| `.sel`, `.sel2` | row under the cursor / the row chosen before it (-1 none) |
| `.title`, `.help1`, `.help2`, `.help_lines` | title band; help band lines (0..2 lines) |
| `.exp`, `.tp`, `.exp_label`, `.tp_label` | EXP and PE |
| `.stat` (16) `[].value` `.after` `.dir` `.cut` `.shown` | 6 stats, 7 resistances, 3 extra elements (-1 none: shown as "--"); `after`/`dir` the equipment preview; `cut` reduced; `shown` = after when it changes |
| `.slot` (3) `[].name` `.level` `.on` `.active` | the partner's Digimon slots |
| `.entry`, `.entry_level`, `.level_label` | digivolution: the Digimon shown and its level (-1 none) |
| `.option` (2) `[].label` | the choice's rows / the question's rows |
| `.tech` (6) `[].label` `.icon` `.kind` `.on`; `.mp_cost`, `.mp_label` | techniques (kind 1 own, 2 passed on); MP of the one under the cursor (-1 none) |
| `.eq` (6) `[].label` `.icon` `.empty` `.grey` | equipment slots (grey: left hand of a two-handed weapon) |
| `.slot_label`, `.slot_name`, `.slot_item`, `.slot_item_icon` | equipment items: the slot being filled |
| `.item` (count of rows) `[].label` `.icon` `.qty` `.ok` `.none`; `.more_up`, `.more_down` | the page of up to 8 rows (`none`: the row that takes the item off) |

The element rows 7..9 (Hielo..Naturaleza extras) stay -1 until the game has data for them. Equipment rows of the item list scroll in the game
(`more_up`/`more_down` are its arrows).

## Digilog (theme screen "field_journal", platform/ui_field_journal.c)

The mod's journal (`patches/src/menus/field_menu/item_list.c`, `journalPanel` and the flat boxes) is drawn by the theme when it has the screen:
`pushJournal` pushes a `NativeUiJournal` (include/native_ui_field.h, `native_ui_journal`) every frame it is up, worked out from the journal's own
state so the screen can open with the panels, and the game's boxes, text windows and cursor are not drawn. The tab, cursor, pages and the map
jump are still the game's. Layout: the title band left and the tab band right, the list (8 rows of 14, the pager) and the entry's panel (its field's
picture 192 x 50, 136 x 50 in 4:3, cover-fitted, with the place as a caption and the kind as a badge; title, status, reward box), the text and the keys in the foot band.

| binding | meaning |
|---|---|
| `journal.tab`, `.title`, `.tab_label`, `.list_label`, `.count` | tab (0 active, 1 done) and the texts of the bands |
| `journal.page`, `.pages`, `.has_prev`, `.has_next` | the pager (page from 1) |
| `journal.row` (8) `[].text` `.main`; `journal.sel` | the page's entries (`main`: a story step still to do, drawn blue); the entry under the cursor (-1 none) |
| `journal.has_entry` | 0: the tab is empty, nothing below is set |
| `journal.kind`, `.kind_label`, `.name` | 0 story, 1 side quest, 2 done; the badge text; the entry's title |
| `journal.place`, `.has_place`, `.has_picture`, `.picture` | its field's name and its picture (an image value, 624 x 200, `postcard_surface` in postcards.c; no picture yet: the cross) |
| `journal.status`, `.record_label`, `.status_label`, `.need` | 0 in progress, 1 done, 2 needs an item (`need` is its name) |
| `journal.reward`, `.reward_label`, `.reward_icon` | a side quest's reward (icon 72..99; 0: none) |
| `journal.help1`, `.help2`, `.can_map`, `.hint_select` `_tabs` `_back` `_map` | the entry's text (two lines), cross shows its area, the foot's keys |

Components `dl_row` / `dl_row_n`; frames `dl_*.png` (tools/ui_frames.py, `digilog()`). The selected row's title scrolls (marquee); the others are cut.

## Minimap (`field_minimap`, `field_minimap_full`)

Adapter `platform/ui_minimap.c`, fed by the patched field (`field.c`, `include/native_ui_minimap.h`). The map itself is an image value the adapter draws; the screen gives its frame, place and words. The original interface has its own theme folder, `assets/ui/classic`, with these two screens alone, read only while the option is on.

| binding | meaning |
|---|---|
| `minimap.smooth`, `.pixel` | the corner's map, in classic-edit's look (72 x 54 units and 1 more round it, which the sensor colours) or the Tree Boots' radar's (70 x 56, a pixel a unit: `"filter": "nearest"`) |
| `minimap.smooth_full`, `.pixel_full`, `.wide` | the whole map, 168 high and 214 wide, or 280 when `wide` is 1 |
| `minimap.level` | the sensor: 0 off or nothing here, 1 far, 2 near, 3 at hand |
| `minimap.name`, `.exit_label`, `.person_label`, `.goal_label`, `.has_goal` | the place's name and the legend; 1 when an exit leads to the objective |
| `minimap.has_cardmon`, `.cardmon_label`, `.legend_x[n]` | 1 when Cardmon's zone is in the map (`cardmon_zone`); its word; where the legend's entry n starts (0 exit, 1 person, 2 objective, 3 Cardmon): closer together when the four are there |
| `minimap.cardmon_pack`, `.cardmon_w` | the booster Cardmon gives in this map (the common one), by its number as the item is named ("9b"; in Japanese its name), and where it goes: the width of the word and a space |
| `minimap.has_climb`, `.climb_label`, `.has_drop`, `.drop_label` | 1 when the map has ladders open now (drawn as ladders, foot to top: the slot's x, y and (arg - 1) × 16), and its word; the same for ledges to jump down from (violet triangle down). Texts 273 and 274 of `packs_text`; the signs `frames/mm_climb.png` and `mm_drop.png` |
| `minimap.legend_y[n]`, `.legend_rows` | the legend in two rows when its entries don't fit in one (n 4 ladder, 5 drop for `legend_x` too): -4 and 11 down; the panel is then 10 units taller (`mm_*_panel2.png`) and 5 higher |
| `minimap.hide_label`, `.hide_w`, `.key`, `.has_key`, `.key_text` | what L2 does, that text's width, and L2's prompt (its text when it has no picture) |

Frames `mm_*.png` (tools/ui_frames.py, `minimap()`).

## Tamer (`field_tamer`)

`tamer_level`'s screen, in both interfaces: `tools/ui_tamer.py` writes `screens/field_tamer.json` and the `tamer_*.png` frames of the two themes (edit the script, not
the json). The game's side is `include/native_tamer_menu.h`, which pushes a `NativeUiTamer` every frame; `platform/ui_field_tamer.c` places its parts. Every binding,
with what it is, is in `bindings.tsv` (`tamer.*`).

| binding | meaning |
|---|---|
| `tamer.page` | 0 the summary, 1 to 6 a branch |
| `tamer.node` | the branch's skills; `tier` is the column and `row` the place in it, in quarters of a row (`include/native_tamer_look.h`), `state` its look |
| `tamer.node[].tiers1`, `.from1` (and `2`) | the line from a skill it needs: the tiers it crosses and the rows it climbs |
| `tamer.name_h`, `.need[].y` and the ones in `n` | the skill's panel makes room for texts of two lines, 16:9 and 4:3 |
| `tamer.feat` | the achievements on the list, `feat_first` the first; `feat_scroll` the rows it still has to move and `feat_at` the scroll bar's place |
| `tamer.node[].rank`, `.state`, `.lit1`, `.run1`, `.climb1`, `.reach1` (and `2`) | what is on screen, on its way to the game's: the rank fills, then the line by its three parts, then the skill it reaches changes. Another page, or opening the screen, starts at the end |
| `tamer.node[].pop`, `.points_flash`, `.refuse`, `.turned_on`, `.turned_back` | what the animations start on (`when`, or `change` for the last two) |
| `tamer.sel_tier`, `.sel_row`, `.answer_y` | the cursors, on their way |

Its texts are 422 on in `packs_text` (`NTT_*`). The original interface's theme writes them in the game's own font, the Japanese ones too.

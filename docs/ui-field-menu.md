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
| `portrait/N` | one cell (34x38), partner N | |
| `bg` | the backdrop's tile, 96x96, opaque (status sprite 0x1D: two crates and a gap, period 96 both ways) | a `nine` with `slice: [0,0,0,0]`, `tile: true`, any size (fills 4:3 and 16:9) |
| `bg/WxH` | the same tiled to W x H (at most 1024x1024; costs W*H*4 bytes) | a plain `image` |
| `map` | the map, frame 0 of file 1945 (392x352). Box (0, -16): the original draws it at (scrollX, scrollY + 16); the picture's top row is 16 above the map's y 0, so place it at (scrollX, scrollY) of the screen it is drawn on | |
| `map@1` | the same for the second half of the game (Amaterasu, file 1947) | |
| `spots` | strip of 38 cells of 25x25, cell = the sprite id of STSTATUS_spots[i].sprite (1..37, cell 0 empty): the area hexagon. Box (0, 0): place it at (spot.x + scrollX, spot.y + scrollY + 16) | `grid: [38, 1]` |
| `spot/N` | one sprite (N 1..37) | |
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
UI_MAX_NODES 16384, UI_MAX_EXPRS 32768, UI_MAX_SEGS 16384, UI_MAX_STATES 8192, UI_MAX_ANIMS 2048, UI_MAX_TEX 512, UI_MAX_SCREENS 160 (see ui_int.h). A `nine` with `slice: [0,0,0,0]` and `tile: true` now repeats its source over the whole box (for `disc:status/bg`).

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

Next free index: 253. Whoever adds more appends here first.

## Map screen (screen "field_map", platform/ui_field_map.c)

`patches/src/menus/field_menu/map_screen.c` (STSTATUS_drawMapScreen, when the theme has the screen) pushes `NativeUiMap`
(include/native_ui_map.h) every frame and skips its own sprites, banners and the answers' ball; the screen shows while it keeps coming
and steps aside while the fade to the field runs. Positions are the game's screen coordinates (320x240, the map's top 16 included). The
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
| `field.map.spot` (list) `[].x` `[].y` `[].sprite` | the area hexagons drawn: visited ones and the Digilog goal while it blinks on |
| `field.map.town` (list of 22) `[].on` `[].x` `[].y` | the towns by id - 1 |
| `field.map.bottom`, `.lines`, `.name1`, `.name2` | the area banner: at the bottom (cursor in the upper half), 1 or 2 lines (0 none), its text |
| `field.map.travel` | X travels (fast travel on and the player can walk out): shows the Travel hint |
| `field.map.asking`, `.choice`, `.question`, `.yes`, `.no` | fast travel's question; 0 yes, 1 no |
| `field.map.can_switch`, `.digilog` | square shows the other map; opened from the Digilog |
| `field.map.hint_back`, `.hint_travel`, `.hint_switch` | the top strip's texts with their button glyphs (switch empty when it can't be shown) |

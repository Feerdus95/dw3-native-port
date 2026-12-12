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
UI_MAX_NODES 16384, UI_MAX_EXPRS 32768, UI_MAX_SEGS 16384, UI_MAX_STATES 8192, UI_MAX_ANIMS 2048, UI_MAX_TEX 512, UI_MAX_SCREENS 64 (see ui_int.h).

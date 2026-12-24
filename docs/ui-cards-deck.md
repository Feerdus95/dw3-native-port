# Card folders, deck editor, name entry, album (classic-edit)

Adapter `platform/ui_cards_deck.c` (bindings `deck.*`, listed in `assets/ui/bindings.tsv`), pictures `platform/ui_cards_deck_disc.c`
("disc:deck/..."), push struct `include/native_ui_cards_deck.h`. Each patched source pushes one `NativeUiDeck` per frame while the theme has
the screen; the screen shows while pushes keep coming (80 ms) and the game's panels, sprites, cursor and text windows are not drawn. Without
the theme (classic) every patch is inert and the game draws as before.

| Screen | Pushed by | Game state read |
|---|---|---|
| `cards_deck_folders` | `deck_editor/screen.c` (`STCRDDEK_pushFolders`, TASK_RUN) | panels[0] title, rowPanels[i] rows, panels[1] options, panels[2] cursor row, `chosen`, `renaming` |
| same, `deck.battle = 1` | `card_battle/deck_choice.c` (deck windows + marker) | window scaleX (row open), marker y (row), marker fast (picked) |
| `cards_deck_editor` | `deck_editor/editor.c` (`STCRDDEK_pushEditor`) | substate (grid 0..11, list 20..26 and 60..63), panels[0..4], cursor, list, owned |
| `cards_deck_name` | `deck_editor/name_entry.c` (wraps STCRDDEK's `drawKeyboard` only; Japanese keyboard keeps the original) | name[], cursor, column/row, active, messageScale |
| `cards_deck_album` | `album/album.c` (`STCRDABM_pushAlbum`) | page, slot, active, pageHasCards, fade, infoFade, GAME.cardsSeen, STCRDSHP_packs (`deck.card_packs`) |

`card_rarities` (docs/card-ranks.md): the ranks' looks are image bindings (`rank_img`, `card_rank_img`, `badge_img`, `flash_img`, `rays_img`), and the album's
rings are a list of their own (`cd_tile_ring`) after the ranks', so that nothing covers the cursor. The UI Studio shows them empty.

Card colour, kind, points, AP and HP come from the disc (`ui_card_info`) by id. The editor's scroll bar is kept with no width
(`setX(..., 0)`). The duel's folder choice hides every text window while it shows (the battle's title window 5 too).

Pictures: `bg` (frame 8, one 96 px period), `f/N[@R]`, `s/A-B[@R0-R1]` (strip, one cell a frame), `kb/A-B[@R]` (the keyboard's sheet; word
keys 60/68/76 + LANGUAGE, CLUT row 4 as the game draws them), `grid/K` and `tile/K` (cards 64K+1.. as the editor grid and the album
draw them, 8x8 cells; bindings `*.sheet` / `*.cell` pick them). The grid's corner cards (0, 8, 36) are separate images cut 5 px to the
panel's corners. Frames `cd_*.png`: `tools/ui_frames_cards_deck.py`. L1/R1 are the prompt pictures (`deck.l1_img`/`r1_img`), their text
when there is none.

Album pages: when the theme draws it, `STCRDABM_turnAlbumPage` takes the new page at once (no slots turning, no panel closing); the cards fade in on
`change` of `deck.page`. The panels' heads are `cd_head.png`, 3 px inside the frame (5 at its right, where 2 are its shadow), 18 high, with the frame's stepped corners.

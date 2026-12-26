# Card battle in the classic-edit theme (`cards_duel`)

The card battle's panels and windows (CARDGAME) drawn by the theme screen `cards_duel` (assets/ui/classic-edit/screens/cards_duel.json,
components `cg_strip`, `cg_strip_n`, `cg_menu_row`, `cg_menu_row_n`). Theme "classic" (no screen): the game draws as before.

## Hooks (patches/src/cardgame/card_battle/)
- `screen.c`: CARDGAME_updateScreen, state 1, after its updates: `pushDuelScreen` builds a `NativeUiDuel` (include/native_ui_cards_duel.h)
  from CardScreen (panels, message window, windows 0-5, menu) and the game's text files, calls `native_ui_cards_duel`, and marks the
  screen's text windows and the cursor's window hidden. Window 2 alone (the name of a card being played) is pushed as `tag` (+ `tag_foe`, by its y)
  and drawn by the theme too; a phase title (window 5) carries its own y (`banner_y`: 66 or 110).
- `panels.c`: CARDGAME_drawPanel (keeps `blinkTime` running) and CARDGAME_drawPanelIcon skip their sprites.
- `message_window.c`: CARDGAME_drawMessageFrame, drawMessageMark, drawMenuFrame skip their sprites.
- `windows.c`: CARDGAME_drawWindowFrame skips; window 4's "No cards." is marked `numbers[2] = 2` (inert: nothing
  else reads that value) because its text id 0x2A is also a card's effect index.
All state machines, sounds, the table's cards, blinkers and the background are untouched. `windows.c` also moves the played card's gauge 4 right (`CARDGAME_drawGauge`)
with the cards.

## Layout
Two layouts, by the view: 16:9 (`wide` group) and 4:3 (`narrow`).
- 16:9, side panels along a board of slots (the proposal of 2026-12-16): the left column, flush with the screen's edge, holds the opponent's
  cubes (five colours and the hand), its block (title, PV and PA in one chip), a VS strip, the player's block and its cubes. A block's title
  is the port's text 253 / 254 (RIVAL / PLAYER, tools/packs_text) and is replaced by the game's Pass word between arrows while that side
  passes. The slots are twelve frames (six red along the top, six blue along the bottom, `cg_slot_*`) with the cards inside; the right
  corners hold deck and trash, two lamps (wins 1-2, `cg_orb_*`) sit at the right edge. A blinking part gets the white-edged
  `cg_hl` frame. Windows are sized to their text: a phase title is a one-line pill at the y the game gives it; longer messages hug their widest line, centred,
  at the game's message place (`msg_y`: 138, 96 or 50, so L1/R1 move a question); a question hugs its widest row, with the game's cursor ball
  (no lit bar) and its rows left-aligned from a computed edge (`q_x`, measured by `ui_game_text_width`); the played card's name is a pill
  beside the board (red top for the opponent, blue bottom). Card info is two compact windows between the rows (never over the opponent's
  cards): title and name on the left, level and cube with PV / PA or the effect on the right; the button hint has a window of its own under them.
  The game's own cards move: the patched `CARDGAME_drawSprite` / `drawSpriteBlink` (sprites.c) draw every card 4 px right with the rows
  moved to y 4 and 192 (the hand row stays at 97, what is between is stretched), while `native_ui_duel_wide()` says the theme shows this layout.
  The sprites' own coordinates never change, so every slide and move keeps working. The stretch between the rows is piecewise (`duelRowY`): the rows and the
  ranges the game uses to touch them (an attacker lands one card's height, 0x2F00, from the row it hits: `startFly` in `CARDGAME_stepAttack`) move as they are,
  so the attacker still touches the card it hits, and the 6 units above the hand row, where the picked card is raised 5, are not stretched either.
- A slot's highlight (cursor, picked, glowing) is the game's own animated one (a palette cycle): while a card lying in its slot is highlighted, the theme hides that
  slot's frame (`cardgame.slot_hl[i] > 0`) so nothing covers it. The hand's cards reuse sprites 0-11 and are not in a slot, so they never count.
- 4:3: two 46 px strips (cg_strip): the opponent's on top, the player's at the bottom (accent yellow / blue). AP / HP, deck / hand / trash
  with the game's own icons, five colour cubes with their points, the wins bar (CARDGAME's sprites 0x11-0x16). A blinking part
  (CardPanel.flags) gets the selection bar behind it; the Pass sign is the word (CARDGM 0x3F).
- One top window replaces the opponent's strip while it is up: a message (1-3 lines: a phase title over its text, the score, a prize, the
  challenger), a question (title + two answers, cursor ball, first answer grey for prompt 3), or a card's info (header, button hint,
  name, level, small cube + points, AP / HP or the effect / "No cards.").
- The battle menu: 4 rows and its buttons, in the middle of the board over a dimmed picture; the player's strip is hidden while it is up (4:3 only).
- 16:9: the game's picture itself is 16:9 (as the field's, `native_field_margin`), its scrolling background drawn over the sides too.
- "Choose a folder" (window 5, 0x41) is left to the folder screen (`cards_deck_folders`).

## Pictures
`disc:duel/<frames>`: frames of FILE_CARDGAME_TIMS (0x25D) sheet 2 as a strip, "a-b" or "a,b,c" (platform/ui_cards_duel_disc.c):
`29,32,35,38,41,44` cubes (white, blue, green, red, black, brown), `30,33,...,45` the small ones, `6` deck, `9` hand, `49` trash, `17-22` wins.

## Bindings (`cardgame.`)
| binding | what |
|---|---|
| me.*, foe.* | shown, ap, hp, deck, hand, trash, wins (0-2), pass, points[0-4], blink[0-9] (0-4 colours, 5 trash, 6 deck, 7 hand, 8 AP, 9 HP) |
| me.name, foe.name | the blocks' titles (the port's texts 254 / 253) |
| ap_label, hp_label | the game's words (CARDGM 0x40) |
| pass_label | the port's own word for Pass (text 255: PASS, PASAR...), the game's "Ps." is too short |
| top | 0 none, 1 message, 2 question, 3 card info |
| msg_y | where the game puts its message window (a phase title: window 5's own y) |
| wide, q_x, q_kind | the widest line (for hugging windows), a question's left content edge, 1 when an answer is its widest row |
| tag_on, tag | the name of the card being played: 0 none, 1 opponent's, 2 player's |
| hint_on | 1 when the hand has a button hint |
| slot_hl[0-11] | the highlight bits of the card in each slot (0-5 the player's, 6-11 the opponent's): 1 cursor, 2 picked, 4 glowing; 0 when none or the card is not in its slot |
| rows, line[0-2], warn1, tag2 | message lines; first line yellow (challenge title); later lines in the detail colour |
| option[0-1], choice, grey1, place | a question's answers; `place` is the game's window place (L1/R1 move it between 0 and 2) |
| header, hint, name, level, count_on, count, color, stats, ap, hp, text[0-1] | card info |
| menu, menu_row, menu_item (list), menu_item[].label | battle menu |
| bar_on, q_img, q_word, bar, start_img, bar_tail | the button bar: "Accept" with Cross on a question (sitting on its window), the hand's hint, then "Menu" with Start's prompt while the game reads a button that opens the battle menu (Circle or Start) |
| accept_img, accept_word, back_img, back_word | the battle menu's footer (Cross, Triangle) |

## Test (in game, theme classic-edit, 16:9 and 4:3)
Start a card battle: both strips slide in with numbers, cubes and wins; play a round (phase titles with their text, Calumon / first turn,
the "Use a Program Card?" question with and without playable cards, Put in Field?), look at your hand, field and trash (empty trash: "No
cards."), the opponent's table, the battle menu and Surrender's question, the round / match results, a prize. Theme
"classic": everything as the original.

## Known gaps
- The prize's booster picture (sprite 0x18) is not shown.

# Card ranks (card_rarities)

A rank, R, SR, SSR or UR, for each card number: all its copies share it, in the folders too. Only the looks change. Off by default; turned off, nothing
shows and nothing is lost.

## Rules (`engine/game/party.c` patch)

| To | Copies it takes | Copies needed | A booster's odds, per card |
|---|---|---|---|
| R | 2 | 6 | 8% |
| SR | 3 | 7 | 2.5% |
| SSR | 4 | 8 | 0.8% |
| UR | 5 | 9 | 0.2% |

- 14 copies in all. 4 always stay (`NATIVE_CARD_KEEP`, as many as a folder holds), so the last step needs the 9 the game lets the player have.
- A booster's card that comes with a rank raises the card to it, never lowers it.
- The legendary cards, the 15 that no booster gives (1, 7, 13, 19, 25, 31 to 35, 69, 112, 155, 198 and 241), are UR from the start. Nothing is saved for them.
- The album has the cards 1 to 314 (its `CARD_COUNT`); 315 has no rank.

## Where

| | Original interface | classic-edit |
|---|---|---|
| Album | `album/album.c`: the cards, the badge, X's hint in the title's panel; the question and the answer go in the boosters' line | `cards_deck_album`: `deck.tile[].rank_img`, `deck.badge_img`; the fusion has a panel of its own: the next rank, `deck.pip[]` (a square for each copy it needs: blue the 4 that stay, yellow the ones it takes), and cross's action, how many are missing or the question (`deck.fuse*`) |
| Folder editor | `deck_editor/deck_cards.c` | `cards_deck_editor`: `deck.card[].rank_img`, `deck.card_rank_img` |
| Opening a booster | `card_packs/card_grid.c` (the cards, in both), `pack_open.c` (the badge) | `cards_shop_packs`: `cardshop.badge_img` |
| Card battle | `card_battle/sprites.c`: the player's cards only | the same |

Square in the album ("Fuse all", in the back button's place while a card has the copies) asks with the cards and copies it is, then fuses each card as far as they go (`native_card_reach`). The album then pages through just those, each with the rank it had and has now; triangle goes back to where it was.

A green arrow that hops (`NCF_CHIP`) marks each card of the album that has the copies for its next rank, in both interfaces.

A booster's card that comes with SR or more stays face down until the others show; then they turn one after the other, the least first. X or
triangle turns them all. The card's name doesn't show before.

## Pictures (`platform/card_ranks.c`)

Made by code, at the game's own pixels, 48 steps that loop (`card_shine` adds a one-second sweep every 144 steps to the folder's small pictures). `NATIVE_CARD_FX` (`include/native_cards.h`) packs which: kind, rank, variant (cards side by
side don't move as one) and level (a reveal's step). The game asks for them with a primitive of the port's, 0x1A (`native_card_draw`,
`gpu_draw.c`); the themes with image bindings (`ui_card_fx`, `ui_cards.c`). Pixels are premultiplied; alpha 0 with colour is light added.

## Saves

In `saves/card1.dw3x`, in the save's TAMR block (`include/native_dw3x.h`), never in the memory card. Without that file the ranks are gone; the copies
fused stay fused, since how many the player has is the game's own.

Tests: `tools/test_card_ranks.c` (pictures), `tools/test_dw3x.c` (saving).

# Card shop UI (classic-edit)

Screens `cards_shop` (title, BIT, menu, "no boosters" notice, help), `cards_shop_buy`
(card info, price, confirm, error, L1/R1 pager) and `cards_shop_packs` (booster list, chosen
booster, help, opened card). Components `cs_option`, `cs_option_n`, `cs_pack`, `cs_pack_n`.
Adapter `platform/ui_cards_shop.c`, art `platform/ui_cards_shop_disc.c` (`disc:shop/kinds`,
`disc:shop/owned`, `disc:shop/bg`, `disc:shop/frame/<n>` from files 0x63E/0x642).

The game keeps drawing the background, the cards, the card cursor and the pack glow; the theme
replaces the text windows. With theme `classic` nothing changes.

## Patched functions (all under `#ifdef NATIVE`)
- `card_packs/shop.c`: `STCRDSHP_drawShop` pushes `NativeUiCardShop`; helpers
  `STCRDSHP_nativeString`, `STCRDSHP_nativeCard`, `STCRDSHP_nativeHide`.
- `card_packs/buy.c`: `drawBuy` pushes `NativeUiCardBuy` (dialog 1 = confirm, 2 = error).
- `card_packs/pack_open.c`: `drawPackOpen` pushes `NativeUiCardPacks`.

## Bindings (`cardshop.*`)
| Group | Bindings |
|---|---|
| Shop | title, money_label, money, top, menu, option[3].text, cursor, grey, notice, notice_text, help, scroll |
| Buy | info, price_label, price, dialog, dialog_text, yes, no, choice, buy_help, page, pages, has_pages, has_prev, has_next |
| Prompts | l1, r1 (text), l1_img, r1_img, has_l1_img, has_r1_img (keyboard/pad prompt icons) |
| Card | card.name, kind, color, cube (0 L, 1 LC, 2..7 colour cube), points, stats, ap, hp, ap_label, hp_label, lines, text1, text2, owned, x_label |
| Packs | list, pack[8].name, pack_sel, chosen, chosen_name, chosen_count, pack_x_label, help_on, help1, help2, opened, seen |

## Notes
- L1/R1 arrows show only with 2+ pages. Shop stocks hold at most 6 cards, so in the buy screen
  they never appear in practice; the booster list pages at 8.
- The buy screen shows the triangle "Back" help band (the original has none there).
- Only hard-coded text: the "/" of the page counter.

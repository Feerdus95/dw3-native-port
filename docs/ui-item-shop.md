# Item shop UI (classic-edit)

Screen `field_shop` (buy / sell, item list, item details, partners' comparison, quantity, confirmation, messages), 4:3 and 16:9.
Components `is_item` and `is_partner`. Adapter `platform/ui_itemshop.c` (bindings `itemshop.*`, listed in `assets/ui/bindings.tsv`),
pictures `disc:shop/itembg`, `disc:menu/…`. With theme `classic` nothing changes.

## Patched functions (all under `#ifdef NATIVE`)
The draw functions of `menus/item_shop` push what their text windows hold (`STITSHOP_nativeText` reads a window and hides it) and skip
the game's panels and icons; the scrolling background stays the game's.
- `shop.c`: `STITSHOP_drawShop`.
- `item_list.c`: `STITSHOP_drawItemList`.
- `info.c`: `STITSHOP_updateInfo`.
- `trade.c`: `STITSHOP_drawBuy`, `STITSHOP_drawSell`.

In 16:9 the game draws the item shop's and the card shop's background over the sides itself (`native_field_margin` covers both modes, so the picture is 16:9 and no seam, fade or picture effect differs at the sides), and the theme has its own layout: the list and the details side by side, the description under them and the partners' comparison always at the foot (`native_ui_itemshop_wide`: the patch fills the partners' rows whichever page the game is on, and the details' button does nothing). In 4:3 the comparison takes the description's place with that button, as in the game.

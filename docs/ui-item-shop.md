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

In 16:9 the theme tiles the shop's background over the sides, as the card shop does.

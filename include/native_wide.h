/* 16:9 for the screens that draw with fixed 320 wide coordinates (the stages' menus, the inn): see
   native_field_margin() (platform/gte.c), 0 at 4:3 */
#ifndef NATIVE_WIDE_H
#define NATIVE_WIDE_H

/* The stages' bottom bar (sprite 0x45, 320 wide at y 0xAC) stretched to the picture's sides, opening by
   LEVEL from the left (the questions) or the right (the lists): sets the drawer and gives the x to draw it at */
#define WIDE_STAGE_SCALE(drawer, level) \
    (drawer).setScale((level) * (320 + 2 * native_field_margin()) / 320, ONE, ONE)
#define WIDE_STAGE_BAR(drawer, level)                                                                   \
    (native_field_margin() == 0 ? 0 :                                                                   \
     (WIDE_STAGE_SCALE(drawer, level), (drawer).setPivot(-native_field_margin(), 0xC3), -native_field_margin()))
#define WIDE_STAGE_BAR_RIGHT(drawer, level)                                                             \
    (native_field_margin() == 0 ? 0 :                                                                   \
     (WIDE_STAGE_SCALE(drawer, level), (drawer).setPivot(320 + native_field_margin(), 0xC3), native_field_margin()))

#endif

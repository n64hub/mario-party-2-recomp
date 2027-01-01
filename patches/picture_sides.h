#ifndef PICTURE_SIDES_H
#define PICTURE_SIDES_H

#include "patches.h"
#include "rt64_extended_gbi.h"

// What a minigame draws past 4:3's sides beside a picture of the screen's size that stands behind its 3D
// (picture_sides.c), made from the picture itself.

#define SCREEN_W 320
#define SCREEN_H 240
// The columns at each side of the picture that tell whether it is the one the sides were made from.
#define EDGE_COLUMNS 4

// What a list that draws the sides starts and ends with: screen coordinates, x going on past 0 and SCREEN_W to the
// window's sides, every row of the screen and nothing else of the game's state changed after it. Vertex colours times
// the texture, filtered. The coordinates are the picture's own where it is zoomed with its scene: zoom is how much,
// about the screen's middle, 1 where it isn't.
Gfx* picture_sides_begin(Gfx* list, f32 zoom);
Gfx* picture_sides_end(Gfx* list);

// Each minigame's: its sides made from the picture's texels (CI8) and palette, and the list that draws them.
Gfx* lights_out_sides(u8* texels, u16* palette);
Gfx* archer_ival_sides(u8* texels, u16* palette);
Gfx* arena_sides(u8* texels, u16* palette);
Gfx* vault_sides(u8* texels, u16* palette);
Gfx* dizzy_dancing_sides(u8* texels, u16* palette);

#endif

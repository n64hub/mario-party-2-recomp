#ifndef DUEL_SIDES_H
#define DUEL_SIDES_H

#include "patches.h"

// A duel's picture with what goes on past its sides, in the map's pixels: x -DUEL_SIDE to 320 + DUEL_SIDE, as far as a
// 32:9 window shows (267) and the map's shake with it.
#define DUEL_SIDE 320
#define DUEL_MAP_W 320
#define DUEL_MAP_H 240
#define DUEL_CANVAS_W (DUEL_MAP_W + 2 * DUEL_SIDE)

// Whether an overlay is a duel whose picture is carried on past its sides.
s32 duel_sides_overlay(s32 overlay);
// Paints both sides of an overlay's picture, `reach` pixels out: `canvas` holds the picture itself (RGBA8888) in its
// middle already.
void duel_sides_paint(s32 overlay, u32 (*canvas)[DUEL_CANVAS_W], s32 reach);

// How far along background.c draws the overlay's map, on a map DUEL_CANVAS_W wide: DUEL_SIDE where the window shows
// something past its sides, 0 where it doesn't or the overlay isn't a duel (duel_sides.c).
s32 duel_sides_shift(s32 map_width);
// A tile of the map as it is drawn: its 16-bit pixels, and its full colours' picture or NULL.
void duel_sides_tile(s32 column, s32 row, const u16* pixels, const u32* picture);
// The sides, after the map's tiles and in their list. see_through: the map is fading.
void duel_sides_draw(Gfx** gfx, s32 see_through);

#endif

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
// Paints both sides of an overlay's picture: `canvas` holds the picture itself (RGBA8888) in its middle already.
void duel_sides_paint(s32 overlay, u32 (*canvas)[DUEL_CANVAS_W]);

#endif

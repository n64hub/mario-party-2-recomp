#ifndef ROOM_SIDES_H
#define ROOM_SIDES_H

#include "picture_sides.h"

// The painter of a room's sides, pixel by pixel from the room's picture, for the minigames that use it: the arena's and
// the vault's in room_sides.c, the music box's in dizzy_dancing_sides.c.

// A side is painted this many pixels out, in columns of TILE; past it, its last column over again.
#define TILE 62
#define TILES 3
#define SIDE_W (TILE * TILES)
#define REACH 11

// How much of a side's light is left (of 255) this far past the picture. 53 is a 16:9 window's side, 107 a 21:9's and
// 267 a 32:9's.
typedef struct {
    s16 out;
    u8 light;
} Falloff;

// A picture's texels and palette, and a pixel's three colours.
typedef struct {
    u8* texels;
    u16* palette;
} Picture;

typedef struct {
    s32 c[3];
} Colour;

// Each side from the picture outward, a column of the picture's own first and one of its last column's start at its
// end, for the filter.
extern u32 room_sides_painted[2][SCREEN_H][SIDE_W + 2];

// A pixel of the picture, its column counted outward: from its right side for the left one (side 0), from its left for
// the right.
static inline u16 texel(const Picture* p, s32 side, s32 column, s32 y) {
    return p->palette[p->texels[y * SCREEN_W + (side ? column : (SCREEN_W - 1 - column))]];
}

static inline Colour colour_of(u16 texel) {
    Colour o;
    s32 i;

    for (i = 0; i < 3; i++) {
        s32 v = (texel >> (11 - 5 * i)) & 0x1F;

        o.c[i] = (v << 3) | (v >> 2);
    }
    return o;
}

// The average of a box of the picture, its columns counted outward as texel's.
static inline Colour average(const Picture* p, s32 side, s32 column, s32 y, s32 width, s32 height) {
    Colour sum = { { 0, 0, 0 } };
    s32 i;
    s32 j;
    s32 k;

    for (j = y; j < y + height; j++) {
        for (i = column; i < column + width; i++) {
            Colour one = colour_of(texel(p, side, i, j));

            for (k = 0; k < 3; k++) {
                sum.c[k] += one.c[k];
            }
        }
    }
    for (k = 0; k < 3; k++) {
        sum.c[k] /= width * height;
    }
    return sum;
}

static inline void put(s32 side, s32 out, s32 y, Colour colour) {
    u32 o = 0xFF;
    s32 i;

    for (i = 0; i < 3; i++) {
        s32 v = colour.c[i];

        o |= (u32)((v > 255) ? 255 : ((v < 0) ? 0 : v)) << (24 - 8 * i);
    }
    room_sides_painted[side][y][out + 1] = o;
}

// Both sides painted by make_side, and the list that draws them: as picture_sides_begin's zoom, and darker outward by
// falloff, whose last is TILE * REACH out. One minigame's at a time, in the same memory.
Gfx* room_sides(const Picture* p, void (*make_side)(const Picture*, s32), const Falloff* falloff, f32 zoom);

#endif

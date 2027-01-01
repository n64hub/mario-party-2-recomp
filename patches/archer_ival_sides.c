#include "picture_sides.h"

// Archer-ival's (overlay 0x17) yard past 4:3's sides (n64hub/mario-party-trinity-recomp#1027).
//
// The yard is one 320x240 picture behind the 3D: a brick wall painted with a sky, tufts of grass along its foot and a
// lawn, and in its middle two trees, rocks, bushes and the counter. Its last column goes on into its first, so copies
// of it side by side have no seam, but each would have the trees and the counter again. So what goes past its sides is
// a copy with those covered by pieces of the same picture that have none of them: the yard as it is behind them.
//
// Every texel is the picture's own, moved and blended where two pieces meet, never mirrored: the bricks' joints are
// moved by whole bricks, and the clouds are the picture's, those the trees cut off rounded with each other's ends.

// A piece: the picture's columns from x on, `width` of them, rows top to bottom - 1 taken `below` rows further down,
// painted at column `to` and `count - 1` times again each `step` further along. It's blended in over `soft` columns
// at its sides and `soft_rows` rows at its top and bottom, its sides lean by `lean_left` and `lean_right` sixteenths
// of a column a row, and one that `lightens` is painted only where it is lighter than what is there, as a cloud on the
// sky is. Columns go round at SCREEN_W.
typedef struct {
    u8 top;
    u8 bottom;
    s16 x;
    s16 width;
    s16 to;
    s8 step;
    s8 count;
    s8 soft;
    s8 lean_left;
    s8 lean_right;
    s8 soft_rows;
    s8 below;
    u8 lightens;
} Piece;

static const Piece pieces[] = {
    // The wall's bricks with no cloud, a row of them at a time, and its upright joints, where they come again
    // about every 40.
    { 0, 10, 142, 46, 182, 42, 2, 2, 0, 0, 0, 0, 0 },
    { 0, 10, 142, 46, 303, 38, 3, 2, 0, 0, 0, 0, 0 },
    { 0, 10, 142, 46, 76, 0, 1, 2, 0, 0, 0, 0, 0 },
    { 0, 10, 142, 46, 270, 0, 1, 2, 0, 0, 0, 0, 0 },
    { 10, 31, 309, 20, 0, 16, 20, 3, 0, 0, 0, 0, 0 },
    { 10, 31, 158, 9, 44, 36, 3, 2, 0, 0, 0, 0, 0 },
    { 10, 31, 158, 9, 158, 42, 3, 2, 0, 0, 0, 0, 0 },
    { 31, 52, 157, 12, 0, 10, 32, 1, 0, 0, 0, 0, 0 },
    { 39, 52, 138, 20, 61, 38, 3, 3, 0, 0, 0, 0, 0 },
    { 39, 52, 138, 20, 181, 40, 3, 3, 0, 0, 0, 0, 0 },
    { 32, 40, 139, 4, 62, 38, 3, 1, 0, 0, 0, 8, 0 },
    { 32, 40, 139, 4, 182, 40, 3, 1, 0, 0, 0, 8, 0 },
    { 52, 76, 119, 83, 283, 0, 1, 1, 0, 0, 0, 0, 0 },
    { 52, 76, 119, 83, 201, 0, 1, 1, 0, 0, 0, 0, 0 },
    { 52, 76, 119, 83, 37, 0, 1, 1, 0, 0, 0, 0, 0 },
    // The tufts, and the lawn in bands that each start further along, so that no mark in it comes again above
    // itself.
    { 70, 100, 300, 46, 300, 40, 8, 5, 0, 0, 5, 0, 0 },
    { 96, 120, 270, 76, 270, 64, 5, 10, 0, 0, 3, 0, 0 },
    { 117, 129, 300, 36, 300, 32, 10, 3, 0, 0, 2, 0, 0 },
    { 126, 138, 300, 36, 313, 32, 10, 3, 0, 0, 2, 0, 0 },
    { 135, 147, 300, 36, 326, 32, 10, 3, 0, 0, 2, 0, 0 },
    { 144, 156, 300, 36, 339, 32, 10, 3, 0, 0, 2, 0, 0 },
    { 153, 165, 300, 36, 352, 32, 10, 3, 0, 0, 2, 0, 0 },
    { 162, 172, 300, 36, 365, 32, 10, 3, 0, 0, 2, 0, 0 },
    { 168, 206, 290, 60, 290, 53, 6, 6, 0, 0, 3, 0, 0 },
    { 201, 240, 0, 320, 0, 0, 1, 0, 0, 0, 3, 0, 0 },
    // The lawn's foot is darker at the picture's left side than at its right: each side's own goes on past it.
    { 201, 240, 0, 60, 260, 0, 1, 12, 0, 0, 3, 0, 0 },
    { 201, 240, 270, 60, 0, 0, 1, 12, 0, 0, 3, 0, 0 },
    { 201, 240, 0, 40, 280, 0, 1, 12, 0, 0, 3, 0, 0 },
    // The wall between the trees as it is, its two clouds cut off by them.
    { 0, 10, 120, 74, 120, 0, 1, 5, 0, 0, 0, 0, 0 },
    { 10, 31, 124, 67, 124, 0, 1, 2, 0, 0, 0, 0, 0 },
    { 31, 52, 118, 78, 118, 0, 1, 4, 0, 0, 0, 0, 0 },
    { 52, 78, 120, 82, 120, 0, 1, 3, 0, 0, 4, 0, 0 },
    // The clouds' cut ends, rounded with each other's whole ones: the left one's right end, also a row of
    // bricks lower, and the right one's left end.
    { 10, 31, 140, 20, 183, 0, 1, 3, 0, 0, 0, 0, 1 },
    { 31, 52, 140, 20, 184, 0, 1, 3, 0, 0, 4, -21, 1 },
    { 10, 31, 172, 18, 110, 0, 1, 3, 0, 0, 0, 0, 1 },
    { 31, 50, 168, 24, 106, 0, 1, 5, 0, 0, 0, 0, 1 },
    // What the picture has at its sides, which run into each other, last: the plate meets both as they are. Its
    // cloud there is rounded the same way.
    { 0, 10, 309, 19, 309, 0, 1, 2, 0, 0, 0, 0, 0 },
    { 10, 31, 309, 20, 309, 0, 1, 2, 0, 0, 0, 0, 0 },
    { 31, 62, 309, 24, 309, 0, 1, 3, -12, 8, 4, 0, 0 },
    { 31, 51, 168, 30, 284, 0, 1, 4, 0, 0, 0, 0, 1 },
    { 31, 52, 136, 24, 4, 0, 1, 3, 0, 0, 4, -21, 1 },
    { 62, 100, 300, 46, 300, 0, 1, 4, 0, 0, 0, 0, 0 },
    { 96, 120, 300, 46, 300, 0, 1, 8, 0, 0, 0, 0, 0 },
    { 117, 172, 301, 34, 301, 0, 1, 4, 0, 0, 0, 0, 0 },
    { 168, 203, 292, 56, 292, 0, 1, 6, 0, 0, 2, 0, 0 },
};
#define PIECES ((s32)(sizeof(pieces) / sizeof(pieces[0])))

// RGBA16, 2048 texels of which fill the texture memory: 64 columns and 32 rows a load, the outer ones there for
// antialiasing, which can read just past a tile's edge. The yard's first columns come again after its last, for the
// loads that go over its end.
#define LOAD_W 64
#define LOAD_ROWS 32
#define TILE_W (LOAD_W - 2)
#define TILE_ROWS (LOAD_ROWS - 2)
#define YARD_W (SCREEN_W + LOAD_W)
// As far out as a 48:9 window's side, 480.
#define TILES_OUT 8
#define TILES_DOWN (SCREEN_H / TILE_ROWS)
#define COMMANDS 2048

static u16 yard[SCREEN_H][YARD_W] __attribute__((aligned(64)));
static Vtx vertices[2][TILES_OUT][TILES_DOWN][4];
static Gfx sides[COMMANDS] __attribute__((aligned(8)));

static s32 least(s32 a, s32 b, s32 c) {
    s32 m = (a < b) ? a : b;

    return (m < c) ? m : c;
}

// `over` blended in over `under`, `much` of 256, channel by channel.
static u16 blend(u32 under, u32 over, s32 much) {
    u32 texel = 1;
    s32 shift;

    for (shift = 1; shift <= 11; shift += 5) {
        u32 a = (under >> shift) & 0x1F;
        u32 b = (over >> shift) & 0x1F;

        texel |= ((a * (256 - much) + b * much + 128) >> 8) << shift;
    }
    return texel;
}

// A texel not painted yet is 0, and a painted one is not, its alpha being set.
static void paint(const Piece* p, u8* texels, u16* palette) {
    s32 n;
    s32 y;
    s32 i;

    for (n = 0; n < p->count; n++) {
        for (y = p->top; y < p->bottom; y++) {
            u8* row = &texels[(y + p->below) * SCREEN_W];
            s32 first = (p->lean_left * (y - p->top)) >> 4;
            s32 last = p->width + ((p->lean_right * (y - p->top)) >> 4);
            s32 down = least(y - p->top + 1, p->bottom - y, p->soft_rows + 1);

            for (i = first; i < last; i++) {
                s32 across = least(i - first + 1, last - i, p->soft + 1);
                s32 much = across * 256 / (p->soft + 1) * down / (p->soft_rows + 1);
                u32 over = palette[row[(p->x + i + SCREEN_W) % SCREEN_W]] | 1;
                u16* at = &yard[y][(p->to + p->step * n + i + SCREEN_W) % SCREEN_W];
                u32 under = *at;

                // By their red: the sky has the least of it, a cloud the most.
                if ((under != 0) && p->lightens && ((over >> 11) <= (under >> 11))) {
                    continue;
                }
                *at = ((under == 0) || (much >= 256)) ? over : blend(under, over, much);
            }
        }
    }
}

static void make_yard(u8* texels, u16* palette) {
    s32 i;
    s32 x;
    s32 y;

    for (y = 0; y < SCREEN_H; y++) {
        for (x = 0; x < SCREEN_W; x++) {
            yard[y][x] = 0;
        }
    }
    for (i = 0; i < PIECES; i++) {
        paint(&pieces[i], texels, palette);
    }
    for (y = 0; y < SCREEN_H; y++) {
        for (x = SCREEN_W; x < YARD_W; x++) {
            yard[y][x] = yard[y][x - SCREEN_W];
        }
    }
}

static void make_list(void) {
    Gfx* list = picture_sides_begin(sides, 1.0f);
    s32 side;
    s32 out;
    s32 down;
    s32 i;

    // Unfiltered, as the game draws the picture.
    gDPSetTextureFilter(list++, G_TF_POINT);
    for (side = 0; side < 2; side++) {
        for (out = 0; out < TILES_OUT; out++) {
            s32 left = side ? (SCREEN_W + out * TILE_W) : -(out + 1) * TILE_W;
            // The yard's column there, from 1 on, for the one before it.
            s32 column = (left + 2 * SCREEN_W - 1) % SCREEN_W + 1;

            for (down = 0; down < TILES_DOWN; down++) {
                Vtx* v = vertices[side][out][down];
                s32 top = down * TILE_ROWS;
                s32 first = (top == 0) ? 0 : top - 1;
                s32 last = (first + LOAD_ROWS > SCREEN_H) ? SCREEN_H - 1 : first + LOAD_ROWS - 1;

                for (i = 0; i < 4; i++) {
                    s32 x = (i & 1) * TILE_W;
                    s32 y = top + (i >> 1) * TILE_ROWS;

                    v[i].v.ob[0] = left + x;
                    v[i].v.ob[1] = y;
                    v[i].v.ob[2] = 0;
                    v[i].v.flag = 0;
                    v[i].v.tc[0] = (x + 1) << 5;
                    v[i].v.tc[1] = (y - first) << 5;
                    v[i].v.cn[0] = v[i].v.cn[1] = v[i].v.cn[2] = v[i].v.cn[3] = 0xFF;
                }
                gDPPipeSync(list++);
                gDPLoadTextureTile(list++, yard, G_IM_FMT_RGBA, G_IM_SIZ_16b, YARD_W, SCREEN_H, column - 1, first,
                                   column + LOAD_W - 2, last, 0, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP,
                                   G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
                // Coordinates from the load's own corner: from column 254 on, the yard's own came out short by part
                // of a texel, the first pixel of each the texel before's.
                gDPSetTileSize(list++, G_TX_RENDERTILE, 0, 0, (LOAD_W - 1) << G_TEXTURE_IMAGE_FRAC,
                               (last - first) << G_TEXTURE_IMAGE_FRAC);
                gSPVertex(list++, v, 4, 0);
                gSP2Triangles(list++, 0, 2, 3, 0, 0, 3, 1, 0);
            }
        }
    }
    picture_sides_end(list);
}

Gfx* archer_ival_sides(u8* texels, u16* palette) {
    make_yard(texels, palette);
    make_list();
    return sides;
}

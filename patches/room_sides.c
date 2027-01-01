#include "patches.h"
#include "rt64_extended_gbi.h"

// Bumper Balloon Cars' (overlay 0x09) arena and Magnet Carta's (0x20) vault past 4:3's sides
// (n64hub/mario-party-trinity-recomp#1036).
//
// Each room is one 320x240 picture behind the 3D, a CI8 sprite, and a wide window shows more than it holds. Both are
// drawn whole, at the picture's own size (widescreen.c's front_pictures), and here the room is carried on at either
// side of it, in the picture's own pixels:
// - The arena: its fence, pieced together from the fence at the picture's two sides and in its middle (fence_pieces);
//   the silver rail at the fence's foot, which the picture cuts as it climbs outward, on up to the line where the
//   floor ends; and the deep red floor below it.
// - The vault: its dark wall; its floor, with the joints of its flags; the sacks the picture's sides cut, ended a
//   little past them; and more of its coins, whole ones, along the wall and in heaps at the front.
// Nothing is a mirror image of what is beside it. The sides darken outward, by their vertex colours, to nearly black.
//
// They're drawn as SprDisp ends the picture (us.toml's hooks on it), so everything the game draws after it is in front
// of them, and over the columns the engine carries out from it there (recomp_hud_front_pictures). Both rooms draw the
// picture's front again over the 3D, in rectangles of their own as wide as the screen (the arena's near rail, the
// vault's nearest coins), which a wide window would stretch: they're kept at the picture's own size (room_sides_front).
// Magnet Carta's are the picture's last 80 rows, so the same rows of the sides are drawn again beside them. At 4:3 all
// of it is outside the window.

#define BUMPER_BALLOON_CARS 0x09
#define MAGNET_CARTA 0x20
#define SCREEN_W 320
#define SCREEN_H 240
#define CI8_COLOURS 256
#define FRONT_ROWS 80

// A side is painted this many pixels out, in columns of TILE; past it, its last column over again.
#define TILE 62
#define TILES 3
#define SIDE_W (TILE * TILES)
#define REACH 11

// The sides are RGBA32, 1024 texels of which fill the texture memory: 64 by 16 a load, a texel all round for the filter.
#define LOAD_ROWS 16
#define STRIP_ROWS 14
#define STRIPS ((SCREEN_H + STRIP_ROWS - 1) / STRIP_ROWS)
// A column is drawn in this many parts, each with its own light.
#define PARTS 4
#define COMMANDS 5120
#define PROJECTION_SCALE 1024.0f

s32 widescreen_current_overlay(void);
void guOrtho(Mtx* m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);

// How much of a side's light is left (of 255) this far past the picture. 53 is a 16:9 window's side, 107 a 21:9's and
// 267 a 32:9's.
static const struct {
    s16 out;
    u8 light;
} falloff[] = {
    { 0, 255 }, { 20, 222 }, { 53, 140 }, { 107, 70 }, { 200, 30 }, { 400, 15 }, { TILE * REACH, 15 },
};

// A picture's texels and palette, and a pixel's three colours.
typedef struct {
    u8* texels;
    u16* palette;
} Picture;

typedef struct {
    s32 c[3];
} Colour;

// Each side from the picture outward, a column of the picture's own first and one of its last column's start at its end,
// for the filter.
static u32 sides[2][SCREEN_H][SIDE_W + 2] __attribute__((aligned(64)));

// A pixel of the picture, its column counted outward: from its right side for the left one, from its left for the right.
static u16 texel(const Picture* p, s32 side, s32 column, s32 y) {
    return p->palette[p->texels[y * SCREEN_W + (side ? column : (SCREEN_W - 1 - column))]];
}

static Colour colour_of(u16 texel) {
    Colour o;
    s32 i;

    for (i = 0; i < 3; i++) {
        s32 v = (texel >> (11 - 5 * i)) & 0x1F;

        o.c[i] = (v << 3) | (v >> 2);
    }
    return o;
}

// The average of a box of the picture, its columns counted outward as texel's.
static Colour average(const Picture* p, s32 side, s32 column, s32 y, s32 width, s32 height) {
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

static Colour between(Colour a, Colour b, f32 at) {
    s32 i;

    for (i = 0; i < 3; i++) {
        a.c[i] += (s32)((b.c[i] - a.c[i]) * at);
    }
    return a;
}

static s32 grain(u32 x, u32 y) {
    u32 h = (x * 73856093) ^ (y * 19349663);

    h ^= h >> 13;
    h *= 1274126177;
    return (h >> 16) & 7;
}

static void put(s32 side, s32 out, s32 y, Colour colour) {
    u32 o = 0xFF;
    s32 i;

    for (i = 0; i < 3; i++) {
        s32 v = colour.c[i];

        o |= (u32)((v > 255) ? 255 : ((v < 0) ? 0 : v)) << (24 - 8 * i);
    }
    sides[side][y][out + 1] = o;
}

// The same with the pictures' grain, its light in 256ths.
static void put_grained(s32 side, s32 out, s32 y, Colour colour, f32 light) {
    s32 i;

    for (i = 0; i < 3; i++) {
        colour.c[i] = (s32)(colour.c[i] * light * (242 + grain(out, y) * 4) / 256.0f);
    }
    put(side, out, y, colour);
}

// The arena's fence: pieces PIECE_W by PIECE_H of the picture's, each with PIECE_LAP more pixels towards the picture and
// up, where it lies over the piece before along the line on which the two differ least. Where each piece is from: half
// its column, counted outward as texel's, and its row, picked as the pieces that fit their neighbours best.
#define FENCE_ACROSS 12
#define FENCE_DOWN 7
#define PIECE_W 16
#define PIECE_H 20
#define PIECE_LAP 6
#define LAPPED_W (PIECE_W + PIECE_LAP)
#define LAPPED_H (PIECE_H + PIECE_LAP)
#define FENCE_ROWS (FENCE_DOWN * PIECE_H)
static const u8 fence_pieces[2][FENCE_ACROSS][FENCE_DOWN][2] = {
    {
        { { 1, 72 }, { 149, 64 }, { 1, 71 }, { 149, 67 }, { 148, 74 }, { 148, 81 }, { 0, 67 } },
        { { 0, 72 }, { 148, 73 }, { 148, 80 }, { 148, 77 }, { 0, 72 }, { 1, 74 }, { 73, 2 } },
        { { 2, 73 }, { 79, 1 }, { 74, 2 }, { 74, 9 }, { 92, 12 }, { 93, 19 }, { 81, 2 } },
        { { 0, 81 }, { 87, 1 }, { 82, 2 }, { 82, 22 }, { 88, 10 }, { 89, 17 }, { 89, 2 } },
        { { 60, 25 }, { 83, 0 }, { 90, 2 }, { 90, 22 }, { 74, 8 }, { 62, 3 }, { 90, 6 } },
        { { 68, 25 }, { 74, 19 }, { 86, 13 }, { 87, 20 }, { 88, 2 }, { 70, 3 }, { 75, 17 } },
        { { 76, 25 }, { 82, 19 }, { 71, 12 }, { 60, 8 }, { 84, 13 }, { 79, 1 }, { 83, 17 } },
        { { 84, 25 }, { 90, 19 }, { 79, 12 }, { 91, 20 }, { 92, 13 }, { 87, 1 }, { 91, 17 } },
        { { 92, 25 }, { 76, 17 }, { 87, 12 }, { 77, 17 }, { 82, 17 }, { 89, 6 }, { 89, 2 } },
        { { 89, 23 }, { 84, 17 }, { 61, 11 }, { 84, 17 }, { 62, 11 }, { 61, 18 }, { 78, 5 } },
        { { 86, 21 }, { 81, 3 }, { 75, 4 }, { 64, 11 }, { 70, 11 }, { 69, 18 }, { 69, 12 } },
        { { 72, 7 }, { 89, 3 }, { 83, 4 }, { 72, 11 }, { 66, 0 }, { 66, 19 }, { 65, 0 } },
    },
    {
        { { 61, 11 }, { 60, 12 }, { 60, 19 }, { 149, 78 }, { 148, 73 }, { 0, 68 }, { 0, 78 } },
        { { 69, 11 }, { 68, 12 }, { 68, 19 }, { 62, 20 }, { 72, 0 }, { 79, 2 }, { 85, 3 } },
        { { 77, 11 }, { 76, 12 }, { 76, 19 }, { 70, 20 }, { 63, 8 }, { 86, 15 }, { 81, 15 } },
        { { 85, 11 }, { 85, 12 }, { 67, 0 }, { 67, 20 }, { 72, 8 }, { 60, 16 }, { 66, 3 } },
        { { 93, 11 }, { 93, 12 }, { 75, 0 }, { 75, 20 }, { 86, 2 }, { 74, 9 }, { 74, 3 } },
        { { 89, 9 }, { 89, 23 }, { 83, 0 }, { 83, 20 }, { 84, 1 }, { 84, 21 }, { 82, 3 } },
        { { 79, 26 }, { 80, 2 }, { 91, 0 }, { 91, 20 }, { 92, 1 }, { 92, 21 }, { 55, 5 } },
        { { 87, 26 }, { 77, 1 }, { 81, 17 }, { 88, 18 }, { 72, 18 }, { 66, 18 }, { 60, 19 } },
        { { 62, 26 }, { 85, 1 }, { 79, 2 }, { 79, 22 }, { 80, 4 }, { 74, 18 }, { 68, 19 } },
        { { 70, 26 }, { 93, 1 }, { 92, 22 }, { 87, 22 }, { 88, 4 }, { 94, 6 }, { 76, 19 } },
        { { 78, 26 }, { 61, 8 }, { 61, 15 }, { 60, 22 }, { 71, 2 }, { 66, 3 }, { 84, 19 } },
        { { 86, 26 }, { 69, 8 }, { 69, 15 }, { 68, 22 }, { 55, 5 }, { 74, 3 }, { 92, 19 } },
    },
};
static u16 fence[FENCE_ROWS][FENCE_ACROSS * PIECE_W + PIECE_LAP];

// How different two of the picture's pixels are.
static s32 difference(u16 a, u16 b) {
    s32 sum = 0;
    s32 i;

    for (i = 1; i <= 11; i += 5) {
        s32 d = ((a >> i) & 0x1F) - ((b >> i) & 0x1F);

        sum += d * d;
    }
    return sum;
}

// The line down `length` rows of PIECE_LAP differences whose sum is the least, at most a column aside from row to row.
static void least_line(s32 cost[][PIECE_LAP], s32 length, s8* line) {
    s32 i;
    s32 j;
    s32 k;

    for (i = 1; i < length; i++) {
        for (j = 0; j < PIECE_LAP; j++) {
            s32 least = cost[i - 1][j];

            for (k = j - 1; k <= j + 1; k += 2) {
                if ((k >= 0) && (k < PIECE_LAP) && (cost[i - 1][k] < least)) {
                    least = cost[i - 1][k];
                }
            }
            cost[i][j] += least;
        }
    }
    k = 0;
    for (j = 1; j < PIECE_LAP; j++) {
        if (cost[length - 1][j] < cost[length - 1][k]) {
            k = j;
        }
    }
    line[length - 1] = k;
    for (i = length - 2; i >= 0; i--) {
        s32 from = k;

        for (j = from - 1; j <= from + 1; j++) {
            if ((j >= 0) && (j < PIECE_LAP) && (cost[i][j] < cost[i][k])) {
                k = j;
            }
        }
        line[i] = k;
    }
}

static void make_fence(const Picture* p, s32 side) {
    static s32 cost[LAPPED_H][PIECE_LAP];
    s8 left[LAPPED_H];
    s8 top[LAPPED_W];
    s32 across;
    s32 down;
    s32 x;
    s32 y;

    for (y = 0; y < FENCE_ROWS; y++) {
        for (x = 0; x < PIECE_LAP; x++) {
            fence[y][x] = texel(p, side, SCREEN_W - PIECE_LAP + x, y);
        }
    }
    for (across = 0; across < FENCE_ACROSS; across++) {
        for (down = 0; down < FENCE_DOWN; down++) {
            s32 from_x = fence_pieces[side][across][down][0] * 2;
            s32 from_y = fence_pieces[side][across][down][1];
            s32 to_x = across * PIECE_W;
            s32 to_y = (down == 0) ? 0 : (down * PIECE_H - PIECE_LAP);
            s32 height = (down == 0) ? PIECE_H : LAPPED_H;

            for (y = 0; y < height; y++) {
                for (x = 0; x < PIECE_LAP; x++) {
                    cost[y][x] = difference(fence[to_y + y][to_x + x], texel(p, side, from_x + x, from_y + y));
                }
            }
            least_line(cost, height, left);
            if (down != 0) {
                for (x = 0; x < LAPPED_W; x++) {
                    for (y = 0; y < PIECE_LAP; y++) {
                        cost[x][y] = difference(fence[to_y + y][to_x + x], texel(p, side, from_x + x, from_y + y));
                    }
                }
                least_line(cost, LAPPED_W, top);
            }
            for (y = 0; y < height; y++) {
                for (x = 0; x < LAPPED_W; x++) {
                    if ((x >= left[y]) && ((down == 0) || (y >= top[x]))) {
                        fence[to_y + y][to_x + x] = texel(p, side, from_x + x, from_y + y);
                    }
                }
            }
        }
    }
}

// The arena. At the picture's side the rail is the rows from the fence's last to RAIL_BOTTOM, its shadow on the floor with it, and it
// climbs RAIL_CLIMB rows more, level from RAIL_LEVEL pixels out.
#define RAIL_TOP FENCE_ROWS
#define RAIL_BOTTOM 164
#define RAIL_CLIMB 25
#define RAIL_LEVEL 80

static void make_arena(const Picture* p, s32 side) {
    s32 x;
    s32 y;

    make_fence(p, side);
    for (x = 0; x < SIDE_W; x++) {
        f32 left = (x < RAIL_LEVEL) ? (1.0f - (f32)x / RAIL_LEVEL) : 0.0f;
        f32 climbed = RAIL_CLIMB * (1.0f - left * left * left);

        for (y = 0; y < SCREEN_H; y++) {
            f32 row = y + climbed;

            if (row >= RAIL_BOTTOM) {
                put_grained(side, x, y, average(p, side, SCREEN_W - 10, (y < RAIL_BOTTOM + 4) ? (RAIL_BOTTOM + 4) : y, 10, 1), 1.0f);
            } else if (row >= RAIL_TOP) {
                s32 whole = (s32)row;

                put_grained(side, x, y,
                            between(average(p, side, SCREEN_W - 3, whole, 3, 1),
                                    average(p, side, SCREEN_W - 3, whole + 1, 3, 1), row - whole), 1.0f);
            } else {
                put(side, x, y, colour_of(fence[y][x + PIECE_LAP]));
            }
        }
    }
}

// The vault's coins that are whole in its picture: each one's middle and half its width and height.
static const struct {
    s16 x;
    s16 y;
    u8 half_w;
    u8 half_h;
} coins[] = {
    { 47, 196, 16, 14 }, { 18, 203, 14, 12 }, { 51, 224, 15, 14 }, { 93, 229, 14, 11 }, // the heap at the front
    { 132, 54, 9, 9 },   { 152, 52, 11, 9 },  { 176, 55, 10, 8 },  { 196, 52, 10, 8 },  // along the wall
};

// Where they lie past the picture's sides, the nearer ones last: a coin, how far out its middle is, and its row. The
// first at each side past the wall's row end the ones the side cuts.
#define COINS_LAID 15
static const struct {
    u8 coin;
    s16 out;
    u8 y;
} laid[2][COINS_LAID] = {
    { { 5, 42, 53 }, { 7, 64, 54 }, { 4, 88, 52 }, { 6, 110, 55 }, { 5, 140, 53 }, { 1, 3, 160 }, { 1, 38, 148 },
      { 3, 70, 166 }, { 0, 74, 198 }, { 1, 104, 207 }, { 3, 46, 212 }, { 2, 78, 225 }, { 3, 150, 226 }, { 3, 24, 231 },
      { 0, 148, 205 } },
    { { 6, 34, 54 }, { 4, 58, 53 }, { 5, 82, 55 }, { 7, 108, 52 }, { 6, 142, 54 }, { 1, 4, 117 }, { 1, 3, 135 },
      { 1, 36, 142 }, { 3, 66, 160 }, { 0, 72, 200 }, { 2, 102, 210 }, { 1, 146, 212 }, { 2, 82, 226 }, { 3, 48, 230 },
      { 3, 150, 228 } },
};

// The sacks the sides cut: how far out each one's middle is, its row, and half its width and height.
#define SACKS 3
static const struct {
    s16 out;
    s16 y;
    u8 half_w;
    u8 half_h;
} sacks[2][SACKS] = {
    { { 0, 88, 24, 35 }, { -6, 214, 24, 16 }, { 0, 0, 0, 0 } },
    { { -3, 33, 8, 10 }, { -14, 82, 23, 40 }, { -10, 214, 32, 54 } },
};

// Where the wall ends, and the rows the floor's flags begin at.
#define WALL_ROWS 48
static const u8 flags[] = { WALL_ROWS, 66, 92, 128, 176, SCREEN_H };
// Out to here the wall goes over from the picture's left side to its own even dark; at the right a sack is before it.
#define WALL_BLEND 24

static void make_vault(const Picture* p, s32 side) {
    // The floor's own colour down the room, where the picture shows it at its left: a row, and the average there.
    const u8 floor_rows[] = { WALL_ROWS, 120, 180, SCREEN_H };
    Colour floor[4];
    Colour edge[SCREEN_H];
    s32 x;
    s32 y;
    s32 i;

    // (Its left side's columns, counted outward, are its last ones.)
    floor[0] = average(p, 0, SCREEN_W - 12, 49, 12, 6);
    floor[1] = average(p, 0, SCREEN_W - 6, 120, 6, 25);
    floor[2] = average(p, 0, SCREEN_W - 18, 174, 16, 14);
    floor[3] = average(p, 0, SCREEN_W - 12, 231, 10, 8);
    for (y = 0; y < SCREEN_H; y++) {
        s32 top = (y < 2) ? 0 : ((y > SCREEN_H - 3) ? (SCREEN_H - 5) : (y - 2));

        edge[y] = average(p, side, SCREEN_W - 3, top, 3, 5);
    }

    for (y = 0; y < SCREEN_H; y++) {
        Colour base;
        s32 row = 0;

        if (y < WALL_ROWS) {
            base = average(p, 0, SCREEN_W - 14, y, 14, 1);
        } else {
            for (i = 0; y >= floor_rows[i + 1]; i++) {
            }
            base = between(floor[i], floor[i + 1], (f32)(y - floor_rows[i]) / (floor_rows[i + 1] - floor_rows[i]));
            while (y >= flags[row + 1]) {
                row++;
            }
        }
        for (x = 0; x < SIDE_W; x++) {
            f32 light = 1.0f;

            if (y < WALL_ROWS) {
                put_grained(side, x, y, ((side == 0) && (x < WALL_BLEND)) ? between(edge[y], base, (f32)x / WALL_BLEND) : base, 1.0f);
                continue;
            }
            // The flags grow towards the front, the joints between them leaning outward: a dark line, a lit one by it.
            i = (x + SCREEN_W - (y - WALL_ROWS) * 2 / 9 + row * 23) % (34 + row * 9);
            if ((i == 0) || ((row > 0) && (y == flags[row]))) {
                light = 0.62f;
            } else if ((i == 1) || ((row > 0) && (y == flags[row] + 1))) {
                light = 1.18f;
            }
            put_grained(side, x, y, base, light);
        }
    }

    for (i = 0; i < SACKS; i++) {
        for (y = sacks[side][i].y - sacks[side][i].half_h; y <= sacks[side][i].y + sacks[side][i].half_h; y++) {
            f32 up;
            f32 start;

            if ((sacks[side][i].half_h == 0) || (y < 0) || (y >= SCREEN_H)) {
                continue;
            }
            up = (f32)(y - sacks[side][i].y) / sacks[side][i].half_h;
            up = 1.0f - up * up;
            start = (sacks[side][i].out < 0) ? ((f32)sacks[side][i].out / sacks[side][i].half_w) : 0.0f;
            start *= start;
            for (x = 0; x < SIDE_W; x++) {
                f32 across = (f32)(x - sacks[side][i].out) / sacks[side][i].half_w;

                across = (across > 0.0f) ? (across * across) : 0.0f;
                if (across >= up) {
                    break;
                }
                // Darker as it turns away from the room.
                put_grained(side, x, y, edge[y], 1.0f - 0.8f * ((across > start) ? ((across - start) / (up - start)) : 0.0f));
            }
        }
    }

    for (i = 0; i < COINS_LAID; i++) {
        s32 coin = laid[side][i].coin;
        s32 half_w = coins[coin].half_w;
        s32 half_h = coins[coin].half_h;

        for (y = -half_h; y <= half_h; y++) {
            for (x = -half_w; x <= half_w; x++) {
                s32 out = laid[side][i].out + (side ? x : -x);
                s32 to_y = laid[side][i].y + y;

                if ((out >= 0) && (out < SIDE_W) && (to_y < SCREEN_H) && (coins[coin].y + y < SCREEN_H) &&
                    (x * x * half_h * half_h + y * y * half_w * half_w <= half_w * half_w * half_h * half_h)) {
                    put(side, out, to_y, colour_of(texel(p, 1, coins[coin].x + x, coins[coin].y + y)));
                }
            }
        }
    }
}

static void make_sides(const Picture* p, s32 overlay) {
    s32 side;
    s32 y;

    for (side = 0; side < 2; side++) {
        if (overlay == BUMPER_BALLOON_CARS) {
            make_arena(p, side);
        } else {
            make_vault(p, side);
        }
        for (y = 0; y < SCREEN_H; y++) {
            put(side, -1, y, colour_of(texel(p, side, SCREEN_W - 1, y)));
            sides[side][y][SIDE_W + 1] = sides[side][y][SIDE_W - TILE + 1];
        }
    }
}

static Vtx vertices[2][STRIPS][REACH][(PARTS + 1) * 2];
static Gfx walls[COMMANDS] __attribute__((aligned(8)));
static Mtx projection;
static Mtx identity;
static Vp viewport = { { { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 }, { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 } } };
// The sprite being drawn, its data, where it is the room's picture.
static u8* room = NULL;
// The picture the sides were made from: its room, texels, palette and a sum of its outer columns.
static u32 made_from[4];

static s32 light_at(s32 out) {
    s32 i = 0;

    while (out > falloff[i + 1].out) {
        i++;
    }
    return falloff[i].light +
           (falloff[i + 1].light - falloff[i].light) * (out - falloff[i].out) / (falloff[i + 1].out - falloff[i].out);
}

static void make_walls(void) {
    Gfx* list = walls;
    s32 side;
    s32 strip;
    s32 tile;
    s32 i;
    s32 j;

    guOrtho(&projection, 0, SCREEN_W, SCREEN_H, 0, -1, 1, PROJECTION_SCALE);
    // The clip space's own box, so no change.
    guOrtho(&identity, -1, 1, -1, 1, 1, -1, 1.0f);

    gEXPushViewport(list++);
    gSPViewport(list++, &viewport);
    gEXPushProjectionMatrix(list++);
    gEXMatrixGroup(list++, G_EX_ID_IGNORE, G_EX_INTERPOLATE_SIMPLE, G_EX_PUSH, G_MTX_PROJECTION, G_EX_COMPONENT_SKIP,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_ORDER_LINEAR, G_EX_EDIT_NONE, G_EX_ASPECT_ADJUST,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP);
    gSPMatrix(list++, &projection, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
    gEXMatrixGroupNoInterpolate(list++, G_EX_PUSH, G_MTX_MODELVIEW, G_EX_EDIT_NONE);
    gSPMatrix(list++, &identity, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_PUSH);
    gEXPushGeometryMode(list++);
    gSPClearGeometryMode(list++, G_ZBUFFER | G_CULL_BOTH | G_LIGHTING | G_FOG | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR);
    gSPSetGeometryMode(list++, G_SHADE | G_SHADING_SMOOTH);
    gSPTexture(list++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPPipeSync(list++);
    gEXPushOtherMode(list++);
    gEXPushCombineMode(list++);
    gDPSetCycleType(list++, G_CYC_1CYCLE);
    gDPSetTexturePersp(list++, G_TP_PERSP);
    gDPSetTextureLUT(list++, G_TT_NONE);
    gDPSetTextureFilter(list++, G_TF_BILERP);
    gDPSetAlphaCompare(list++, G_AC_NONE);
    gDPSetRenderMode(list++, G_RM_OPA_SURF, G_RM_OPA_SURF2);
    gDPSetCombineMode(list++, G_CC_MODULATERGB, G_CC_MODULATERGB);

    for (side = 0; side < 2; side++) {
        for (strip = 0; strip < STRIPS; strip++) {
            s32 top = strip * STRIP_ROWS;
            s32 bottom = (top + STRIP_ROWS > SCREEN_H) ? SCREEN_H : top + STRIP_ROWS;
            s32 first = (top == 0) ? 0 : top - 1;
            s32 last = (first + LOAD_ROWS > SCREEN_H) ? SCREEN_H - 1 : first + LOAD_ROWS - 1;

            for (tile = 0; tile < REACH; tile++) {
                Vtx* v = vertices[side][strip][tile];
                s32 from = ((tile < TILES) ? tile : (TILES - 1)) * TILE;

                for (i = 0; i <= PARTS; i++) {
                    s32 across = TILE * i / PARTS;
                    s32 out = tile * TILE + across;

                    for (j = 0; j < 2; j++) {
                        Vtx* corner = &v[i * 2 + j];

                        corner->v.ob[0] = side ? (SCREEN_W + out) : -out;
                        corner->v.ob[1] = j ? bottom : top;
                        corner->v.ob[2] = 0;
                        corner->v.flag = 0;
                        // A texel lies at its left edge, as in the game's own rectangles, so the sides meet the picture
                        // as its columns meet each other.
                        corner->v.tc[0] = (from + across + side) << 5;
                        corner->v.tc[1] = (j ? bottom : top) << 5;
                        corner->v.cn[0] = corner->v.cn[1] = corner->v.cn[2] = light_at(out);
                        corner->v.cn[3] = 0xFF;
                    }
                }
                if (tile < TILES) {
                    gDPPipeSync(list++);
                    gDPLoadTextureTile(list++, sides[side], G_IM_FMT_RGBA, G_IM_SIZ_32b, SIDE_W + 2, SCREEN_H, from,
                                       first, from + TILE + 1, last, 0, G_TX_NOMIRROR | G_TX_CLAMP,
                                       G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
                }
                gSPVertex(list++, v, (PARTS + 1) * 2, 0);
                for (i = 0; i < PARTS * 2; i += 2) {
                    gSP2Triangles(list++, i, i + 1, i + 3, 0, i, i + 3, i + 2, 0);
                }
            }
        }
    }

    gDPPipeSync(list++);
    gEXPopCombineMode(list++);
    gEXPopOtherMode(list++);
    gEXPopGeometryMode(list++);
    gSPPopMatrix(list++, G_MTX_MODELVIEW);
    gEXPopMatrixGroup(list++, G_MTX_MODELVIEW);
    gEXPopMatrixGroup(list++, G_MTX_PROJECTION);
    gEXPopProjectionMatrix(list++);
    gEXPopViewport(list++);
    gSPEndDisplayList(list++);
}

// SprDisp(gfx, sprite)'s start: a sprite's data at 0x84 (its frames, 12 bytes each, at +0, its palette at +0xC, its
// bits a texel at +0x18), the frame shown an s16 at 0x90: its texels, then its width and height, u16s.
void room_sides_sprite(Gfx** gfx, u8* sprite) {
    s32 overlay = widescreen_current_overlay();
    u8* data;
    u8* frame;

    (void)gfx;
    room = NULL;
    if ((overlay != BUMPER_BALLOON_CARS) && (overlay != MAGNET_CARTA)) {
        return;
    }
    data = *(u8**)(sprite + 0x84);
    if ((data == NULL) || (*(u8**)data == NULL)) {
        return;
    }
    frame = *(u8**)data + *(s16*)(sprite + 0x90) * 12;
    if ((*(u16*)(frame + 4) == SCREEN_W) && (*(u16*)(frame + 6) == SCREEN_H) && (*(u16*)(data + 0x18) == 8) &&
        (*(u8**)frame != NULL) && (*(u16**)(data + 0xC) != NULL)) {
        room = data;
    }
}

// The sides, from this row down.
static void draw_walls(Gfx** gfx, s32 top) {
    gEXEnable((*gfx)++);
    gEXPushScissor((*gfx)++);
    gEXSetScissor((*gfx)++, G_SC_NON_INTERLACE, G_EX_ORIGIN_LEFT, G_EX_ORIGIN_RIGHT, 0, top, 0, SCREEN_H);
    gSPDisplayList((*gfx)++, walls);
    gEXPopScissor((*gfx)++);
}

// Its end, the picture drawn.
void room_sides_sprite_drawn(Gfx** gfx) {
    s32 overlay = widescreen_current_overlay();
    Picture picture;
    u32 sum = 0x811C9DC5;
    s32 x;
    s32 y;

    if (room == NULL) {
        return;
    }
    picture.texels = **(u8***)room;
    picture.palette = *(u16**)(room + 0xC);
    room = NULL;

    for (y = 0; y < SCREEN_H; y++) {
        for (x = 0; x < 4; x++) {
            sum = (sum ^ texel(&picture, 0, SCREEN_W - 1 - x, y)) * 0x01000193;
            sum = (sum ^ texel(&picture, 1, SCREEN_W - 1 - x, y)) * 0x01000193;
        }
    }
    if ((made_from[0] != (u32)overlay) || (made_from[1] != (u32)picture.texels) ||
        (made_from[2] != (u32)picture.palette) || (made_from[3] != sum)) {
        make_sides(&picture, overlay);
        make_walls();
        made_from[0] = (u32)overlay;
        made_from[1] = (u32)picture.texels;
        made_from[2] = (u32)picture.palette;
        made_from[3] = sum;
    }

    draw_walls(gfx, 0);
    // The sides filled the texture memory the picture's palette was loaded into.
    gDPLoadTLUT_pal256((*gfx)++, picture.palette);
}

// The rooms' rectangles over the 3D (func_80102AFC_11BC0C_BumperBalloonCars, func_80102AF8_1C6EA8_MagnetCarta: us.toml's
// hooks at their start and once they've written their list): at the picture's own size, not as wide as the window.
void room_sides_front(Gfx** gfx) {
    gEXEnable((*gfx)++);
    gEXSetRectAspect((*gfx)++, G_EX_ASPECT_ADJUST);
}

void room_sides_front_drawn(Gfx** gfx) {
    gEXSetRectAspect((*gfx)++, G_EX_ASPECT_AUTO);
    // Beside the vault's, the sides of the picture drawn before them.
    if ((widescreen_current_overlay() == MAGNET_CARTA) && (made_from[0] == MAGNET_CARTA)) {
        draw_walls(gfx, SCREEN_H - FRONT_ROWS);
    }
}

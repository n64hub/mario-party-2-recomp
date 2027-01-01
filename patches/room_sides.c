#include "picture_sides.h"

// Bumper Balloon Cars' (overlay 0x09) arena and Magnet Carta's (0x20) vault past 4:3's sides
// (n64hub/mario-party-trinity-recomp#1036).
//
// Each room is one picture behind the 3D, drawn whole at its own size in a wide window (picture_sides.c), and here it
// is carried on at either side, in the picture's own pixels:
// - The arena: its fence, pieced together from the fence at the picture's two sides and in its middle (fence_pieces);
//   the silver rail at the fence's foot, which the picture cuts as it climbs outward, on up to the line where the
//   floor ends; and the deep red floor below it.
// - The vault: its wall, courses of stone that come out of the dark of the picture's upper corners (make_vault_wall);
//   its floor, with the joints of its flags, which begins with the floor's colours at the picture's sides
//   (make_vault_floor); the sacks, coins and rope the sides cut, ended a little past them in the same light; and more of
//   its coins, whole ones, along the wall and in heaps at the front
//   (n64hub/mario-party-trinity-recomp#1106).
// Nothing is a mirror image of what is beside it but the ends of two of the vault's coins. The sides darken
// outward, by their vertex colours, to nearly black.
//
// Both rooms draw the picture's front again over the 3D, in rectangles of their own as wide as the screen (the arena's
// near rail, the vault's nearest coins), which a wide window would stretch: they're kept at the picture's own size
// (room_sides_front). Magnet Carta's are the picture's last 80 rows, so the same rows of the sides are drawn again
// beside them.

#define MAGNET_CARTA 0x20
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

s32 widescreen_current_overlay(void);

// How much of a side's light is left (of 255) this far past the picture. 53 is a 16:9 window's side, 107 a 21:9's and
// 267 a 32:9's.
typedef struct {
    s16 out;
    u8 light;
} Falloff;
static const Falloff arena_falloff[] = {
    { 0, 255 }, { 20, 222 }, { 53, 140 }, { 107, 70 }, { 200, 30 }, { 400, 15 }, { TILE * REACH, 15 },
};
static const Falloff vault_falloff[] = {
    { 0, 255 }, { 20, 240 }, { 53, 184 }, { 107, 104 }, { 200, 42 }, { 400, 18 }, { TILE * REACH, 18 },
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
    { 319, 117, 14, 7 }, { 319, 135, 11, 9 }, // the two its right side cuts in half
};

// Where they lie past the picture's sides, the nearer ones last: a coin, how far out its middle is, and its row. The
// ones less than half their width out end a coin the side cuts.
#define COINS_LAID 16
static const struct {
    u8 coin;
    s16 out;
    u8 y;
} laid[2][COINS_LAID] = {
    { { 5, 42, 53 }, { 7, 64, 54 }, { 4, 88, 52 }, { 6, 110, 55 }, { 5, 140, 53 }, { 1, 3, 160 }, { 1, 38, 148 },
      { 3, 70, 166 }, { 0, 74, 198 }, { 1, 104, 207 }, { 3, 46, 212 }, { 2, 78, 225 }, { 3, 108, 229 }, { 3, 24, 231 },
      { 0, 104, 172 }, { 1, 18, 211 } },
    { { 6, 34, 54 }, { 4, 58, 53 }, { 5, 82, 55 }, { 7, 108, 52 }, { 6, 142, 54 }, { 8, 0, 117 }, { 9, 0, 135 },
      { 1, 36, 142 }, { 3, 66, 160 }, { 0, 72, 200 }, { 2, 102, 210 }, { 1, 106, 190 }, { 2, 82, 226 }, { 3, 48, 230 },
      { 3, 108, 231 }, { 1, 100, 156 } },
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
    { { -3, 33, 8, 10 }, { -14, 82, 23, 40 }, { -10, 214, 32, 58 } },
};

// The coil of rope the left side cuts: its middle's row, half its width and height, and the rope's width.
#define ROPE_Y 136
#define ROPE_HALF_W 7
#define ROPE_HALF_H 13
#define ROPE_WIDE 4

// Where the wall ends, and the rows the floor's flags begin at, with how wide they are. Every width is a part of TILE,
// so that the last column of a side, which is drawn again and again, goes on from itself.
#define WALL_ROWS 48
static const u8 flags[] = { WALL_ROWS, 66, 92, 128, 176, SCREEN_H };
static const u8 flag_widths[] = { 31, 31, 62, 62, 62 };
// The wall's courses of stone. The picture's upper corners are all but black, so the stone comes out of the dark from
// WALL_DARK pixels past them to WALL_LIT, and it's darker toward the top. WALL_EDGE is the most light the wall has at the
// picture's side.
#define STONE_H 12
#define STONE_W 31
#define WALL_DARK 2
#define WALL_LIT 40
#define WALL_EDGE 20

// The floor's own colour down the room as the picture shows it nearest each side: a row, and a box of floor there. The
// right side shows little of it, and has the left one's where a sack stands on its own.
#define FLOOR_ROWS 5
static const struct {
    u8 row;
    u8 of_left;
    s16 x;
    u8 y;
    u8 w;
    u8 h;
} floors[2][FLOOR_ROWS] = {
    { { 50, 1, 0, 48, 12, 5 }, { 120, 1, 7, 117, 5, 8 }, { 143, 1, 6, 139, 6, 9 }, { 182, 1, 0, 176, 5, 14 },
      { 234, 1, 0, 230, 12, 9 } },
    { { 50, 1, 0, 48, 12, 5 }, { 108, 0, 317, 146, 3, 9 }, { 150, 0, 317, 146, 3, 9 }, { 190, 1, 0, 176, 5, 14 },
      { 234, 1, 0, 230, 12, 9 } },
};

// A wave of TILE pixels, of 1 to either side, `at` pixels along.
static f32 wave(s32 at) {
    f32 t = (f32)(at % TILE) / (TILE / 2) - 1.0f;

    return 4.0f * t * (1.0f - ((t < 0.0f) ? -t : t));
}

static f32 clamped(f32 v) {
    return (v < 0.0f) ? 0.0f : ((v > 1.0f) ? 1.0f : v);
}

static f32 smooth(f32 v) {
    v = clamped(v);
    return v * v * (3.0f - 2.0f * v);
}

// The light beside a joint this far off: a dark line, and the stone's edge past it lit.
static f32 joint_light(f32 off) {
    if (off < 0.0f) {
        off = -off * 2.0f;
    }
    if (off < 1.5f) {
        return 0.58f + 0.42f * clamped(off - 0.5f);
    }
    return 1.0f + 0.14f * clamped(3.0f - off);
}

// A box of the picture, by its own columns.
static Colour box(const Picture* p, s32 x, s32 y, s32 width, s32 height) {
    return average(p, 1, x, y, width, height);
}

static void make_vault_wall(const Picture* p, s32 side, const Colour* edge) {
    // The wall where the picture has light on it, green on its left and brown on its right.
    Colour stone = side ? box(p, 284, 8, 8, 14) : box(p, 22, 30, 8, 14);
    s32 x;
    s32 y;
    s32 i;

    for (y = 0; y < WALL_ROWS; y++) {
        s32 course = y / STONE_H;
        f32 down = 0.5f + 0.5f * y / WALL_ROWS;
        Colour dark = edge[y];

        // A sack in front of the wall lends it no light.
        for (i = 0; i < 3; i++) {
            dark.c[i] = (dark.c[i] > WALL_EDGE) ? WALL_EDGE : dark.c[i];
        }

        for (x = 0; x < SIDE_W; x++) {
            s32 along = x + TILE + course * 19 + (s32)(wave(y * 5 + course * 17) * 1.2f);
            s32 number = (along / STONE_W) % 2 + course * 2;
            f32 lit = smooth((f32)(x - WALL_DARK) / (WALL_LIT - WALL_DARK));
            f32 tone = 0.86f + 0.04f * grain(number, side + 3);
            Colour colour = stone;
            f32 across = joint_light(along % STONE_W);
            f32 under = joint_light(y % STONE_H + wave(x * 2 + course * 20) * 0.5f);

            if (course == 0) {
                under = 1.0f;
            }
            for (i = 0; i < 3; i++) {
                colour.c[i] = (s32)(colour.c[i] * 1.5f * tone * down * ((across < under) ? across : under));
            }
            put_grained(side, x, y, between(dark, colour, lit), 1.0f);
        }
    }
}

static void make_vault_floor(const Picture* p, s32 side) {
    Colour floor[FLOOR_ROWS];
    Colour even;
    s32 x;
    s32 y;
    s32 i;

    for (i = 0; i < FLOOR_ROWS; i++) {
        floor[i] = box(p, floors[side][i].x, floors[side][i].y, floors[side][i].w, floors[side][i].h);
    }
    even = between(floor[0], floor[3], 0.5f);

    for (y = WALL_ROWS; y < SCREEN_H; y++) {
        Colour near;
        s32 row = 0;

        for (i = 0; (i < FLOOR_ROWS - 2) && (y >= floors[side][i + 1].row); i++) {
        }
        near = between(floor[i], floor[i + 1],
                       smooth((f32)(y - floors[side][i].row) / (floors[side][i + 1].row - floors[side][i].row)));
        for (x = 0; x < SIDE_W; x++) {
            f32 bent = y + wave(x + 11) * 1.5f;
            f32 light;
            f32 down;
            s32 along;

            for (row = 0; (row < 4) && (bent >= flags[row + 1]); row++) {
            }
            // The joints between the flags lean outward toward the front, none of them quite straight.
            along = x + TILE * 2 - (y - WALL_ROWS) * 2 / 9 + row * 23 + (s32)(wave(y * 3 + row * 29) * 1.5f);
            light = joint_light(along % flag_widths[row]);
            down = (row == 0) ? 1.0f : joint_light(bent - flags[row]);
            if (down < light) {
                light = down;
            }
            light *= 0.92f + 0.02f * grain((along / flag_widths[row]) % (TILE / flag_widths[row]) + row * 5, side + 7);
            // No joint right at the picture's side, where it has none.
            light = 1.0f + (light - 1.0f) * clamped(x / 5.0f);
            put_grained(side, x, y, between(near, even, smooth(x / 90.0f) * 0.6f), light);
        }
    }
}

static void make_vault(const Picture* p, s32 side) {
    Colour edge[SCREEN_H];
    Colour rope = box(p, 2, 126, 2, 4);
    s32 x;
    s32 y;
    s32 i;
    s32 k;

    for (y = 0; y < SCREEN_H; y++) {
        s32 top = (y < 1) ? 0 : ((y > SCREEN_H - 2) ? (SCREEN_H - 3) : (y - 1));

        edge[y] = average(p, side, SCREEN_W - 2, top, 2, 3);
    }
    make_vault_wall(p, side, edge);
    make_vault_floor(p, side);

    if (side == 0) {
        for (y = -ROPE_HALF_H; y <= ROPE_HALF_H; y++) {
            for (x = 0; x < ROPE_HALF_W; x++) {
                f32 outer = (f32)(x * x) / (ROPE_HALF_W * ROPE_HALF_W) + (f32)(y * y) / (ROPE_HALF_H * ROPE_HALF_H);
                f32 inner = (f32)(x * x) / ((ROPE_HALF_W - ROPE_WIDE) * (ROPE_HALF_W - ROPE_WIDE)) +
                            (f32)(y * y) / ((ROPE_HALF_H - ROPE_WIDE) * (ROPE_HALF_H - ROPE_WIDE));

                if ((outer <= 1.0f) && (inner >= 1.0f)) {
                    put_grained(side, x, ROPE_Y + y, rope, 1.25f - 0.6f * outer);
                }
            }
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
                f32 turned;

                across = (across > 0.0f) ? (across * across) : 0.0f;
                if (across >= up) {
                    break;
                }
                // Darker as it turns away from the room, hardly at all beside the picture.
                turned = (across > start) ? ((across - start) / (up - start)) : 0.0f;
                put_grained(side, x, y, edge[y], 1.0f - 0.8f * turned * (0.4f + 0.6f * turned));
            }
        }
    }

    for (i = 0; i < COINS_LAID; i++) {
        s32 coin = laid[side][i].coin;
        s32 half_w = coins[coin].half_w;
        s32 half_h = coins[coin].half_h;
        s32 out = laid[side][i].out;
        f32 gain[3] = { 1.0f, 1.0f, 1.0f };

        // One that ends a coin the side cuts is in that one's light.
        if ((out > 0) && (out < half_w)) {
            s32 rows = half_h / 2;
            Colour beside = average(p, side, SCREEN_W - 3, laid[side][i].y - rows, 3, rows * 2);
            Colour own = box(p, coins[coin].x + (side ? -out : (out - 2)), coins[coin].y - rows, 3, rows * 2);

            for (k = 0; k < 3; k++) {
                gain[k] = (own.c[k] > 0) ? ((f32)beside.c[k] / own.c[k]) : 1.0f;
                gain[k] = (gain[k] < 0.6f) ? 0.6f : ((gain[k] > 1.4f) ? 1.4f : gain[k]);
            }
        }
        for (y = -half_h; y <= half_h; y++) {
            for (x = -half_w; x <= half_w; x++) {
                s32 to_x = out + (side ? x : -x);
                s32 to_y = laid[side][i].y + y;

                if ((to_x >= 0) && (to_x < SIDE_W) && (to_y < SCREEN_H) && (coins[coin].y + y < SCREEN_H) &&
                    (x * x * half_h * half_h + y * y * half_w * half_w <= half_w * half_w * half_h * half_h)) {
                    s32 from_x = coins[coin].x + x;
                    Colour colour;

                    // The half the picture doesn't have is the other one's mirror image.
                    if (from_x >= SCREEN_W) {
                        from_x = (SCREEN_W - 1) * 2 - from_x;
                    }
                    colour = colour_of(texel(p, 1, from_x, coins[coin].y + y));

                    for (k = 0; k < 3; k++) {
                        colour.c[k] = (s32)(colour.c[k] * gain[k]);
                    }
                    put(side, to_x, to_y, colour);
                }
            }
        }
    }
}

static void make_sides(const Picture* p, void (*make_side)(const Picture*, s32)) {
    s32 side;
    s32 y;

    for (side = 0; side < 2; side++) {
        make_side(p, side);
        for (y = 0; y < SCREEN_H; y++) {
            put(side, -1, y, colour_of(texel(p, side, SCREEN_W - 1, y)));
            sides[side][y][SIDE_W + 1] = sides[side][y][SIDE_W - TILE + 1];
        }
    }
}

static Vtx vertices[2][STRIPS][REACH][(PARTS + 1) * 2];
static Gfx walls[COMMANDS] __attribute__((aligned(8)));
// What draws all of the sides, and the rows of them beside the vault's over the 3D; and whether they are the vault's.
static Gfx whole[64] __attribute__((aligned(8)));
static Gfx lower[64] __attribute__((aligned(8)));
static s32 vault = FALSE;

static s32 light_at(const Falloff* falloff, s32 out) {
    s32 i = 0;

    while (out > falloff[i + 1].out) {
        i++;
    }
    return falloff[i].light +
           (falloff[i + 1].light - falloff[i].light) * (out - falloff[i].out) / (falloff[i + 1].out - falloff[i].out);
}

static void make_walls(const Falloff* falloff) {
    Gfx* list = walls;
    s32 side;
    s32 strip;
    s32 tile;
    s32 i;
    s32 j;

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
                        corner->v.cn[0] = corner->v.cn[1] = corner->v.cn[2] = light_at(falloff, out);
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

    gSPEndDisplayList(list++);

    list = picture_sides_begin(whole);
    gSPDisplayList(list++, walls);
    picture_sides_end(list);

    list = picture_sides_begin(lower);
    gEXSetScissor(list++, G_SC_NON_INTERLACE, G_EX_ORIGIN_LEFT, G_EX_ORIGIN_RIGHT, 0, SCREEN_H - FRONT_ROWS, 0, SCREEN_H);
    gSPDisplayList(list++, walls);
    picture_sides_end(list);
}

Gfx* arena_sides(u8* texels, u16* palette) {
    Picture picture = { texels, palette };

    make_sides(&picture, make_arena);
    make_walls(arena_falloff);
    vault = FALSE;
    return whole;
}

Gfx* vault_sides(u8* texels, u16* palette) {
    Picture picture = { texels, palette };

    make_sides(&picture, make_vault);
    make_walls(vault_falloff);
    vault = TRUE;
    return whole;
}

// The rooms' rectangles over the 3D (func_80102AFC_11BC0C_BumperBalloonCars, func_80102AF8_1C6EA8_MagnetCarta: us.toml's
// hooks at their start and once they've written their list): at the picture's own size, not as wide as the window.
void room_sides_front(Gfx** gfx) {
    gEXEnable((*gfx)++);
    gEXSetRectAspect((*gfx)++, G_EX_ASPECT_ADJUST);
}

void room_sides_front_drawn(Gfx** gfx) {
    gEXSetRectAspect((*gfx)++, G_EX_ASPECT_AUTO);
    if (vault && (widescreen_current_overlay() == MAGNET_CARTA)) {
        gSPDisplayList((*gfx)++, lower);
    }
}

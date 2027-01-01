#include "room_sides.h"

s32 recomp_bg_zoom_2d(void);

// Dizzy Dancing's (overlay 0x36) music box and the floor it stands on past 4:3's sides
// (n64hub/mario-party-trinity-recomp#1113).
//
// The box is one picture behind the 3D, zoomed with it until its top and bottom cost too much (widescreen.c's
// zoomed_scenes), and ended in black in a wider window. Here it goes on at either side, in the picture's own pixels:
// - The floor, which the picture shows a corner of at its top left and top right: a parquet of square blocks of four
//   planks, turned across and along in turn, seen from above at a slant. The blocks are laid on at the picture's own
//   size, place and slant, each from one of the picture's whole blocks.
// - The box, whose gold edge the picture's sides cut two thirds down: the edge runs on along its own line to the
//   window's bottom, the box's wood inside it. From FRONT_ROW down that wood isn't in the picture, which is blue there,
//   but in a second one of the box's front, which the game draws over the 3D.
//
// The rows at the top and bottom that the zoom cuts are painted from the nearest the picture has; no window shows them.

// The scene's zoom in a window as wide as zoomed_scenes' 1.8 and wider; a narrower one ends before the sides.
#define ZOOM (1.8f * 3.0f / 4.0f)

static const Falloff parquet_falloff[] = {
    { 0, 255 }, { 53, 245 }, { 156, 195 }, { TILE * REACH, 195 },
};

// The floor in perspective: a row is HORIZON + y from the line its planks meet at, a place across it is (x - the
// middle) over that, and the rows of blocks begin at even steps of one over it, the first at FIRST_ROW.
#define HORIZON 465.0f
#define FIRST_ROW 41
#define BLOCK_DOWN 6.67e-5f
#define BLOCK_ACROSS 0.0525f
// The first joint between two blocks outside the box, left and right.
static const f32 joints[2] = { 0.322f, 0.292f };
// How the blocks beside the box lie, whose line the picture shows: 1 where the planks run across.
#define ROWS_SEEN 4
static const u8 beside_box[2][ROWS_SEEN] = { { 0, 1, 0, 0 }, { 0, 0, 1, 0 } };

// The picture's blocks the others are painted from: the first row's at both sides, planks running along, and the left
// side's second, planks running across. From CLEAR, just outside the box's shadow, to the picture's side.
#define CLEAR 0.2765f

// The rows whose floor the light is measured over, and the row past which it grows no more.
#define LIGHT_FROM 33
#define LIGHT_TO 112
#define LIGHT_MOST 105

// The box's outer edge, in columns in from the picture's side: 26 at row 31, past the side from row 127.
static f32 box_edge(f32 y) {
    return 26.0f - 0.2717f * (y - 31.0f);
}

// Its gold is the picture's rows EDGE_FROM to EDGE_FROM + EDGE_ROWS over again, EDGE_COLUMNS_IN columns further out
// each time, from its shadow on the floor to where the wood begins.
#define EDGE_FROM 109
#define EDGE_ROWS 11
#define EDGE_COLUMNS_IN 3
#define EDGE_SHADOW -2.0f
#define EDGE_WOOD 7.0f
#define EDGE_FADE 4.0f

// The picture of the box's front: as wide as the screen, from this row down. The game loads it as the minigame starts.
#define FRONT_ROW 160
#define FRONT (*(FrontPicture**)0x80107868)

typedef struct {
    s32 unknown[2];
    u8* texels;
    u16* palette;
} FrontPicture;

// How far past the picture the floor comes to its own colours from the picture's.
#define MEET 12

typedef struct {
    f32 c[3];
} ColourF;

// A pixel of the picture, `in` columns in from a side.
static Colour inside(const Picture* p, s32 side, s32 in, s32 y) {
    in = (in < 0) ? 0 : in;
    return colour_of(texel(p, side, SCREEN_W - 1 - in, y));
}

// The same between pixels.
static ColourF inside_at(const Picture* p, s32 side, f32 in, f32 y) {
    s32 column = (s32)in;
    s32 row = (s32)y;
    f32 across = in - column;
    f32 down = y - row;
    Colour a = inside(p, side, column, row);
    Colour b = inside(p, side, column + 1, row);
    Colour c = inside(p, side, column, row + 1);
    Colour d = inside(p, side, column + 1, row + 1);
    ColourF o;
    s32 i;

    for (i = 0; i < 3; i++) {
        o.c[i] = (a.c[i] * (1.0f - across) + b.c[i] * across) * (1.0f - down) +
                 (c.c[i] * (1.0f - across) + d.c[i] * across) * down;
    }
    return o;
}

// The floor's light down the picture, the line nearest to each row's average: what it is at row 0, and what a row adds.
static void floor_light(const Picture* p, ColourF* start, ColourF* step) {
    f32 rows = 0.0f;
    f32 sum_y = 0.0f;
    f32 sum_yy = 0.0f;
    ColourF sum = { { 0.0f, 0.0f, 0.0f } };
    ColourF sum_by_y = { { 0.0f, 0.0f, 0.0f } };
    s32 i;
    s32 y;

    for (y = LIGHT_FROM; y < LIGHT_TO; y++) {
        s32 width = (s32)box_edge(y) - 4;
        Colour left;
        Colour right;

        if (width < 3) {
            break;
        }
        left = average(p, 0, SCREEN_W - width, y, width, 1);
        right = average(p, 1, SCREEN_W - width, y, width, 1);
        rows += 1.0f;
        sum_y += y;
        sum_yy += (f32)y * y;
        for (i = 0; i < 3; i++) {
            f32 both = (left.c[i] + right.c[i]) * 0.5f;

            sum.c[i] += both;
            sum_by_y.c[i] += both * y;
        }
    }
    for (i = 0; i < 3; i++) {
        step->c[i] = (rows * sum_by_y.c[i] - sum_y * sum.c[i]) / (rows * sum_yy - sum_y * sum_y);
        start->c[i] = (sum.c[i] - step->c[i] * sum_y) / rows;
    }
}

// The row `down` of the way through a row of blocks.
static f32 row_at(s32 row, f32 down) {
    return 1.0f / (1.0f / (FIRST_ROW + HORIZON) - (row + down) * BLOCK_DOWN) - HORIZON;
}

// A whole number below v, which is over -16.
static s32 below(f32 v) {
    return (s32)(v + 16.0f) - 16;
}

static void make_floor(const Picture* p, s32 side) {
    ColourF start;
    ColourF step;
    s32 x;
    s32 y;
    s32 i;

    floor_light(p, &start, &step);
    for (y = 0; y < SCREEN_H; y++) {
        f32 through = (1.0f / (FIRST_ROW + HORIZON) - 1.0f / (y + HORIZON)) / BLOCK_DOWN;
        s32 row = below(through);

        through -= row;
        for (x = 0; x < SIDE_W; x++) {
            f32 along = ((SCREEN_W / 2 + x + 0.5f) / (y + HORIZON) - joints[side]) / BLOCK_ACROSS;
            s32 block = below(along);
            s32 turned = (block + row + 1 + side) & 1;
            // Each block its own way round, and from either side's.
            s32 way = (block * 7 + row * 13 + side * 5) & 3;
            f32 from_y;
            f32 clear;
            f32 place;
            ColourF colour;
            Colour painted;

            if ((block < 0) && (row >= 0) && (row < ROWS_SEEN)) {
                turned = beside_box[side][row];
            }
            from_y = row_at(turned, (way & 2) ? (1.0f - through) : through);
            // As much of a block as the picture has clear of the box, there and back again.
            clear = (SCREEN_W / 2 - 1) / (row_at(turned, 1.0f) + HORIZON) - CLEAR;
            place = (along - block) * BLOCK_ACROSS * (turned ? 0.45f : 1.0f);
            while (place >= clear * 2.0f) {
                place -= clear * 2.0f;
            }
            if (place > clear) {
                place = clear * 2.0f - place;
            }
            colour = inside_at(p, (turned || (way & 1)) ? 0 : 1,
                               SCREEN_W / 2 - 0.5f - (CLEAR + place) * (from_y + HORIZON), from_y);
            for (i = 0; i < 3; i++) {
                f32 light = start.c[i] + step.c[i] * ((y > LIGHT_MOST) ? LIGHT_MOST : y);

                painted.c[i] = (s32)(colour.c[i] * light / (start.c[i] + step.c[i] * from_y));
            }
            put(side, x, y, painted);
        }
    }
}

// The picture's own colours at its side, where it shows the floor there, led over into the painted ones.
static void meet_floor(const Picture* p, s32 side) {
    s32 x;
    s32 y;
    s32 i;
    s32 j;

    for (y = 0; y < SCREEN_H; y++) {
        f32 off[3] = { 0.0f, 0.0f, 0.0f };

        if (box_edge(y) < 8.0f) {
            break;
        }
        for (j = y; j < y + 3; j++) {
            u32 first = room_sides_painted[side][j][1];
            Colour own = inside(p, side, 0, j);

            for (i = 0; i < 3; i++) {
                off[i] += (own.c[i] - (s32)((first >> (24 - 8 * i)) & 0xFF)) / 3.0f;
            }
        }
        for (x = 0; x < MEET; x++) {
            u32 pixel = room_sides_painted[side][y][x + 1];
            Colour colour;

            for (i = 0; i < 3; i++) {
                colour.c[i] = (s32)((pixel >> (24 - 8 * i)) & 0xFF) + (s32)(off[i] * (MEET - x) / MEET);
            }
            put(side, x, y, colour);
        }
    }
}

static void make_box(const Picture* p, s32 side) {
    const FrontPicture* loaded = FRONT;
    Picture front = *p;
    s32 x;
    s32 y;
    s32 i;

    if (loaded != NULL) {
        // Counted from the screen's top, as the picture's rows.
        front.texels = loaded->texels - FRONT_ROW * SCREEN_W;
        front.palette = loaded->palette;
    }
    for (y = EDGE_FROM; y < SCREEN_H; y++) {
        const Picture* wooden = (y < FRONT_ROW) ? p : &front;
        f32 edge = box_edge(y);
        s32 times = (y - EDGE_FROM) / EDGE_ROWS;

        // What the filter meets the sides' first column with.
        put(side, -1, y, inside(wooden, side, 0, y));

        for (x = 0; x < SIDE_W; x++) {
            f32 in = -1 - x - edge;
            f32 wood = (in - EDGE_WOOD) / EDGE_FADE;
            Colour gold;
            Colour grain_beside;

            if (in < EDGE_SHADOW) {
                break;
            }
            wood = (wood < 0.0f) ? 0.0f : ((wood > 1.0f) ? 1.0f : wood);
            gold = inside(p, side, times * EDGE_COLUMNS_IN - 1 - x, y - times * EDGE_ROWS);
            // The wood's grain runs across: the picture's own beside it, in a mirror.
            grain_beside = inside(wooden, side, x, y);
            for (i = 0; i < 3; i++) {
                gold.c[i] += (s32)((grain_beside.c[i] - gold.c[i]) * wood);
            }
            put(side, x, y, gold);
        }
    }
}

static void make_music_box(const Picture* p, s32 side) {
    make_floor(p, side);
    meet_floor(p, side);
    make_box(p, side);
}

Gfx* dizzy_dancing_sides(u8* texels, u16* palette) {
    Picture picture = { texels, palette };

    return room_sides(&picture, make_music_box, parquet_falloff, ZOOM);
}

// The box's front (func_8010311C_2707FC_DizzyDancing, us.toml's hooks at its start and its end), in rectangles as wide as
// the screen, which are stretched over a wide window: at 2D Backgrounds' Original, where the scene isn't zoomed, kept at
// the scene's own size.
void dizzy_dancing_front(Gfx** gfx) {
    if (!recomp_bg_zoom_2d()) {
        gEXEnable((*gfx)++);
        gEXSetRectAspect((*gfx)++, G_EX_ASPECT_ADJUST);
    }
}

void dizzy_dancing_front_drawn(Gfx** gfx) {
    if (!recomp_bg_zoom_2d()) {
        gEXSetRectAspect((*gfx)++, G_EX_ASPECT_AUTO);
    }
}

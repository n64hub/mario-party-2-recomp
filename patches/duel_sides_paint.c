#include "duel_sides.h"

// A piece: `width` x `height` of the canvas from (x, y), painted from column to_x on, and count - 1 times more, each
// `step` further along. Places are the map's, its own picture x 0 to 319, which is never painted on; a piece may also be
// taken from what was painted before it. Its first column goes to rows `top` to `top` + `tall`, its last to `top_end` to
// `top_end` + `tall_end`: a wall that comes nearer stands taller. It is blended in over soft_x columns at its sides and
// soft_y rows at its top and bottom, where something is there already. `match`: over how many columns from its side
// nearest the map its colours go from those of the column it meets there to its own, so that no join shows.
typedef struct {
    s16 x, y, width, height;
    s16 to_x, step, count;
    s16 top, tall, top_end, tall_end;
    u8 soft_x, soft_y, match;
} Piece;

// One that stands as tall as it was taken.
#define FLAT(x, y, width, height, to_x, to_y, step, count, soft_x, soft_y, match) \
    { x, y, width, height, to_x, step, count, to_y, height, to_y, height, soft_x, soft_y, match }

// A floor of planks that run to a point on row `level`, from row `top` down: each row goes on as far along as the planks
// are wide there, `left` and `right` at the bottom row, so their lines go on as straight as they are. None where 0.
typedef struct {
    s16 top, level, left, right;
} Planks;

// A planet the map's right edge cuts near its rim, down to row `bottom`: what is missing is the planet itself turned an
// eighth round its middle (x, y), its rim `radius` away from that and its glow gone `glow` past it. None where 0.
typedef struct {
    s16 x, y, radius, glow, bottom;
} Planet;

// A duel's pieces, planks and planet, and how its sides darken: from nothing at the picture's edge to `dark` of 256 left at
// `dark_at` pixels past it and further.
typedef struct {
    s32 overlay;
    const Piece* pieces;
    s32 count;
    s32 dark, dark_at;
    Planks planks;
    Planet planet;
} DuelSides;

#include "duel_sides_pieces.inc"

static const DuelSides* duel_of(s32 overlay) {
    u32 i;

    for (i = 0; i < sizeof(duels) / sizeof(duels[0]); i++) {
        if (duels[i].overlay == overlay) {
            return &duels[i];
        }
    }
    return NULL;
}

s32 duel_sides_overlay(s32 overlay) {
    return duel_of(overlay) != NULL;
}

static s32 channel(u32 pixel, s32 shift) {
    return (pixel >> shift) & 0xFF;
}

static s32 clamp(s32 value, s32 low, s32 high) {
    return (value < low) ? low : (value > high) ? high : value;
}

// How much of 256 a pixel `at` from a piece's end is there, blended in over `soft`.
static s32 soft_at(s32 at, s32 soft) {
    return (at >= soft) ? 256 : ((at + 1) * 256 / (soft + 1));
}

// `over` blended in over `under`, `much` of 256.
static u32 blend(u32 under, u32 over, s32 much) {
    u32 pixel = 0xFF;
    s32 shift;

    for (shift = 8; shift <= 24; shift += 8) {
        pixel |= (u32)((channel(under, shift) * (256 - much) + channel(over, shift) * much) >> 8) << shift;
    }
    return pixel;
}

// The canvas at a column and a row in 256ths, or 0 where nothing is painted.
static u32 pixel_at(u32 (*canvas)[DUEL_CANVAS_W], s32 x, s32 y) {
    s32 row = y >> 8;
    u32 first, second;

    if ((x < -DUEL_SIDE) || (x >= DUEL_MAP_W + DUEL_SIDE)) {
        return 0;
    }
    first = canvas[clamp(row, 0, DUEL_MAP_H - 1)][x + DUEL_SIDE];
    second = canvas[clamp(row + 1, 0, DUEL_MAP_H - 1)][x + DUEL_SIDE];
    return (((y & 0xFF) == 0) || (first == 0) || (second == 0)) ? first : blend(first, second, y & 0xFF);
}

// A piece's row, in 256ths, that is painted at row y of its column i, or -1 where it has none there; how far the row is
// from its nearer end, top or bottom, in *from_end.
static s32 row_at(const Piece* p, s32 i, s32 y, s32* from_end) {
    s32 top = p->top * 256 + (p->top_end - p->top) * 256 * i / p->width;
    s32 tall = (p->tall * 256 + (p->tall_end - p->tall) * 256 * i / p->width) >> 4;
    s32 from_top = (y * 256 - top) >> 4;
    s32 down = from_top * p->height;
    s32 above, below;

    if ((y * 256 < top) || (from_top >= tall)) {
        return -1;
    }
    above = from_top >> 4;
    below = (tall - 16 - from_top) >> 4;
    *from_end = (below < 0) ? 0 : (above < below) ? above : below;
    return p->y * 256 + down / tall * 256 + down % tall * 256 / tall;
}

// How far a piece's colours are from those of the column it meets on the map's side (`there`, its own `own` and its
// `i`), for each row and channel: the row's own, and its light, the mean of the rows around it.
#define LIGHT_ROWS 5
static s16 row_off[DUEL_MAP_H][3];
static s16 light_off[DUEL_MAP_H][3];
static u8 met[DUEL_MAP_H];

// A row's difference, from the two pixels that meet on it.
static void row_meets(s32 y, u32 to, u32 from) {
    s32 c;

    met[y] = (to != 0) && (from != 0);
    for (c = 0; c < 3; c++) {
        row_off[y][c] = met[y] ? (channel(to, 8 + c * 8) - channel(from, 8 + c * 8)) : 0;
    }
}

static void lights_meet(void) {
    s32 y, k, c;

    for (y = 0; y < DUEL_MAP_H; y++) {
        for (c = 0; c < 3; c++) {
            s32 sum = 0;
            s32 rows = 0;

            for (k = clamp(y - LIGHT_ROWS, 0, y); (k <= y + LIGHT_ROWS) && (k < DUEL_MAP_H); k++) {
                if (met[k]) {
                    sum += row_off[k][c];
                    rows++;
                }
            }
            light_off[y][c] = (rows > 0) ? (sum / rows) : 0;
        }
    }
}

static void meet(u32 (*canvas)[DUEL_CANVAS_W], const Piece* p, s32 there, s32 own, s32 i) {
    s32 y, from_end;

    for (y = 0; y < DUEL_MAP_H; y++) {
        s32 row = row_at(p, i, y, &from_end);
        u32 from = (row >= 0) ? pixel_at(canvas, own, row) : 0;

        // Nothing is next to a piece taken from the map's own edge: its end column itself, then.
        if ((row >= 0) && (from == 0)) {
            from = pixel_at(canvas, p->x + i, row);
        }
        row_meets(y, (row >= 0) ? pixel_at(canvas, there, y * 256) : 0, from);
    }
    lights_meet();
}

// Over how many columns a row's own difference from its light goes.
#define MATCH_ROW 6

// A pixel `from_near` columns from where a piece meets the map, its colours brought toward the map's there: the light
// of the rows around it over `match` columns, and the row's own over `match_row`.
static u32 matched(u32 pixel, s32 y, s32 from_near, s32 match, s32 match_row) {
    u32 to = 0xFF;
    s32 c;

    if (from_near >= match) {
        return pixel;
    }
    for (c = 0; c < 3; c++) {
        s32 off = light_off[y][c] * (match - from_near) / match;

        if (from_near < match_row) {
            off += (row_off[y][c] - light_off[y][c]) * (match_row - from_near) / match_row;
        }
        to |= (u32)clamp(channel(pixel, 8 + c * 8) + off, 0, 255) << (8 + c * 8);
    }
    return to;
}

static void paint(u32 (*canvas)[DUEL_CANVAS_W], const Piece* p, s32 reach) {
    s32 n, i, y;

    for (n = 0; n < p->count; n++) {
        s32 to = p->to_x + p->step * n;
        s32 left = to + p->width / 2 < DUEL_MAP_W / 2;
        s32 meets = left ? (to + p->width) : (to - 1);
        // It starts whole where it meets the picture itself.
        s32 soft_near = ((meets >= 0) && (meets < DUEL_MAP_W)) ? 0 : p->soft_x;

        if ((to + p->width <= -reach) || (to >= DUEL_MAP_W + reach)) {
            continue;
        }
        if (p->match > 0) {
            meet(canvas, p, meets, left ? (p->x + p->width) : (p->x - 1), left ? (p->width - 1) : 0);
        }
        for (i = 0; i < p->width; i++) {
            s32 x = to + i;
            s32 from_near = left ? (p->width - 1 - i) : i;
            s32 across = soft_at(from_near, soft_near) * soft_at(p->width - 1 - from_near, p->soft_x) >> 8;

            if ((x < -reach) || (x >= DUEL_MAP_W + reach) || ((x >= 0) && (x < DUEL_MAP_W))) {
                continue;
            }
            for (y = 0; y < DUEL_MAP_H; y++) {
                s32 from_end;
                s32 row = row_at(p, i, y, &from_end);
                u32 over = (row >= 0) ? pixel_at(canvas, p->x + i, row) : 0;
                u32* at = &canvas[y][x + DUEL_SIDE];
                s32 much;

                if (over == 0) {
                    continue;
                }
                over = matched(over, y, from_near, p->match, (p->match < MATCH_ROW) ? p->match : MATCH_ROW);
                much = across * soft_at(from_end, p->soft_y) >> 8;
                *at = ((*at == 0) || (much >= 256)) ? over : blend(*at, over, much);
            }
        }
    }
}

// Over how many columns the planks' light goes from the map's edge to their own. Not row by row: a dark line between two
// planks seldom meets the one before it on the very same row.
#define PLANKS_MATCH 24

// The planks on one side, outward from the map (`way` -1 or 1), so that the second plank's width is taken from the first.
static void lay_planks(u32 (*canvas)[DUEL_CANVAS_W], const Planks* planks, s32 way, s32 reach) {
    s32 apart = (way < 0) ? planks->left : planks->right;
    s32 edge = DUEL_SIDE + ((way < 0) ? 0 : (DUEL_MAP_W - 1));
    s32 x, y;

    for (y = 0; y < DUEL_MAP_H; y++) {
        s32 wide = apart * (y - planks->level) / (DUEL_MAP_H - 1 - planks->level);

        row_meets(y, (y >= planks->top) ? canvas[y][edge] : 0, (y >= planks->top) ? canvas[y][edge - way * wide] : 0);
    }
    lights_meet();
    for (y = planks->top; y < DUEL_MAP_H; y++) {
        s32 wide = apart * (y - planks->level) / (DUEL_MAP_H - 1 - planks->level);

        for (x = 1; x <= reach; x++) {
            canvas[y][edge + way * x] = matched(canvas[y][edge + way * (x - wide)], y, x - 1, PLANKS_MATCH, 0);
        }
    }
}

// Over how many columns the planet's light goes from the map's edge to what is turned there.
#define PLANET_MATCH 16
// How far in and out from the planet's radius its rim goes.
#define RIM 3
// cos 45, of 256.
#define EIGHTH 181

// The canvas where a place on the planet, x and y from its middle, was before it was turned.
static u32 turned(u32 (*canvas)[DUEL_CANVAS_W], const Planet* planet, s32 x, s32 y) {
    s32 from_x = planet->x * 256 + (x + y) * EIGHTH;
    s32 from_y = planet->y * 256 + (y - x) * EIGHTH;

    return blend(pixel_at(canvas, from_x >> 8, from_y), pixel_at(canvas, (from_x >> 8) + 1, from_y), from_x & 0xFF);
}

// What lies `out` from the planet's middle, squared: itself, the glow round it, or neither.
typedef enum { BEYOND, PLANET, GLOW } PlanetPart;

static PlanetPart part_at(const Planet* planet, s32 x, s32 y, s32* out) {
    s32 gone = planet->radius + planet->glow;

    *out = (x - planet->x) * (x - planet->x) + (y - planet->y) * (y - planet->y);
    return ((y >= planet->bottom) || (*out >= gone * gone)) ? BEYOND
           : (*out > planet->radius * planet->radius)       ? GLOW
                                                            : PLANET;
}

// How bright the map's last column is in the rows around each, in 256ths of what is turned there. The planet and its
// glow each by their own, as the one is far brighter than the other, and by a share, so that neither goes black.
static s16 planet_light[DUEL_MAP_H][3];

// The last row above the planet on which that column is its glow.
static s32 light_planet(u32 (*canvas)[DUEL_CANVAS_W], const Planet* planet) {
    s32 y, k, c, out;
    s32 last = 0;

    for (y = 0; y < planet->bottom; y++) {
        PlanetPart part = part_at(planet, DUEL_MAP_W - 1, y, &out);
        s32 there[3] = { 1, 1, 1 };
        s32 own[3] = { 1, 1, 1 };

        if ((part == GLOW) && (y < planet->y)) {
            last = y;
        }
        for (k = clamp(y - LIGHT_ROWS, 0, y); k <= y + LIGHT_ROWS; k++) {
            if ((part != BEYOND) && (part_at(planet, DUEL_MAP_W - 1, k, &out) == part)) {
                u32 from = turned(canvas, planet, DUEL_MAP_W - 1 - planet->x, k - planet->y);

                for (c = 0; c < 3; c++) {
                    there[c] += channel(canvas[k][DUEL_SIDE + DUEL_MAP_W - 1], 8 + c * 8);
                    own[c] += channel(from, 8 + c * 8);
                }
            }
        }
        for (c = 0; c < 3; c++) {
            planet_light[y][c] = clamp(there[c] * 256 / own[c], 0, 512);
        }
    }
    return last;
}

static void round_planet(u32 (*canvas)[DUEL_CANVAS_W], const Planet* planet, s32 reach) {
    s32 fades = (planet->radius + planet->glow / 2) * (planet->radius + planet->glow / 2);
    s32 gone = (planet->radius + planet->glow) * (planet->radius + planet->glow);
    s32 inner = (planet->radius - RIM) * (planet->radius - RIM);
    s32 outer = (planet->radius + RIM) * (planet->radius + RIM);
    s32 last = light_planet(canvas, planet);
    s32 x, y, c, out;

    for (x = DUEL_MAP_W; (x < DUEL_MAP_W + reach) && (x < planet->x + planet->radius + planet->glow); x++) {
        s32 near = clamp(PLANET_MATCH - (x - DUEL_MAP_W), 0, PLANET_MATCH);

        for (y = 0; y < planet->bottom; y++) {
            u32* at = &canvas[y][x + DUEL_SIDE];

            if (part_at(planet, x, y, &out) != BEYOND) {
                // The glow beside the planet goes on from the glow above it, and across the rim one goes into the other.
                const s16* own = planet_light[y];
                const s16* glow = planet_light[(y > last) ? last : y];
                s32 past = clamp((out - inner) * 256 / (outer - inner), 0, 256);
                u32 from = turned(canvas, planet, x - planet->x, y - planet->y);
                u32 over = 0xFF;

                for (c = 0; c < 3; c++) {
                    s32 light = (own[c] * (256 - past) + glow[c] * past) >> 8;

                    light = 256 + (light - 256) * near / PLANET_MATCH;
                    over |= (u32)clamp(channel(from, 8 + c * 8) * light >> 8, 0, 255) << (8 + c * 8);
                }
                *at = blend(*at, over, (out <= fades) ? 256 : ((gone - out) * 256 / (gone - fades)));
            }
        }
    }
}

static void darken(u32 (*canvas)[DUEL_CANVAS_W], s32 dark, s32 dark_at, s32 reach) {
    s32 x, y, shift;

    for (x = 0; x < reach; x++) {
        s32 t = (x + 1 >= dark_at) ? 256 : ((x + 1) * 256 / dark_at);
        // Smoothly in and out: 3t^2 - 2t^3.
        s32 keep = 256 - (((256 - dark) * ((t * t * (768 - 2 * t)) >> 16)) >> 8);

        for (y = 0; y < DUEL_MAP_H; y++) {
            u32* ends[2];
            s32 k;

            ends[0] = &canvas[y][DUEL_SIDE - 1 - x];
            ends[1] = &canvas[y][DUEL_SIDE + DUEL_MAP_W + x];
            for (k = 0; k < 2; k++) {
                u32 pixel = 0xFF;

                for (shift = 8; shift <= 24; shift += 8) {
                    pixel |= (u32)((channel(*ends[k], shift) * keep) >> 8) << shift;
                }
                *ends[k] = pixel;
            }
        }
    }
}

void duel_sides_paint(s32 overlay, u32 (*canvas)[DUEL_CANVAS_W], s32 reach) {
    const DuelSides* duel = duel_of(overlay);
    s32 i, y;

    if (duel == NULL) {
        return;
    }
    for (y = 0; y < DUEL_MAP_H; y++) {
        for (i = 0; i < DUEL_SIDE; i++) {
            canvas[y][i] = 0;
            canvas[y][DUEL_SIDE + DUEL_MAP_W + i] = 0;
        }
    }
    for (i = 0; i < duel->count; i++) {
        paint(canvas, &duel->pieces[i], reach);
    }
    if (duel->planks.left > 0) {
        lay_planks(canvas, &duel->planks, -1, reach);
        lay_planks(canvas, &duel->planks, 1, reach);
    }
    if (duel->planet.radius > 0) {
        round_planet(canvas, &duel->planet, reach);
    }
    if (duel->dark_at > 0) {
        darken(canvas, duel->dark, duel->dark_at, reach);
    }
}

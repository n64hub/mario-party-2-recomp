#include "patches.h"

// Skateboard Scamper's (overlay 0x2F) hall past its two ends and under its front wall.
//
// The hall is one model: the floor the players run on, y 0, between x -299 and 299, from z 9199, the start, to -10200,
// the finish; a wall at each end and one along the far side; and the brick face under the floor's near edge, x 299,
// down to y -796. The camera stands off its near side, at x 245 to 2345 and y 347 to 1055, and looks across it. Past
// its ends and below the brick is the frame's black clear. A 4:3 picture sees that only as a sliver at the start, a 16:9
// one a tenth of its width from READY to two seconds after GO! and a corner at the finish, and a 32:9 one up to a third
// of its width at both ends and the corners under the brick all along the hall.
//
// Here both end walls go on toward the camera, past the hall's near edge: wood panels and wallpaper above the floor's
// height and the near face's brick below it, so that each end is an inside corner; and the brick goes on down. Nothing
// of the scene is past the ends' planes or under the brick, so nothing the game draws is covered. In a window 5 times
// as wide as it is high the ends are seen to x 1902 and the brick to y -1785.
//
// Each piece is drawn by the model's own display list, right after the face it goes on from, with that face's texture
// and state still set, and lit by the same normal, so it goes dark and bright with the hall. The wood panels and the
// finish's wallpaper are clamped to one tile a face, 598 units, so the walls go on a tile at a time; the brick wraps,
// and each piece starts with the coordinates the edge beside it has, so no seam shows.

#define HALL_MODEL_VERTICES 514

#define NEAR_X 299
#define TILE_X 598
#define START_Z 9199
#define FINISH_Z -10200
#define PANEL_TOP 197
#define WALL_TOP 994
#define BRICK_FOOT -796
#define BRICK_DEEP -2400

#define START_WALL(x, y, s, t) { { { x, y, START_Z }, 0, { s, t }, { 0, 0, 0x88, 255 } } }
#define FINISH_WALL(x, y, s, t) { { { x, y, FINISH_Z }, 0, { s, t }, { 0, 0, 0x77, 255 } } }

// One tile of an end wall, its sides at x0 and x1, from y0 up to y1, its corners in the order its game's own face has
// them (the start's faces toward less z, the finish's toward more).
#define START_FACE(x0, x1, y0, y1, s0, s1, t0, t1) \
    START_WALL(x0, y0, s0, t0), START_WALL(x0, y1, s0, t1), START_WALL(x1, y1, s1, t1), START_WALL(x1, y0, s1, t0)
#define FINISH_FACE(x0, x1, y0, y1, s0, s1, t0, t1) \
    FINISH_WALL(x1, y0, s1, t0), FINISH_WALL(x1, y1, s1, t1), FINISH_WALL(x0, y1, s0, t1), FINISH_WALL(x0, y0, s0, t0)

// Three tiles, to x 2093.
#define TILES(FACE, y0, y1, t0, t1) \
    FACE(NEAR_X, NEAR_X + TILE_X, y0, y1, 0, 2048, t0, t1), \
    FACE(NEAR_X + TILE_X, NEAR_X + 2 * TILE_X, y0, y1, 0, 2048, t0, t1), \
    FACE(NEAR_X + 2 * TILE_X, NEAR_X + 3 * TILE_X, y0, y1, 0, 2048, t0, t1)
// The brick under them, its s going on from the near face's edge, s, by ds a tile.
#define BRICKS(FACE, y0, y1, s, ds, t0, t1) \
    FACE(NEAR_X, NEAR_X + TILE_X, y0, y1, s, (s) + (ds), t0, t1), \
    FACE(NEAR_X + TILE_X, NEAR_X + 2 * TILE_X, y0, y1, (s) + (ds), (s) + 2 * (ds), t0, t1), \
    FACE(NEAR_X + 2 * TILE_X, NEAR_X + 3 * TILE_X, y0, y1, (s) + 2 * (ds), (s) + 3 * (ds), t0, t1)

static Vtx start_panels[] = { TILES(START_FACE, 0, PANEL_TOP, 1024, 3) };
static Vtx start_paper[] = { TILES(START_FACE, PANEL_TOP, WALL_TOP, 4070, 0) };
static Vtx finish_panels[] = { TILES(FINISH_FACE, 0, PANEL_TOP, 1024, 3) };
static Vtx finish_paper[] = { TILES(FINISH_FACE, PANEL_TOP, WALL_TOP, 4090, 0) };
static Vtx end_bricks[] = {
    BRICKS(START_FACE, BRICK_FOOT, 0, 4088, 2470, 8163, 28),
    BRICKS(START_FACE, BRICK_DEEP, BRICK_FOOT, 4088, 2470, 24602, 8163),
    BRICKS(FINISH_FACE, BRICK_FOOT, 0, 0, -3028, 8192, 0),
    BRICKS(FINISH_FACE, BRICK_DEEP, BRICK_FOOT, 0, -3028, 24690, 8192),
};

// The near face under its foot, from z0 to z1, with the s the game's face has at its foot there (its t is a multiple
// of the texture's height, 1024, there).
#define DEEP_T 16498
#define BRICK(x, y, z, s, t) { { { x, y, z }, 0, { s, t }, { 0x77, 0, 0, 255 } } }
#define FOOT(z0, s0, z1, s1) \
    BRICK(NEAR_X, BRICK_FOOT, z0, s0, 0), BRICK(NEAR_X, BRICK_FOOT, z1, s1, 0), \
    BRICK(NEAR_X, BRICK_DEEP, z1, s1, DEEP_T), BRICK(NEAR_X, BRICK_DEEP, z0, s0, DEEP_T)
// Under a slot where a block of the floor rises and sinks, its own front at x 300 and its foot down to y -950: behind
// it, and up past the foot of the face beside it.
#define SLOT_X 290
#define SLOT_TOP -780
#define SLOT(z0, z1) \
    BRICK(SLOT_X, SLOT_TOP, z0, 0, 0), BRICK(SLOT_X, SLOT_TOP, z1, ((z1) - (z0)) * 4, 0), \
    BRICK(SLOT_X, BRICK_DEEP, z1, ((z1) - (z0)) * 4, DEEP_T), BRICK(SLOT_X, BRICK_DEEP, z0, 0, DEEP_T)

static Vtx near_foot[] = {
    FOOT(-10200, 0, -9396, 4072), FOOT(-9396, -7, -8899, 2002), FOOT(-8899, -16, -7599, 8150),
    FOOT(-7599, -28, -6496, 4963), SLOT(-6496, -6298), FOOT(-6298, 1758, -5794, 4062), SLOT(-5794, -5597),
    FOOT(-5597, -14, -4896, 4070),

    SLOT(-4896, -4099), FOOT(-4099, -25, -3295, 4295), SLOT(-3295, -3098), FOOT(-3098, 1336, -2594, 4081),
    FOOT(-2594, 0, -2199, 1735), FOOT(-2199, 1735, -1995, 2545), FOOT(-1995, 497, -1593, 2040),
    FOOT(-1593, 0, -1096, 2049),

    FOOT(-1096, 0, -694, 1735), FOOT(-694, 1735, -497, 2545), FOOT(-497, 497, -95, 2040), FOOT(-95, 20, 898, 4071),
    FOOT(898, 0, 1899, 4080), FOOT(1899, -10, 2798, 2744), SLOT(2798, 2996), FOOT(2996, 1166, 3499, 2801),

    SLOT(3499, 3697), FOOT(3697, 1336, 4596, 4073), FOOT(4596, 0, 4998, 1737), FOOT(4998, 1737, 5195, 2547),
    FOOT(5195, 499, 5597, 2040), FOOT(5597, 0, 6598, 3143), SLOT(6598, 6795), FOOT(6795, 1664, 8198, 6105),

    FOOT(8198, 0, 8695, 2005), FOOT(8695, 2006, 9199, 4088),
};

#define FACE_TRIANGLES(v) gsSP2Triangles(v, (v) + 1, (v) + 2, 0, v, (v) + 2, (v) + 3, 0)
#define FACES_4(v) FACE_TRIANGLES(v), FACE_TRIANGLES((v) + 4), FACE_TRIANGLES((v) + 8), FACE_TRIANGLES((v) + 12)
#define FACES_8 FACES_4(0), FACES_4(16)
#define FACES_3 FACE_TRIANGLES(0), FACE_TRIANGLES(4), FACE_TRIANGLES(8)

// A face of the game's, which is the quad of the four vertices loaded before it, then the tiles that go on from it.
#define GAME_FACE gsSP1Quadrangle(0, 1, 2, 3, 0)
#define WALL_LIST(tiles) { GAME_FACE, gsSPVertex(tiles, 12, 0), FACES_3, gsSPEndDisplayList() }

static Gfx start_panels_go_on[] = WALL_LIST(start_panels);
static Gfx start_paper_goes_on[] = WALL_LIST(start_paper);
static Gfx finish_panels_go_on[] = WALL_LIST(finish_panels);
static Gfx finish_paper_goes_on[] = WALL_LIST(finish_paper);

// The brick, after the last faces of the model's last list, which ends as that one does.
static Gfx bricks_go_on[] = {
    gsSPVertex(end_bricks, 32, 0), FACES_8,
    gsSPVertex(&end_bricks[32], 16, 0), FACES_4(0),
    gsSPVertex(near_foot, 32, 0), FACES_8,
    gsSPVertex(&near_foot[32], 32, 0), FACES_8,
    gsSPVertex(&near_foot[64], 32, 0), FACES_8,
    gsSPVertex(&near_foot[96], 32, 0), FACES_8,
    gsSPVertex(&near_foot[128], 8, 0), FACE_TRIANGLES(0), FACE_TRIANGLES(4),
    gsSPSetGeometryMode(G_LIGHTING),
    gsSPEndDisplayList(),
};

// The command of the model's display list `list` that draws the face, and the command before it: the face's vertices
// loaded (the first of them, in the model's segment 1).
typedef struct {
    u8 command;
    u8 vertex;
    Gfx goes_on;
} EndFace;

static const EndFace end_faces[] = {
    { 93, 28, gsSPDisplayList(start_panels_go_on) },
    { 221, 60, gsSPDisplayList(start_paper_goes_on) },
    { 189, 52, gsSPDisplayList(finish_panels_go_on) },
    { 205, 56, gsSPDisplayList(finish_paper_goes_on) },
};
#define END_FACES (s32)(sizeof(end_faces) / sizeof(end_faces[0]))

#define WALLS_LIST 0
#define BRICK_LIST 3
#define BRICK_LIST_LAST 208

static s32 same_command(const Gfx* a, const Gfx* b) {
    return (a->words.w0 == b->words.w0) && (a->words.w1 == b->words.w1);
}

// The model's data as it is queued: its count of vertices at 0x14, the table of its display lists at 0x3C. Whether its
// hall goes on, or ends where the game's does.
void scamper_hall_queued(u8* data, s32 on) {
    static const Gfx game_face = GAME_FACE;
    static const Gfx ends = gsSPSetGeometryMode(G_LIGHTING);
    static const Gfx goes_on = gsSPBranchList(bricks_go_on);
    Gfx** lists;
    Gfx* walls;
    Gfx* last;
    s32 i;

    if ((data == NULL) || (*(u16*)(data + 0x14) != HALL_MODEL_VERTICES)) {
        return;
    }
    lists = *(Gfx***)(data + 0x3C);
    if ((lists == NULL) || (lists[WALLS_LIST] == NULL) || (lists[BRICK_LIST] == NULL)) {
        return;
    }
    walls = lists[WALLS_LIST];
    for (i = 0; i < END_FACES; i++) {
        const EndFace* face = &end_faces[i];
        Gfx* draw = &walls[face->command];

        if ((draw[-1].words.w1 == (0x01000000 + face->vertex * sizeof(Vtx))) &&
            (same_command(draw, &game_face) || same_command(draw, &face->goes_on))) {
            *draw = on ? face->goes_on : game_face;
        }
    }
    last = &lists[BRICK_LIST][BRICK_LIST_LAST];
    if (((last[1].words.w0 >> 24) == (u8)G_ENDDL) && (same_command(last, &ends) || same_command(last, &goes_on))) {
        *last = on ? goes_on : ends;
    }
}

#include "patches.h"

// The platform Toad stands on in Hexagon Heat (overlay 0x2E), on past its right end (n64hub/mario-party-trinity-recomp#1103).
//
// It is a model of its own, standing at 550, 550, -350: a tip cut at its corners, x -84 to -34, and behind it a straight
// part to x 430, its deck y 0 from z -82 to 82 and its side y 0 to -99 at z 82, each one face. It has no face at its
// end, which a 4:3 picture never shows. The camera stands still all through the minigame, and sees the deck's far edge
// to x 520 in a 16:9 window, so that the platform ended in the lava short of the window's side.
//
// Here the deck and the side go on from those two faces, drawn by the model's own display list right after each, with
// the face's texture and state still set. Both textures wrap every 512 units of s: the deck's is one panel, three of
// them on the game's face, and the side's rivets and stripe go on from the s its face ends with. Both keep their
// faces' rate, so the panels and the rivets keep their size, and the light is the one along the edge they go on from.

// The places of its corners and the vertices its faces have of them, at 0x14 and 0x18 of its data.
#define WALKWAY_CORNERS 10
#define WALKWAY_VERTICES 19

// Where the game's faces end, and five of their lengths on, 15 panels: past the x 2370 a window 5 times as wide as it
// is high shows.
#define END_X 430
#define FAR_X (END_X + 5 * 464)
#define DECK_S 1024
#define DECK_FAR_S (DECK_S + 5 * 1536)
#define SIDE_S 4377
#define SIDE_FAR_S (SIDE_S + 5 * 2558)

// The normals of the game's own vertices at x 430: up at the back, out and up at the near edge, out at its foot.
#define BACK(x, s) { { { x, 0, -82 }, 0, { s, 0 }, { 0, 120, 0, 255 } } }
#define NEAR(x, s, t) { { { x, 0, 82 }, 0, { s, t }, { 0, 84, 84, 255 } } }
#define FOOT(x, s) { { { x, -99, 82 }, 0, { s, 512 }, { 0, 0, 120, 255 } } }

// Their corners in the order the game's faces have them.
static Vtx side[] = { NEAR(FAR_X, SIDE_FAR_S, 0), NEAR(END_X, SIDE_S, 0), FOOT(END_X, SIDE_S), FOOT(FAR_X, SIDE_FAR_S) };
static Vtx deck[] = { BACK(FAR_X, DECK_FAR_S), BACK(END_X, DECK_S), NEAR(END_X, DECK_S, 512), NEAR(FAR_X, DECK_FAR_S, 512) };

#define FACE gsSP1Quadrangle(0, 1, 2, 3, 0)
static Gfx side_goes_on[] = { FACE, gsSPVertex(side, 4, 0), FACE, gsSPEndDisplayList() };
static Gfx deck_goes_on[] = { FACE, gsSPVertex(deck, 4, 0), FACE, gsSPEndDisplayList() };

// The commands of the model's display list that draw the two faces, each after the one that loads its vertices (the
// first of them, in the model's segment 1).
#define SIDE_FACE 47
#define SIDE_VERTEX 11
#define DECK_FACE 63
#define DECK_VERTEX 15

static s32 same_command(const Gfx* a, const Gfx* b) {
    return (a->words.w0 == b->words.w0) && (a->words.w1 == b->words.w1);
}

static void face_goes_on(Gfx* draw, u32 vertex, const Gfx* goes_on, s32 on) {
    static const Gfx face = FACE;

    if ((draw[-1].words.w1 == 0x01000000 + vertex * sizeof(Vtx)) &&
        (same_command(draw, &face) || same_command(draw, goes_on))) {
        *draw = on ? *goes_on : face;
    }
}

// The model's data as it is queued, the table of its display lists at 0x3C. Whether its platform goes on, or ends where
// the game's does.
void toad_walkway_queued(u8* data, s32 on) {
    static const Gfx side_on = gsSPDisplayList(side_goes_on);
    static const Gfx deck_on = gsSPDisplayList(deck_goes_on);
    Gfx** lists;

    if ((data == NULL) || (*(u16*)(data + 0x14) != WALKWAY_CORNERS) || (*(u16*)(data + 0x18) != WALKWAY_VERTICES)) {
        return;
    }
    lists = *(Gfx***)(data + 0x3C);
    if ((lists == NULL) || (lists[0] == NULL)) {
        return;
    }
    face_goes_on(&lists[0][SIDE_FACE], SIDE_VERTEX, &side_on, on);
    face_goes_on(&lists[0][DECK_FACE], DECK_VERTEX, &deck_on, on);
}

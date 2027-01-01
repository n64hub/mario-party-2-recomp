#include "patches.h"

// Shock, Drop or Roll's (overlay 0x14) room past its ends (n64hub/mario-party-trinity-recomp#1028).
//
// The room is a floor and the wall at its back, x 1100, both of one riveted metal texture: the floor from x -1100 and
// z -3000 to 3200, the wall as long and 1100 high, in the model's own units (drawn at y -300, z 295). The camera turns
// a hundred degrees around the barrel, from -150 to -50, as the players on it move, and its view passes the room's ends
// in a window wider than 4:3, with the frame's black clear in the corners past them: at 2340x1234 the floor is seen
// from z -3890 to 3785 and x -1221, and in a 32:9 window from z -5592 to 5466 and x -2687. It never sees over the wall.
//
// Here the floor and the wall go on past those ends, drawn by the model's own display list, which ends with their
// texture and its state still set: its last command but one is made a branch to the commands below, which end as it
// did. The texture wraps every 1024 units of s and t, and each strip starts at the coordinates the room's edge has,
// wrapped, and goes on at the rate the cells beside it have, so its plates keep their size and no seam shows. The
// light falls off from the barrel to one colour along each of the room's edges, which the strips have throughout; the
// room's own vertices, and the light on them, stay the game's.

#define ROOM_VERTICES 43
// The longest the room's list is looked through for its end, which is its 58th command.
#define ROOM_LIST 128

// How far the strips reach, past what a window 5 times as wide as it is high shows (z -7243 to 7123, x -4319).
#define NEAR_Z -8000
#define FAR_Z 8200
#define OUT_X -4600

#define FLOOR(x, z, s, t) { { { x, 0, z }, 0, { s, t }, { 59, 75, 88, 255 } } }
#define WALL(y, z, s, t) { { { 1100, y, z }, 0, { s, t }, { 45, 61, 74, 255 } } }

static Vtx room_ends[] = {
    // The floor past z 3200, its edge's vertices where the room's are, and OUT_X.
    FLOOR(1100, 3200, 0, 0), FLOOR(550, 3200, 1280, 0), FLOOR(-550, 3200, 3840, 0), FLOOR(-1100, 3200, 5120, 0),
    FLOOR(OUT_X, 3200, 13265, 0),
    FLOOR(1100, FAR_Z, 0, -9910), FLOOR(550, FAR_Z, 1280, -9910), FLOOR(-550, FAR_Z, 3840, -9910),
    FLOOR(-1100, FAR_Z, 5120, -9910), FLOOR(OUT_X, FAR_Z, 13265, -9910),
    // The floor past z -3000.
    FLOOR(1100, NEAR_Z, 0, 9910), FLOOR(550, NEAR_Z, 1280, 9910), FLOOR(-550, NEAR_Z, 3840, 9910),
    FLOOR(-1100, NEAR_Z, 5120, 9910), FLOOR(OUT_X, NEAR_Z, 13265, 9910),
    FLOOR(1100, -3000, 0, 0), FLOOR(550, -3000, 1280, 0), FLOOR(-550, -3000, 3840, 0), FLOOR(-1100, -3000, 5120, 0),
    FLOOR(OUT_X, -3000, 13265, 0),
    // The floor past x -1100, between them.
    FLOOR(-1100, -3000, 5120, 12288), FLOOR(OUT_X, -3000, 13265, 12288),
    FLOOR(-1100, 3200, 5120, 0), FLOOR(OUT_X, 3200, 13265, 0),
    // The wall past z 3200 and past z -3000, its texture longer on the one side than on the other.
    WALL(1100, FAR_Z, 0, -8904), WALL(1100, 3200, 0, 0), WALL(0, 3200, 3072, 0), WALL(0, FAR_Z, 3072, -8904),
    WALL(1100, -3000, 0, 0), WALL(1100, NEAR_Z, 0, 11171), WALL(0, NEAR_Z, 3072, 11171), WALL(0, -3000, 3072, 0),
};

// Two rows of a floor strip's vertices, the one of less z second, seen from above.
#define STRIP_CELL(far, near) gsSP2Triangles(far, near, near + 1, 0, far, near + 1, far + 1, 0)

static Gfx room_goes_on[] = {
    gsSPVertex(room_ends, 32, 0),
    STRIP_CELL(5, 0), STRIP_CELL(6, 1), STRIP_CELL(7, 2), STRIP_CELL(8, 3),
    STRIP_CELL(15, 10), STRIP_CELL(16, 11), STRIP_CELL(17, 12), STRIP_CELL(18, 13),
    STRIP_CELL(22, 20),
    gsSP2Triangles(24, 25, 26, 0, 24, 26, 27, 0),
    gsSP2Triangles(28, 29, 30, 0, 28, 30, 31, 0),
    gsSPSetGeometryMode(G_LIGHTING),
    gsSPEndDisplayList(),
};

// The model's data as it is queued: its count of vertices at 0x14, the table of its display lists at 0x3C. Whether its
// room goes on, or ends where the game's does.
void shock_room_queued(u8* data, s32 on) {
    static const Gfx ends = gsSPSetGeometryMode(G_LIGHTING);
    static const Gfx goes_on = gsSPBranchList(room_goes_on);
    Gfx** lists;
    Gfx* list;
    s32 i;

    if ((data == NULL) || (*(u16*)(data + 0x14) != ROOM_VERTICES)) {
        return;
    }
    lists = *(Gfx***)(data + 0x3C);
    if ((lists == NULL) || (lists[0] == NULL)) {
        return;
    }
    list = lists[0];
    for (i = 1; i < ROOM_LIST; i++) {
        if ((list[i].words.w0 >> 24) == (u8)G_ENDDL) {
            Gfx* last = &list[i - 1];

            if (((last->words.w0 == ends.words.w0) && (last->words.w1 == ends.words.w1)) ||
                ((last->words.w0 == goes_on.words.w0) && (last->words.w1 == goes_on.words.w1))) {
                *last = on ? goes_on : ends;
            }
            return;
        }
    }
}

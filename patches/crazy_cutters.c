// Crazy Cutters (overlay 0x23) in a window wider than 4:3, laid out as the window's own: each player's quarter of the
// paper widened to half the window's width, the figure to cut out in its middle, plain paper tiled beside it, and the
// barbed wire across the middle lengthened to the window's sides with its end posts out there.
//
// What the game draws, all of it sprites (esp, in its setup func_80102D30_1E2180_CrazyCutters):
// - Under the paper, 80 tiles, 32x32 each, all one picture of dark stone (0x330019 to 0x33001B), 10 columns by 8 rows
//   over 4:3; they show only through what the players cut out. Ids at 0x801095C8, x at 0x80109670, y at 0x801097B0.
// - The paper: one sprite a quarter, each of its own load of the round's picture (0x330003 to 0x330005, by 0x80109918),
//   160x121 CI8, the figure drawn in its middle (columns 41 to 121), plain stone at its sides, and the picture repeats
//   seamlessly across: the quarters abut at x 160. The cutting writes a clear colour into each one's own pixels. Ids
//   at 0x801095B0, centres x at 0x80109070 and y at 0x80109080 (s32 each), 80 and 240 by 60 and 180.
// - The wire: one sprite of a 320x240 CI8 picture (0x330018) at the screen's centre, the vertical bar with its two
//   posts and the horizontal bar with its posts at x 21 to 36 and 282 to 297. Id at 0x80109668.
// Each frame func_801030B4_1E2504_CrazyCutters puts all of them back at those places, down by the shake at
// 0x801099F6 on every other frame while the cutting's state at 0x801099F4 is 1 or 2.
//
// The play: each player's place is a world position (camera 0 straight down, 7000 away, fov 10, so 5.1036 world
// units to a 4:3 pixel) in its quarter: from origin x at 0x80109090 (-690, 140, -690, 140) and z at 0x801090A0, kept
// to 0..550 by 25..490 from it. Where it cuts is that position projected to the screen (func_800207C4, 4:3) less its
// quarter's corner (160 for the right ones, 120 for the lower), in func_8010585C_1E4CAC_CrazyCutters and again in
// func_8010454C_1E399C_CrazyCutters. A model on each quarter's paper stands at world x 0x801094DC (-400, 400, -400,
// 400), and the players' scores at screen x 0x801093F0 (s16 pairs, 56 and 216).
//
// So in a window wider than 4:3 (to 8:3, short_scenes' cap in widescreen.c, as far as DispCheck draws a sprite), with
// the screen spanning x -side to 320 + side, each quarter moves out by d = side / 2: the left ones' paper, its tiles,
// origin, model and score d to the left, the right ones' as far right, and the cut point d the other way
// (widescreen_cutters_cut). Beside each quarter's paper, out to the window's side and in to the middle, a strip of its
// plain stone at its own size: a load of the round's picture of its own, its columns 0 to 33 and 130 to 159 packed into
// a 64x120 picture, which repeats as the paper does (159 beside 0) and is made before the paper, so drawn under it.
// The wire's horizontal bar goes on in copies of a 32-pixel piece of it (columns 43 to 74: bar, one barb, bar), its
// own end posts replaced by that piece, and a post at each new end, on the same 32-pixel steps out to about as far in
// from the window's side as 4:3's is from the screen's; the pieces are pictures of 32x32 packed into a load of the
// wire's own, made after the wire, so drawn over it, the posts last, over the bar under them. The wire itself is a
// picture in front of the 3D at 4:3 (widescreen.c's recomp_hud_front_pictures), not stretched over the window.
//
// And one flaw of the game's put right: a computer player that failed as soon as it began (cutters_cpu_turning).
#include "patches.h"

#define CUTTERS_STATE (*(s32*)0x801099F4)
#define CUTTERS_SHAKE (*(s16*)0x801099F6)
#define CUTTERS_FRAME (*(s32*)0x801099F8)
#define CUTTERS_ROUND (*(s32*)0x80109918)
#define CUTTERS_PAPER_FILES ((s32*)0x8010945C)
#define CUTTERS_PAPER_X ((s32*)0x80109070)
#define CUTTERS_TILE_IDS ((s16*)0x801095C8)
#define CUTTERS_TILE_X ((s32*)0x80109670)
#define CUTTERS_TILE_Y ((s32*)0x801097B0)
#define CUTTERS_TILES 80
#define CUTTERS_ORIGIN_X ((f32*)0x80109090)
#define CUTTERS_MODEL_X ((f32*)0x801094DC)
#define CUTTERS_SCORE_XY ((s16*)0x801093F0)
#define CUTTERS_WIRE (*(s16*)0x80109668)
#define CUTTERS_WIRE_FILE 0x330018
// World units to a 4:3 pixel at the paper: 7000 * tan(5 degrees) * 4/3 / 160.
#define CUTTERS_UNITS 5.1036f
// The widest it is laid out for (widescreen.c's short_scenes).
#define CUTTERS_WIDEST 2.66f

#define STONE_W 64
#define STONE_H 120
#define STONE_LEFT 34
#define STONE_SKIP 96
#define STONE_MAX 16

#define PIECE 32
#define PIECE_TOP 106
#define PIECE_SEGMENT 43
#define PIECE_LEFT_POST 11
#define PIECE_RIGHT_POST 282
#define PIECES_MAX 12

// The game's basic sprites (esp): func_8001AAAC_1B6AC(data, bank, mode), espEntry, makes one of data read by
// func_8001A2F8_1AEF8(file), each such read its own copy of the picture; func_8001A708_1B308 sets its attributes and
// func_8001A91C_1B51C its scale, as the game does. A sprite's slot (0x24 bytes from the pointer at 0x800F93FC) has
// its group at +4, and the group's member (func_80082550_83150) its picture at +0x84: +0 the frames (12 bytes each:
// pixels, width, height, centre x, centre y), +8 the first frame's pixels, +0x14 and +0x16 its width and height.
extern s16 func_8001A2F8_1AEF8(s32 file);
extern s16 func_8001AAAC_1B6AC(s16 data, s16 bank, s16 mode);
extern void func_8001A708_1B308(s16 id, s32 attr);
extern void func_8001A91C_1B51C(s16 id, f32 x, f32 y);
extern void espDispOn(s16 id);
extern void espDispOff(s16 id);
extern void espPosSet(s16 id, s16 x, s16 y);
extern u8* func_80082550_83150(s16 group, s16 member);
extern u32 HuMemHeapAllocPermSizeGet(void);
// frame_facts.c's: the shape the game plays by (the match's in online play, the window's out of one).
f32 play_aspect_ratio(void);

typedef struct {
    u8* pixels;
    u16 width;
    u16 height;
    s16 x;
    s16 y;
} CuttersFrame;

typedef struct {
    s16 id;
    s16 x;
    s16 y;
} CuttersSprite;

// How far each quarter moves out (0 at 4:3), set as the minigame's setup starts.
static s32 cutters_d = 0;
static s32 cutters_side = 0;
static CuttersSprite cutters_stone[STONE_MAX];
static s32 cutters_stones = 0;
static CuttersSprite cutters_pieces[PIECES_MAX];
static s32 cutters_piece_count = 0;

static u8* cutters_picture(s16 id) {
    u8* slot = *(u8**)0x800F93FC + id * 0x24;

    return *(u8**)(func_80082550_83150(*(s16*)(slot + 4), 0) + 0x84);
}

static s16 cutters_sprite(s16 data, s16 x, s16 y) {
    s16 id = func_8001AAAC_1B6AC(data, 0, 1);

    if (id < 0) {
        return id;
    }
    func_8001A708_1B308(id, 0x4008);
    espPosSet(id, x, y);
    espDispOn(id);
    func_8001A91C_1B51C(id, 1.0f, 1.0f);
    return id;
}

// Whether the heap has room for a picture's load of this many bytes and some to spare.
static s32 cutters_room(u32 bytes) {
    return HuMemHeapAllocPermSizeGet() + bytes + 0x10000 < 0x1A0000;
}

// From us.toml's hook in func_80102800_1E1C50_CrazyCutters, the minigame's setup, before it makes the scores: where
// each quarter is, its paper, origin, model and score moved out by d.
void widescreen_cutters_layout(void) {
    f32 aspect = play_aspect_ratio();
    s32 i;

    cutters_stones = 0;
    cutters_piece_count = 0;
    cutters_d = 0;
    cutters_side = 0;
    if (aspect > CUTTERS_WIDEST) {
        aspect = CUTTERS_WIDEST;
    }
    if (aspect > 4.0f / 3.0f + 0.01f) {
        cutters_side = (s32)(120.0f * aspect - 160.0f + 0.5f);
        cutters_d = (cutters_side + 1) / 2;
    }
    for (i = 0; i < 4; i++) {
        s32 out = (i & 1) ? cutters_d : -cutters_d;

        CUTTERS_PAPER_X[i] = ((CUTTERS_PAPER_X[i] < 160) ? 80 : 240) + out;
        CUTTERS_ORIGIN_X[i] = ((i & 1) ? 140.0f : -690.0f) + out * CUTTERS_UNITS;
        CUTTERS_MODEL_X[i] = ((i & 1) ? 400.0f : -400.0f) + out * CUTTERS_UNITS;
        CUTTERS_SCORE_XY[i * 2] = ((CUTTERS_SCORE_XY[i * 2] < 136) ? 56 : 216) + out;
    }
}

// From us.toml's hooks where func_8010585C_1E4CAC_CrazyCutters and func_8010454C_1E399C_CrazyCutters have taken a
// quarter's corner off a projected point (x first, s16): the paper's corner as moved.
void widescreen_cutters_cut(s16* point, s32 quarter) {
    point[0] += (quarter & 1) ? -cutters_d : cutters_d;
}

// The sprite made to reach the stone's picture, put where the first strip goes.
static s16 cutters_first = -1;

static void cutters_stone_at(s16 data, s32 x, s32 y) {
    s16 id;

    if (cutters_stones >= STONE_MAX) {
        return;
    }
    if (cutters_first >= 0) {
        id = cutters_first;
        cutters_first = -1;
        espPosSet(id, x, y);
    } else {
        id = cutters_sprite(data, x, y);
    }
    cutters_stone[cutters_stones].id = id;
    cutters_stone[cutters_stones].x = x;
    cutters_stone[cutters_stones].y = y;
    cutters_stones++;
}

// From us.toml's hook after func_80102D30_1E2180_CrazyCutters lays its tiles, before the paper: the tiles moved out
// under their quarters, and the plain stone beside each quarter's paper.
void widescreen_cutters_paper(void) {
    s32 i, quarter;
    s16 data;
    u8* picture;
    CuttersFrame* frame;
    u8* pixels;

    if (cutters_d == 0) {
        return;
    }
    for (i = 0; i < CUTTERS_TILES; i++) {
        CUTTERS_TILE_X[i] += (CUTTERS_TILE_X[i] < 160) ? -cutters_d : cutters_d;
        espPosSet(CUTTERS_TILE_IDS[i], CUTTERS_TILE_X[i], CUTTERS_TILE_Y[i]);
    }
    if (!cutters_room(160 * 121 + 0x400)) {
        return;
    }
    data = func_8001A2F8_1AEF8(CUTTERS_PAPER_FILES[CUTTERS_ROUND] | 0x330000);
    cutters_first = cutters_sprite(data, 0, 0);
    if (cutters_first < 0) {
        return;
    }
    picture = cutters_picture(cutters_first);
    frame = *(CuttersFrame**)picture;
    pixels = frame->pixels;
    if ((frame->width != 160) || (frame->height < STONE_H)) {
        espDispOff(cutters_first);
        cutters_first = -1;
        return;
    }
    // Columns 0 to 33 and 130 to 159 of each of its first 120 rows (the 121st is a line), packed in place: each
    // pixel moves to one before it, never over one still to move.
    for (i = 0; i < STONE_W * STONE_H; i++) {
        s32 column = i % STONE_W;

        pixels[i] = pixels[(i / STONE_W) * 160 + column + ((column < STONE_LEFT) ? 0 : STONE_SKIP)];
    }
    frame->width = STONE_W;
    frame->height = STONE_H;
    frame->x = STONE_W / 2;
    frame->y = STONE_H / 2;
    if ((*(u16*)(picture + 0x14) == 160) && (*(u16*)(picture + 0x16) == 121)) {
        *(u16*)(picture + 0x14) = STONE_W;
        *(u16*)(picture + 0x16) = STONE_H;
    }
    for (quarter = 0; quarter < 4; quarter++) {
        s32 y = (quarter < 2) ? STONE_H / 2 : 120 + STONE_H / 2;
        s32 left = (quarter & 1) ? 160 + cutters_d : -cutters_d;
        s32 right = left + 160;
        s32 outer = (quarter & 1) ? 320 + cutters_side : -cutters_side;
        s32 step = (quarter & 1) ? 1 : -1;

        // Beside its paper on each side, the window's side or the middle, and where that gap is wider than one
        // strip, another at the gap's far end; the stone repeats as the paper does, so they meet it seamlessly.
        cutters_stone_at(data, left - STONE_W / 2, y);
        cutters_stone_at(data, right + STONE_W / 2, y);
        if (cutters_d > STONE_W) {
            cutters_stone_at(data, outer - step * (STONE_W / 2), y);
            cutters_stone_at(data, 160 + step * (STONE_W / 2), y);
        }
    }
}

// The 32x32 pieces of the wire's horizontal bar, in a load of the wire's picture of their own: its pixels hold them,
// and after them a picture and a frame for each.
#define PIECE_SEGMENT_AT 0
#define PIECE_LEFT_AT 1
#define PIECE_RIGHT_AT 2
#define PIECE_PICTURES (3 * PIECE * PIECE)
#define PIECE_PICTURE_SIZE 0x40
#define PIECE_Y (PIECE_TOP + PIECE / 2)

static void cutters_copy_piece(u8* to, s32 to_stride, const u8* from, s32 column) {
    s32 x, y;

    for (y = 0; y < PIECE; y++) {
        for (x = 0; x < PIECE; x++) {
            to[y * to_stride + x] = from[(PIECE_TOP + y) * 320 + column + x];
        }
    }
}

static void cutters_piece_at(s16 data, u8* picture, s32 left) {
    s16 id;
    u8* slot;

    if (cutters_piece_count >= PIECES_MAX) {
        return;
    }
    id = cutters_sprite(data, left + PIECE / 2, PIECE_Y);
    if (id < 0) {
        return;
    }
    slot = *(u8**)0x800F93FC + id * 0x24;
    *(u8**)(func_80082550_83150(*(s16*)(slot + 4), 0) + 0x84) = picture;
    cutters_pieces[cutters_piece_count].id = id;
    cutters_pieces[cutters_piece_count].x = left + PIECE / 2;
    cutters_pieces[cutters_piece_count].y = PIECE_Y;
    cutters_piece_count++;
}

// From us.toml's hook after func_80102D30_1E2180_CrazyCutters makes the wire: its horizontal bar on to the window's
// sides, its end posts moved out there.
void widescreen_cutters_wire(void) {
    CuttersFrame* frame;
    u8* pixels;
    u8* own;
    s16 data, id;
    u8* pieces;
    u8* pictures[3];
    s32 i, cells, k;

    if ((cutters_side == 0) || (CUTTERS_WIRE < 0)) {
        return;
    }
    frame = *(CuttersFrame**)cutters_picture(CUTTERS_WIRE);
    if ((frame->width != 320) || (frame->height != 240) || !cutters_room(320 * 240 + 0x400)) {
        return;
    }
    // A load of its own first, the posts still on it, its sprite only to reach it.
    data = func_8001A2F8_1AEF8(CUTTERS_WIRE_FILE);
    id = func_8001AAAC_1B6AC(data, 0, 1);
    if (id < 0) {
        return;
    }
    espDispOff(id);
    own = cutters_picture(id);
    pieces = (*(CuttersFrame**)own)->pixels;
    cutters_copy_piece(pieces + PIECE_SEGMENT_AT * PIECE * PIECE, PIECE, pieces, PIECE_SEGMENT);
    cutters_copy_piece(pieces + PIECE_LEFT_AT * PIECE * PIECE, PIECE, pieces, PIECE_LEFT_POST);
    cutters_copy_piece(pieces + PIECE_RIGHT_AT * PIECE * PIECE, PIECE, pieces, PIECE_RIGHT_POST);
    for (i = 0; i < 3; i++) {
        u8* picture = pieces + PIECE_PICTURES + i * PIECE_PICTURE_SIZE;
        CuttersFrame* piece = (CuttersFrame*)(picture + 0x20);

        for (k = 0; k < 0x1C; k++) {
            picture[k] = own[k];
        }
        piece->pixels = pieces + i * PIECE * PIECE;
        piece->width = PIECE;
        piece->height = PIECE;
        piece->x = PIECE / 2;
        piece->y = PIECE / 2;
        *(CuttersFrame**)picture = piece;
        *(u8**)(picture + 8) = piece->pixels;
        *(u16*)(picture + 0x14) = PIECE;
        *(u16*)(picture + 0x16) = PIECE;
        pictures[i] = picture;
    }
    // The wire's own posts become bar.
    pixels = frame->pixels;
    cutters_copy_piece(pixels + PIECE_TOP * 320 + PIECE_LEFT_POST, 320, pixels, PIECE_SEGMENT);
    cutters_copy_piece(pixels + PIECE_TOP * 320 + PIECE_RIGHT_POST, 320, pixels, PIECE_SEGMENT);
    // And a column further at each end, the same as the piece's beside it there: the wire, a picture in front at 4:3's
    // width, and the pieces, sprites, round their edges apart by a window pixel at some widths (a gap on 16:9's left).
    for (i = 0; i < PIECE; i++) {
        u8* row = pixels + (PIECE_TOP + i) * 320;

        row[PIECE_LEFT_POST - 1] = row[PIECE_LEFT_POST + PIECE - 1];
        row[PIECE_RIGHT_POST + PIECE] = row[PIECE_RIGHT_POST];
    }
    // Pieces on 32-pixel steps out from the posts' places, a post at each end about as far in from the window's side
    // as at 4:3 from the screen's, made last to stand over the bar.
    cells = (cutters_side + PIECE / 2) / PIECE;
    for (k = 1; k < cells; k++) {
        cutters_piece_at(data, pictures[PIECE_SEGMENT_AT], PIECE_LEFT_POST - k * PIECE);
        cutters_piece_at(data, pictures[PIECE_SEGMENT_AT], PIECE_RIGHT_POST + k * PIECE);
    }
    cutters_piece_at(data, pictures[PIECE_LEFT_AT], PIECE_LEFT_POST - cells * PIECE);
    cutters_piece_at(data, pictures[PIECE_RIGHT_AT], PIECE_RIGHT_POST + cells * PIECE);
}

// From us.toml's hook where func_801030B4_1E2504_CrazyCutters has put its sprites back for this frame: the stone and
// the wire's pieces with them, down by the shake on the frames it moves them.
void widescreen_cutters_shake(void) {
    s32 shake = (CUTTERS_FRAME & 1) ? CUTTERS_SHAKE : 0;
    s32 i;

    // In any other state the game leaves its own where they are, and so these stay too.
    if ((CUTTERS_STATE != 1) && (CUTTERS_STATE != 2)) {
        return;
    }
    for (i = 0; i < cutters_stones; i++) {
        espPosSet(cutters_stone[i].id, cutters_stone[i].x, cutters_stone[i].y + shake);
    }
    for (i = 0; i < cutters_piece_count; i++) {
        espPosSet(cutters_pieces[i].id, cutters_pieces[i].x, cutters_pieces[i].y + shake);
    }
}

// From widescreen_overlay, as any overlay starts.
void widescreen_cutters_reset(void) {
    cutters_d = 0;
    cutters_side = 0;
    cutters_stones = 0;
    cutters_piece_count = 0;
    cutters_first = -1;
}

// A computer player steers for one point of its route after another, about 0.4 pixels a frame, so on a sharp turn it
// stays on one pixel for five frames or more. The game counts the frames in a row (0x801099D8, a word a player) a cut
// takes nothing new from the paper, but for a place among the player's last ones (func_80104FF4_1E4444_CrazyCutters:
// the last 19 of a computer player, x from +0x38 and y from +0x128 of its state). That check leaves out the newest,
// the place it stands on, so each such frame counts as cutting over its old line. At five of them (three within 5
// pixels of the start), within 20 pixels of the start and before the round's time for finishing (0x801093E4, seconds
// left by the figure), the game fails the player: a computer player whose route's first point, moved at random as each
// round begins, lies at a sharp turn was out within its first second, in a few rounds of a hundred, whoever it was.
//
// From us.toml's hook where the game has asked that check whether to count, with the player's state and the cut's
// point (x first, s16): TRUE for a computer player still on its last place before that time, which then doesn't count,
// as its other last places don't. After that time the count is what finishes a player back at its start, and is left as
// the game has it, as a person's is throughout.
#define CUTTERS_TIME (*(u16*)0x8010957E)
#define CUTTERS_FINISH_TIMES ((s32*)0x801093E4)

s32 cutters_cpu_turning(u8* state, s16* point) {
    s32 player = *(s32*)(state + 0x30);

    return (gPlayers[player].flags & 1) && (CUTTERS_TIME >= CUTTERS_FINISH_TIMES[CUTTERS_ROUND]) &&
        (*(s32*)(state + 0x38) == point[0]) && (*(s32*)(state + 0x128) == point[1]);
}

// The duelists' way in and out of a board's duel (mario-party-trinity-recomp#1026). The game stands the two just past
// the 4:3 picture's sides (x +-400, +-450 or +-500, by the duel) and walks them in to the middle, and the next to walk
// come in, or leave, by the same places. A wider window shows those places, so the duelists popped up standing there.
// Here each such place is as much further out as the picture is wider than 4:3, and the walk from or to it as much
// faster as it is longer, so that it takes the frames it took and the Goomba and his text come when they did.
//
// Five of the duels walk them with func_8005A718_5B318 (a model, a speed, a count of targets and the targets), stepped
// by func_8005A778_5B378 each frame until it is there. Time Bomb (0x46) has a loop of its own, which moves the two and
// the bomb each brings (us.toml's hook before it, duel_bombs_walk).
//
// ONLINE PLAY: where a duelist stands is the game's state, so it goes by the shape the game plays by
// (frame_facts.c's play_aspect_ratio), the match's, never the window's.

#include "patches.h"
#include "duel_sides.h"
#include "game/malloc.h"

#define SHAPE_4X3 (4.0f / 3.0f)
// Past this x a duelist stands outside the 4:3 picture, in any of the duels; the places in it are 300 at the most.
#define OUTSIDE 380.0f
// A walk ends on the frame the target is within a step of it. A little over, so that one which took exactly so many
// steps doesn't take one more for its rounding.
#define STEP_ROOM 1.0005f

// A model, as far as its place.
typedef struct {
    u8 unk_00[0xC];
    Vec place;
} Walker;

// A walk, as func_8005A718_5B318 makes it.
typedef struct {
    /* 0x00 */ Walker* model;
    /* 0x04 */ s16 count;
    /* 0x06 */ s16 at;
    /* 0x08 */ f32 speed;
    /* 0x0C */ Vec* targets;
} Walk;

f32 play_aspect_ratio(void);
s32 widescreen_current_overlay(void);

// One who went out to a place further than the game's: where that is, and where the game has it, for the walk back in.
// Game state (PATCH_STATE): the walk reads its target from here, and the next one starts from it.
typedef struct {
    Walker* model;
    f32 game_x;
    Vec target;
} Left;
PATCH_STATE static Left left_by[2];

static f32 size_of(f32 value) {
    return (value < 0.0f) ? -value : value;
}

static f32 distance(f32 from_x, const Vec* from, const Vec* to) {
    f32 x = to->x - from_x;
    f32 y = to->y - from->y;
    f32 z = to->z - from->z;
    return __builtin_sqrtf(x * x + y * y + z * z);
}

// How much wider than 4:3 the picture is.
static f32 wider(void) {
    f32 times = play_aspect_ratio() / SHAPE_4X3;
    return (times > 1.0f) ? times : 1.0f;
}

static void widen_walk(Walk* walk) {
    f32 times = wider();
    Walker* model = walk->model;
    Vec* target = walk->targets;
    Left* left = &left_by[model->place.x > 0.0f];
    f32 game_x = model->place.x;
    f32 before, after;

    if (times <= 1.0f) {
        return;
    }
    if ((left->model == model) && (size_of(left->target.x - game_x) < 1.0f)) {
        game_x = left->game_x; // out there already
    } else if (size_of(game_x) > OUTSIDE) {
        model->place.x = game_x * times;
    }
    before = distance(game_x, &model->place, target);
    if (left->model == model) {
        left->model = NULL;
    }
    if (size_of(target->x) > OUTSIDE) {
        left = &left_by[target->x > 0.0f];
        left->model = model;
        left->game_x = target->x;
        left->target = *target;
        left->target.x *= times;
        walk->targets = &left->target;
    }
    after = distance(model->place.x, &model->place, walk->targets);
    if ((before > 0.0f) && (after != before)) {
        walk->speed *= after / before * STEP_ROOM;
    }
}

RECOMP_PATCH void* func_8005A718_5B318(Walker* model, f32 speed, s32 count, Vec* targets) {
    Walk* walk = HuMemMemoryAllocPerm(sizeof(Walk));

    walk->model = model;
    walk->count = count;
    walk->at = 0;
    walk->speed = speed;
    walk->targets = targets;
    // @recomp A duelist's from or to a place outside the picture.
    if ((count == 1) && duel_sides_overlay(widescreen_current_overlay())) {
        widen_walk(walk);
    }
    return walk;
}

// Time Bomb's: the two at x -450 and 450, each with its bomb (and the bomb's own timer 20 further out), go 320 in 15
// steps, to -130 and 130. From us.toml's hook in func_80102D0C_2F1C3C_name_46, as the loop starts: all but the last of
// them placed, whose x the hook sets, as it does the step. Returns how many times further out they start.
//
// Once both have pressed, a loop like it takes them out again by the same step until the first bomb is past -450, which
// the hook moves out too, and then the two walk back in without their bombs, with func_8005A718_5B318. So that walk is
// told here where they will stand: 15 steps out.
#define BOMBS_START 450.0f
#define BOMBS_END 130.0f
#define PLAYER_MODEL(p) (*(Walker**)((u8*)gPlayers + (p) * 0x34 + 0x24))

f32 duel_bombs_walk(s32 first, s32 second, Walker** bombs) {
    f32 times = wider();
    f32 out = BOMBS_START * (times - 1.0f);

    PLAYER_MODEL(first)->place.x -= out;
    PLAYER_MODEL(second)->place.x += out;
    bombs[0]->place.x -= out;
    bombs[1]->place.x += out;
    bombs[2]->place.x -= out;
    if (times > 1.0f) {
        f32 gone = BOMBS_END + (BOMBS_START * times - BOMBS_END) * STEP_ROOM;

        left_by[0].model = PLAYER_MODEL(first);
        left_by[0].game_x = -BOMBS_START;
        left_by[0].target.x = -gone;
        left_by[1].model = PLAYER_MODEL(second);
        left_by[1].game_x = BOMBS_START;
        left_by[1].target.x = gone;
    }
    return times;
}

// The same bombs (two, and the two timers) as the duel is set up, long before that walk: all four at x -450, where a
// wider window showed them at its left edge while the Goomba came down.
void duel_bombs_wait(Walker** bombs) {
    f32 times = wider();
    s32 i;

    for (i = 0; i < 4; i++) {
        bombs[i]->place.x *= times;
    }
}

// Psychic Safari's two relics, before they clash: from x -250 and 250 they draw back 30 a frame for 25 frames, to
// -1000 and 1000, just outside the 4:3 picture, wait there for 15, in which they are turned to face each other, and
// charge, 50 a frame for 16, to -200 and 200. A wider window had a strip of each in it as it stopped and turned. From
// us.toml's hooks in func_80102CB4_307054_name_48, where the game compares the first one's x with the place they draw
// back to: gives that place, as much further out as the picture is wider, and sets the steps (back, then in, one for
// each), so that both ways take the frames they took and the two meet where they met.
#define RELICS_START 250.0f
#define RELICS_OUT 1000.0f
#define RELICS_MEET 200.0f

f32 duel_relics_out(f32* steps) {
    f32 times = wider();
    f32 out = RELICS_OUT * times;

    if (times > 1.0f) {
        f32 back = (out - RELICS_START) / 25.0f * STEP_ROOM;
        f32 in = (out - RELICS_MEET) / 16.0f;

        steps[0] = -back;
        steps[1] = back;
        steps[2] = in;
        steps[3] = -in;
    }
    return -out;
}

// Quick Draw Corks' tumbleweed, which comes by every 210 frames: from x 700 on one side, 13 a frame, to 300 past the
// middle on the other, where it stops and stays. 300 is just outside the 4:3 picture there, and inside a wider one. It
// goes on to as much further out as the picture is wider, and comes from no nearer than that. The widest, 32:9, takes
// it 124 frames. From us.toml's hook in func_80104DF4_2AAF94_DesertDuel, as it sets out.
typedef struct {
    u8 unk_00[0xC];
    f32 end;
    f32 speed;
} Tumbleweed;

void duel_weed_rolls(Tumbleweed* weed, u8* object) {
    f32 end = weed->end * wider();
    f32* x = (f32*)(object + 0x18);

    weed->end = end;
    if (size_of(*x) < size_of(end)) {
        *x = -end;
    }
}

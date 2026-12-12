// What a picture wider than 4:3 needs besides RT64's Aspect Ratio Expand, which widens the 3D: a camera's view drawn to
// the window's edges, its 3D moving with the board under it. The engine's patches/camera_view.c says how; here are
// Mario Party 2's two functions that start a camera's view, src/20C70.c's func_800204C0_210C0 (its viewport and
// projection) and func_8002064C_2124C (its scissor). A board pans its 3D by moving its camera's viewport
// (src/51630.c's func_80053230_53E30, which sets camera 0's with CameraViewportSet and the background's scroll with
// func_80050E84_51A84).
//
// A camera keeps its scissor as four floats, which the game writes in 10.2 fixed point, and camera_view.c takes whole
// pixels. A camera whose scissor's sides are whole pixels, the whole screen's or the border's, is widened, its top and
// bottom to the pixel at or above the game's where they have a part of one. So is a view inside a scene's margin
// (margin_view): Shell Shocked's four quarters, which the game draws inside a margin of 24 pixels at the screen's
// sides, black under a TV's overscan, and which a wide window drew inside a margin as much wider, reach the window's
// sides, the 3D seeing further to each side, the lines between them and above and below them the game's, and so does
// the winner's view as it grows over the others at the end and once it fills the margin, and so do the two halves of
// Filet Relay and Dungeon Dash, side by side, each from the window's side to its centre, and so do the two views of
// Torpedo Targets, Bobsled Run and Sky Pilots, one over the other (stacked_view), each from side to side and from the
// line between them to the window's top or bottom. Any other keeps the game's
// scissor as it writes it, and, but for a cut of nearly the whole screen's width (OVERSCAN), starts a pass of RT64's
// own (new_pass). RT64 widens a 3D view with the window only where it spans the width of all that the pass it is drawn
// in draws, and the frame's first pass holds the clear of the whole screen to the background's colour
// (func_800295D4_2A1D4, after the depth buffer's): the first camera's first models, drawn in it, were fitted to 4:3
// under a scissor widened with the rest. Shell Shocked's top-left quarter, the first of its four cameras, drew its
// floor and sky three quarters as wide as the quarter, at its right side, with black at its left where the fence, drawn
// in a later pass, went on across. The other quarters, and the first one's later models, were each in a pass of their
// own already. A scene drawn at 4:3 (board_back.c) starts none, so its 3D stays inside 4:3, and nor does overlay 0x48's
// camera, 8 pixels inside the screen at each side, which camera_view.c keeps at 4:3. A view of a scene drawn at 4:3
// whose side is cut exactly OVERSCAN in from the screen's, where the game cuts its cameras' outer sides (x 8, 312), is
// drawn to the screen's side instead, as camera_view.c draws a camera cut OVERSCAN in all round in a 4:3 scene: what a
// TV hid there, a wide window shows beside 4:3's edge, and the 3D ended 8 pixels short of it, dark strips beside it.
// Dungeon Dash's right half starts its pass with no triangle of no area under the whole screen's scissor
// (camera_view.c's split_whole; camera_view_split_right_bare, set in widescreen_overlay): with one, RT64 textured the
// half's Thwomps with what the frame drew before them, hollow blocks in stone, fire and pink specks.
//
// Some of what the game draws in 2D, its sprites (SprDisp), it draws only where DispCheck finds them on the screen: a
// corner of the sprite's quad (SprDispCheck's, in screen pixels) inside 320x240, or an edge across it. DispCheck here
// keeps a sprite whose quad's bounds reach a screen half as wide again at each side (x from -160 to 480: a picture up
// to 8:3, wider than 21:9), and on the right as far again as the engine's src/hud.cpp moves one right at the most (to
// 800): by as far as the window reaches past 4:3 and its REACH_SPARE (64) more, up to its REACH_MOST (320) (us.toml's
// SprDisp hook, for PutSprite, which cuts a texture rectangle off at x 0). To 640 only, at 8:3 a sprite moved 224
// whose left edge was past x 416 was dropped (Crazy Cutters' right post of its wire, at 442); a sprite past 4:3's
// sides is drawn only where the window is wider than 4:3. A board's
// ground is no sprite but its background's tiles (background.c). Crazy Cutters' paper and wire are sprites, laid out
// to the window past 4:3's sides (crazy_cutters.c).

#include "patches.h"

void widescreen_cutters_reset(void);
#include "rt64_extended_gbi.h"
#include "../lib/mario-party-engine/patches/camera_view.h"
#include "../lib/mario-party-engine/patches/board_back.h"

#define SCREEN_WIDTH 320
// A scissor at least this close to both of the screen's sides, in pixels: a cut of the whole screen, not one view of
// several.
#define OVERSCAN 8
#define SCREEN_HEIGHT 240
#define WIDE_LEFT -160.0f
#define WIDE_RIGHT 800.0f
// The depth buffer, where the game points the RDP's depth image every time it sets it (func_800295D4_2A1D4).
#define DEPTH_IMAGE 0x003D0800
// The frames in flight, each with its own viewport and matrices in a camera.
#define FRAMES 4

typedef struct {
    Mtx projection;
    Mtx modelview;
} CameraMatrices;

// A camera (src/20C70.c's, 0x2B8 bytes): what func_800204C0_210C0 and func_8002064C_2124C read.
typedef struct {
    /* 0x000 */ u16 persp_norm; // guPerspective's, from func_800203DC_20FDC
    /* 0x002 */ u8 unk_002[0x30 - 0x02];
    /* 0x030 */ f32 viewport_scale[3]; // CameraViewportSet's, in quarter pixels
    /* 0x03C */ f32 viewport_trans[3];
    /* 0x048 */ u8 unk_048[0x58 - 0x48];
    /* 0x058 */ Vp viewports[FRAMES]; // the frame's (D_800FFFD6_100BD6) as func_800204C0_210C0 writes it
    /* 0x098 */ f32 scissor[4];       // CameraScissorSet's: left, top, right, bottom
    /* 0x0A8 */ u8 unk_0A8[0xB8 - 0xA8];
    /* 0x0B8 */ CameraMatrices matrices[FRAMES];
} Camera;

_Static_assert(__builtin_offsetof(Camera, viewports) == 0x58, "Camera's viewports");
_Static_assert(__builtin_offsetof(Camera, scissor) == 0x98, "Camera's scissor");
_Static_assert(sizeof(Camera) == 0x2B8, "Camera's size");

extern Camera* D_800C9B80_CA780;

// How much wider than the game draws it the scene playing draws its 3D, about the screen's middle (widescreen_overlay):
// Deep Sea Salvage's (overlay 0x3C) rocks, at both sides of its sea, are 3D that ends about 2 pixels short of 4:3's
// edges, where a TV's overscan hid it, and the 2D sea behind them showed in strips 3 to 6 of a 1280x720 window's
// pixels wide beside them, down the whole height of the rocks. 2% wider reaches 4:3's edges with a pixel to spare,
// and what goes past them is under the black at its sides; the sea's 3D and the subs in it are drawn as much wider.
#define DEEP_SEA_WIDER 1.02f
static f32 scene_wider = 1.0f;

// Looney Lumberjacks (overlay 0x35): its river bank, a sprite of the screen's size (file 0x450009,
// func_80104A40_2699F0_LooneyLumberjacks) the players' 3D and their logs stand on, has a tree at its left edge and
// the cabin at its right, and nothing past them; stretched, it slid out from under the players, and its sides don't
// go on from each other. At 2D Backgrounds' Zoom to Fill the bank and the 3D are zoomed together about the screen's
// centre until they reach the window's sides (widescreen_lumberjacks_bank and the camera's viewport), the top and
// bottom cut, up to 2:1, where the players' feet still show at the bottom; past it the window is black beside it. At
// Original it is drawn at 4:3, as overlays_4x3's are.
#define LUMBERJACKS_WIDEST 2.0f
static s32 scene_zoomed = FALSE;

f32 mp_aspect_ratio(void);
void recomp_hud_sprite_zoom(void* sprite, f32 zoom);
// The sprite groups' addresses, by group: a group's sprites' addresses from 0xC.
extern u8* D_800FA1B0_FADB0[];

// How much the zoomed scene is zoomed: as much as the window is wider than 4:3, up to LUMBERJACKS_WIDEST.
static f32 scene_zoom(void) {
    f32 widest = mp_aspect_ratio();

    if (!scene_zoomed) {
        return 1.0f;
    }
    if (widest > LUMBERJACKS_WIDEST) {
        widest = LUMBERJACKS_WIDEST;
    }
    return (widest > 4.0f / 3.0f) ? widest / (4.0f / 3.0f) : 1.0f;
}

// The bank, from us.toml's hook at the start of the function that runs its object each frame
// (func_80104B5C_269B0C_LooneyLumberjacks), its sprite group at 0x4C of the object: its sprite zoomed as the 3D is
// (lib/mario-party-engine's recomp_hud_sprite_zoom), on top of the scale the game zooms it out from as the minigame
// opens, which the camera follows.
void widescreen_lumberjacks_bank(u8* object) {
    u8* group = D_800FA1B0_FADB0[object[0x4C]];

    if (scene_zoomed && (group != NULL)) {
        recomp_hud_sprite_zoom(((void**)(group + 0xC))[0], scene_zoom());
    }
}

void mp_model_camera(s32 camera, Mtx* view, Mtx* projection);
// Whether the minigame draws pictures as wide as the screen in front of its 3D (lib/mario-party-engine's src/hud.cpp):
// held to 4:3 with their edges carried to the window's, not stretched across it.
void recomp_hud_front_pictures(s32 on);
// src/game/config.cpp's: 1 when 2D Backgrounds is Zoom to Fill, whose zoomed map makes a board's results (0x70) wide.
s32 recomp_bg_zoom_2d(void);
// The frame being built, of FRAMES.
extern s16 D_800FFFD6_100BD6;

// A scissor's edge as the game writes it, in 10.2 fixed point.
static s32 fixed(f32 edge) {
    return (s32)(edge * 4.0f) & 0xFFF;
}

static s32 widened(Camera* camera) {
    s32 left = fixed(camera->scissor[0]);
    s32 right = fixed(camera->scissor[2]);

    return !((left | right) & 3) && camera_view_widened(left >> 2, right >> 2);
}

// The margin a scene draws all its views inside, in pixels at each side of the screen, black where a TV's overscan hid
// it (widescreen_overlay): Shell Shocked's (overlay 0x22), 24, its four quarters x 24 to 159 and 161 to 296, and the
// winner's view, grown over the others as it ends, to 26 or 24 to 296. 0 in any other scene.
#define SHELL_SHOCKED_MARGIN 24
static s32 scene_margin = 0;
// Whether the scene splits the screen at its middle into views side by side (widescreen_overlay): two, each a team's,
// its cameras' scissors x 0 to 160 and 160 to 320, Filet Relay's (overlay 0x16) and Dungeon Dash's (0x1F), or four
// quarters of 160x120, each a player's, Face Lift's (0x21) and Tipsy Tourney's (0x2C). What the game draws over the
// line between them, Filet Relay's meter column, Dungeon Dash's chain, Face Lift's pipes and Tipsy Tourney's line of
// stars, stays in the middle. Dungeon Dash's right view draws no triangle of no area in its pass (the engine's
// camera_view_split_right_bare): with one, its Thwomps were hollow blocks with a round hole through each, textured in
// turn with stone, fire and dark specks of pink, only the left view's whole.
static s32 scene_split = FALSE;
// Whether those views' outer edges are cut OVERSCAN in from the screen's, each on a viewport centred in the quarter of
// the screen (widescreen_overlay): Tipsy Tourney's four quarters (overlay 0x2C), x 8 to 160 and 160 to 312, y 8 to 120
// and 120 to 232. A wide window has those edges at its own sides, top and bottom, the starry picture behind them out to
// there too; at 4:3 the sides are the screen's, and the top and bottom the game's.
static s32 scene_split_cut = FALSE;
// Whether the scene splits the screen into two views one over the other, each a team's (widescreen_overlay): Torpedo
// Targets' (overlay 0x3A), its cameras' scissors x 8 to 312, y 8 to 119 and 121 to 232, each on a viewport of the whole
// screen's size moved up or down by 60 pixels, and Bobsled Run's (0x19), x 8 to 312, y 8 to 112 and 128 to 232, its
// race's progress bar drawn over the band between them, inside 4:3. A TV's overscan hid the 8 pixels at the screen's
// sides, top and bottom, and a window showed them as black round the views; at a wide window Bobsled Run's bottom view
// was widened nearly to the window's edges and its top one not, its walls ending at 4:3 over the frame's clear. And Sky
// Pilots' (0x1C), x 0 to 320, y 0 to 115 and 124 to 232, its strip of clouds between them: its bottom view stopped 8
// pixels short of the screen's bottom, where a TV's overscan hid the frame's clear, a white band under it at the
// window's bottom edge.
static s32 scene_stacked = FALSE;

// A view of a scene split one over the other (scene_stacked), its scissor in whole pixels: its sides, OVERSCAN in from
// the screen's or at them, at the screen's, and its outer edge, OVERSCAN in from the screen's top or bottom, at that, so
// that it is widened as a camera of the whole screen is (camera_view.c), its 3D seeing further to each side and up or
// down to the window's edge, its viewport already reaching past them. The line between the views, Torpedo Targets'
// y 119 to 121, Bobsled Run's 112 to 128 and Sky Pilots' 115 to 124, is the game's.
static s32 stacked_view(Camera* camera, s32* left, s32* top, s32* right, s32* bottom) {
    s32 game_left = fixed(camera->scissor[0]);
    s32 game_right = fixed(camera->scissor[2]);

    if (!scene_stacked || !(((game_left == OVERSCAN * 4) && (game_right == (SCREEN_WIDTH - OVERSCAN) * 4)) ||
                            ((game_left == 0) && (game_right == SCREEN_WIDTH * 4)))) {
        return FALSE;
    }
    *left = 0;
    *right = SCREEN_WIDTH;
    *top = fixed(camera->scissor[1]) >> 2;
    *bottom = (fixed(camera->scissor[3]) + 3) >> 2;
    if (*top == OVERSCAN) {
        *top = 0;
    }
    if (*bottom == SCREEN_HEIGHT - OVERSCAN) {
        *bottom = SCREEN_HEIGHT;
    }
    return TRUE;
}

// A camera's left and right edges in whole pixels, in a scene with a margin: stretched from the screen's middle so
// that the margin's edges are the screen's sides, which a wide window draws at its own (camera_view_split_scissor). A quarter's
// outer edge goes to the side, its edge 1 pixel from the middle stays there (159 is 158.8), so the line between the
// quarters is the game's, and the winner's view grows to the window's sides through every step, its left edge 2 pixels
// inside where the game draws it at 26. A camera of the whole screen (widened) is widened before this is asked. A
// picture no wider than 4:3 (Original, or the window's own shape) keeps the game's margin, as a TV showed it.
// A half or a quarter of a scene split at its middle (scene_split) is the same with no margin: its edges the game's,
// its outer one at the screen's side and so at the window's, its inner one at the screen's middle and so at the
// window's centre, each as wide as half the window, its 3D centred in it and seeing further to each side.
f32 mp_aspect_ratio(void);
static s32 margin_view(Camera* camera, s32* left, s32* right) {
    f32 stretch, edges[2];
    s32 i;

    if (((scene_margin == 0) && !scene_split) || board_back_4x3() || (mp_aspect_ratio() <= 4.0f / 3.0f + 0.01f)) {
        return FALSE;
    }
    if (scene_split) {
        *left = fixed(camera->scissor[0]);
        *right = fixed(camera->scissor[2]);
        if (scene_split_cut && (*left == OVERSCAN * 4)) {
            *left = 0;
        }
        if (scene_split_cut && (*right == (SCREEN_WIDTH - OVERSCAN) * 4)) {
            *right = SCREEN_WIDTH * 4;
        }
        if (((*left | *right) & 3) || !camera_view_split(*left >> 2, *right >> 2)) {
            return FALSE;
        }
        *left >>= 2;
        *right >>= 2;
        return TRUE;
    }
    stretch = (f32)(SCREEN_WIDTH / 2) / (SCREEN_WIDTH / 2 - scene_margin);
    edges[0] = fixed(camera->scissor[0]) / 4.0f;
    edges[1] = fixed(camera->scissor[2]) / 4.0f;
    for (i = 0; i < 2; i++) {
        edges[i] = SCREEN_WIDTH / 2 + (edges[i] - SCREEN_WIDTH / 2) * stretch;
        edges[i] = (edges[i] < 0.0f) ? 0.0f : (edges[i] > SCREEN_WIDTH) ? SCREEN_WIDTH : edges[i];
    }
    *left = (s32)(edges[0] + 0.5f);
    *right = (s32)(edges[1] + 0.5f);
    return *left < *right;
}

// Dungeon Dash's haze: each half of the screen has a sprite over it (func_801077C8_1C3348_DungeonDash), a 32x32 frame
// scaled 5 by 7.5 to the half's 160x240 at x 0 or 160, drawn at alpha 0x20, which greys the dungeon's dark to 32 and
// lightens its floor by as much. Where a half reaches the window's side (margin_view), its 3D past 4:3 had none and was
// darker, with a straight edge down it at 4:3's. From us.toml's hook at the start of the function that runs the haze's
// object every frame (func_801078BC_1C343C_DungeonDash), the half's sprite reaches the window's side with it, its inner
// edge still at the screen's middle, and goes back to the game's place and size where the half does.
#define HAZE_FRAME 32.0f
extern void SprPosSet(s16 group, s16 index, s16 x, s16 y);
extern void SprScaleSet(s16 group, s16 index, f32 x, f32 y);

void widescreen_dash_haze(u8* object) {
    s32 side = object[0x4D];
    s16 sprite = ((s16*)0x8010B2B2)[side];
    s32 out = 0;

    if (scene_split && !board_back_4x3() && (mp_aspect_ratio() > 4.0f / 3.0f + 0.01f)) {
        out = (s32)(SCREEN_HEIGHT / 2 * mp_aspect_ratio() - SCREEN_WIDTH / 2 + 0.999f);
    }
    SprPosSet(sprite, 0, (side == 0) ? -out : SCREEN_WIDTH / 2, 0);
    SprScaleSet(sprite, 0, (SCREEN_WIDTH / 2 + out) / HAZE_FRAME, SCREEN_HEIGHT / HAZE_FRAME);
}

// Face Lift's backdrop (overlay 0x21): func_801059EC_1D2D4C_FaceLift draws a 160x120 picture of bricks four times, a
// copy behind each quarter (scene_split) with a light in its middle behind that player's face, as rectangles straight
// into the frame's display list (its next command at 0x800FDBCC), after its own modes and a scissor of the screen. It
// ended at 4:3's edges, beside the quarters drawn out to the window's sides. us.toml's hooks mark where its rectangles
// start (widescreen_face_lift_start, once the scissor is set) and, at its end, have the engine draw each half of them
// moved out with its quarters, so each light stays behind its face, and the rest of the window filled with the wall's
// unlit bricks (camera_view_split_picture, lib/mario-party-engine/patches/camera_view.h): they repeat every 40 pixels,
// and the 72 around the line between two of the pictures have no light on them. The halves meet at the window's
// centre, under the pipe the game draws down the middle.
#define FACE_LIFT_GFX (*(Gfx**)0x800FDBCC)
#define FACE_LIFT_BRICKS 40
static Gfx* face_lift_start;
// The pipes' model (widescreen_face_lift_pipes, below), -1 before the minigame has loaded it.
static s16 face_lift_pipes_model = -1;
static void face_lift_pipes_place(void);

void widescreen_face_lift_start(void) {
    face_lift_start = FACE_LIFT_GFX;
}

void widescreen_face_lift_backdrop(void) {
    face_lift_pipes_place();
    if (face_lift_start != NULL) {
        camera_view_split_picture(&FACE_LIFT_GFX, face_lift_start, FACE_LIFT_BRICKS);
    }
    face_lift_start = NULL;
}

// A minigame's backdrop of the screen's size carried on past 4:3's sides, where its art goes on from one side to the
// other: drawn again beside itself, under a scissor of what the window shows there, after the game's own, which stays
// as it is. The two here draw theirs as rectangles straight into the frame's display list, as Face Lift does: us.toml's
// hooks mark where its rectangles start (widescreen_picture_start) and, after the last, copy them to lists of their own
// and call those once a piece.
#define PICTURE_GFX (*(Gfx**)0x800FDBCC)
#define PICTURE_COMMANDS 640
// The middle of a piece is at most this many pieces out on each side: past a window of 6:1.
#define PICTURE_PIECES 5
#define GFX_TEXRECT 0xE4
#define GFX_RDPHALF_1 0xE1
#define GFX_RDPHALF_2 0xF1
static Gfx* picture_start;
static Gfx picture_lists[FRAMES][2][PICTURE_COMMANDS + 1];

void widescreen_picture_start(void) {
    picture_start = PICTURE_GFX;
}

// The picture's commands in lists of their own for this frame, the game's and, where mirrored isn't NULL, those with
// each rectangle turned about the screen's middle, its texture run backwards: FALSE where there is nothing to carry
// on, in a window no wider than 4:3 or at 4:3's width.
static s32 picture_copied(Gfx** plain, Gfx** mirrored) {
    Gfx* start = picture_start;
    s32 count = PICTURE_GFX - start;
    s32 frame = D_800FFFD6_100BD6 & (FRAMES - 1);
    s32 i;

    picture_start = NULL;
    if ((start == NULL) || (count <= 0) || (count > PICTURE_COMMANDS) || board_back_4x3() ||
        (mp_aspect_ratio() <= 4.0f / 3.0f + 0.01f)) {
        return FALSE;
    }
    *plain = picture_lists[frame][0];
    for (i = 0; i < count; i++) {
        (*plain)[i] = start[i];
    }
    gSPEndDisplayList(&(*plain)[count]);
    if (mirrored == NULL) {
        return TRUE;
    }
    *mirrored = picture_lists[frame][1];
    for (i = 0; i < count; i++) {
        Gfx* to = &(*mirrored)[i];
        u32 corner, place, coords, steps;
        s32 left, right, s, step;

        *to = start[i];
        if (((start[i].words.w0 >> 24) != GFX_TEXRECT) || (i + 2 >= count) ||
            ((start[i + 1].words.w0 >> 24) != GFX_RDPHALF_1) || ((start[i + 2].words.w0 >> 24) != GFX_RDPHALF_2)) {
            continue;
        }
        // A rectangle that stops a pixel short of the screen's right, as Rainbow Run's strips do (x 0 to 319), left a
        // line of black at 4:3's right side, its column 319 and the turned copy's first beside it: carried to the
        // side, in the game's own and the copies.
        if (((start[i].words.w0 >> 12) & 0xFFF) == (SCREEN_WIDTH - 1) * 4) {
            start[i].words.w0 = (start[i].words.w0 & 0xFF000FFF) | ((u32)(SCREEN_WIDTH * 4) << 12);
            (*plain)[i].words.w0 = start[i].words.w0;
            to->words.w0 = start[i].words.w0;
        }
        corner = start[i].words.w0;
        place = start[i].words.w1;
        coords = start[i + 1].words.w1;
        steps = start[i + 2].words.w1;
        // Its sides in quarter pixels, cut at the screen's right, and its texture's step, negative, from the s its last
        // pixel column samples: the turned copy's first column shows that texel again, as in a mirror. Any s further
        // out reaches past the picture's last texel, which the game's filter blends with the next one, its first (the
        // tile wraps): the copy's first column was mostly the picture's left edge, a line at 4:3's right side. It
        // showed where that side falls in the middle of a pixel, at the console's resolution in a wide window.
        left = (place >> 12) & 0xFFF;
        right = (corner >> 12) & 0xFFF;
        right = (right > SCREEN_WIDTH * 4) ? SCREEN_WIDTH * 4 : right;
        left = (left > right) ? right : left;
        step = (s16)(steps >> 16);
        s = (s16)(coords >> 16) + ((right - left > 4) ? ((step * (right - left - 4)) >> 7) : 0);
        to[0].words.w0 = (corner & 0xFF000FFF) | ((u32)(SCREEN_WIDTH * 4 - left) << 12);
        to[0].words.w1 = (place & 0xFF000FFF) | ((u32)(SCREEN_WIDTH * 4 - right) << 12);
        to[1].words.w0 = start[i + 1].words.w0;
        to[1].words.w1 = ((u32)s << 16) | (coords & 0xFFFF);
        to[2].words.w0 = start[i + 2].words.w0;
        to[2].words.w1 = ((u32)-step << 16) | (steps & 0xFFFF);
        i += 2;
    }
    gSPEndDisplayList(&(*mirrored)[count]);
    return TRUE;
}

// A list of the picture's with its middle at middle, seen from from to to, all in pixels from the window's centre. Its
// scissor and rectangles have no origin, placed from 4:3's left edge, past it where negative: RT64 puts those aligned to
// an origin on the grid of the console's pixels from the window's left edge, which 4:3's edge is off at 16:9, so a piece
// beside it was a pixel off it, with a line of the window's black between them.
static void picture_piece(Gfx* list, s32 middle, s32 from, s32 to) {
    Gfx** gfx = &PICTURE_GFX;
    s32 offset = middle * 4;

    gEXSetScissor((*gfx)++, G_SC_NON_INTERLACE, G_EX_ORIGIN_NONE, G_EX_ORIGIN_NONE, from + SCREEN_WIDTH / 2, 0,
                  to + SCREEN_WIDTH / 2, SCREEN_HEIGHT);
    gEXSetRectAlign((*gfx)++, G_EX_ORIGIN_NONE, G_EX_ORIGIN_NONE, offset, 0, offset, 0);
    gSPDisplayList((*gfx)++, list);
}

static void picture_pieces_begin(void) {
    Gfx** gfx = &PICTURE_GFX;

    gEXEnable((*gfx)++);
    gEXPushScissor((*gfx)++);
}

static void picture_pieces_end(void) {
    Gfx** gfx = &PICTURE_GFX;

    gEXSetRectAlign((*gfx)++, G_EX_ORIGIN_NONE, G_EX_ORIGIN_NONE, 0, 0, 0, 0);
    gEXPopScissor((*gfx)++);
}

// How many pieces of a width it takes past 4:3's side to reach the window's.
static s32 picture_pieces(s32 width) {
    s32 past = (s32)(SCREEN_HEIGHT / 2 * mp_aspect_ratio() + 0.999f) - SCREEN_WIDTH / 2;
    s32 pieces = (past + width - 1) / width;

    return (pieces > PICTURE_PIECES) ? PICTURE_PIECES : pieces;
}

// Tipsy Tourney's stars (overlay 0x2C, func_801047F0_225D20_TipsyTourney), a 160x160 picture the game itself repeats
// over the screen, two across: their right edge meets their left, so the screen of them is drawn again beside itself.
static void tipsy_line_place(void);

void widescreen_tipsy_stars(void) {
    Gfx* plain;
    s32 i, pieces;

    tipsy_line_place();
    if (!picture_copied(&plain, NULL)) {
        return;
    }
    pieces = picture_pieces(SCREEN_WIDTH);
    picture_pieces_begin();
    for (i = 1; i <= pieces; i++) {
        picture_piece(plain, -i * SCREEN_WIDTH, -i * SCREEN_WIDTH - SCREEN_WIDTH / 2,
                      -i * SCREEN_WIDTH + SCREEN_WIDTH / 2);
        picture_piece(plain, i * SCREEN_WIDTH, i * SCREEN_WIDTH - SCREEN_WIDTH / 2,
                      i * SCREEN_WIDTH + SCREEN_WIDTH / 2);
    }
    picture_pieces_end();
}

// Move to the Music's night sky (overlay 0x11, func_8010A730_15DBC0_MoveToTheMusic), a picture of the screen's size,
// the moon at its middle and towers and stars beside it. Its sides don't meet each other, so past 4:3 it is turned back
// at each side, as in a mirror, and again every SKY_BAND pixels out: only the outer parts of the picture, short of the
// moon (x 108 to 212), so a window of any width shows one moon.
#define SKY_BAND 100

// The picture turned back at 4:3's sides, as in a mirror, and again every band pixels out, band no wider than it.
static void picture_mirrored(s32 band) {
    Gfx* plain;
    Gfx* mirrored;
    s32 i, pieces;

    if (!picture_copied(&plain, &mirrored)) {
        return;
    }
    pieces = picture_pieces(band);
    picture_pieces_begin();
    for (i = 0; i < pieces; i++) {
        // On the right: the first from 160 to 160 + band, the picture's own right part turned about 160; the next the
        // part itself, from 160 - band, moved out to where the first ends; and so on.
        Gfx* list = (i & 1) ? plain : mirrored;
        s32 middle = (i & 1) ? (i + 1) * band : SCREEN_WIDTH + i * band;
        s32 from = SCREEN_WIDTH / 2 + i * band;

        picture_piece(list, -middle, -from - band, -from);
        picture_piece(list, middle, from, from + band);
    }
    picture_pieces_end();
}

void widescreen_music_sky(void) {
    picture_mirrored(SKY_BAND);
}

// Rainbow Run's sky (overlay 0x0F, func_80102F3C_1448CC_RainbowRun), the clouds and the land far under them, a
// picture of the screen's size the game scrolls down in strips (src/game/rainbow_run_sky.cpp), stopped at 4:3's sides
// with black past them. Its sides don't meet each other and nothing in it stands out, so past 4:3 the whole picture is
// turned back at each side, as in a mirror, and again at each of its sides further out.
void widescreen_rainbow_sky(void) {
    picture_mirrored(SCREEN_WIDTH);
}

RECOMP_PATCH void func_800204C0_210C0(s16 index, Gfx** gfx) {
    Camera* camera = &D_800C9B80_CA780[index];
    CameraMatrices* matrices = &camera->matrices[D_800FFFD6_100BD6];
    Vp* viewport = &camera->viewports[D_800FFFD6_100BD6];
    s32 left, right, view, stacked[4];
    f32 zoom = scene_zoom();

    // @recomp The scene's 3D as much wider as it is drawn (scene_wider), and zoomed as it is (scene_zoom) about the
    // screen's middle, as the bank is: its viewport's middle too, which Looney Lumberjacks' winners' close-up moves
    // onto them (x 277, y 65 for two at the left), so the window shows what the game shows at 4:3 and no more.
    viewport->vp.vscale[0] = (s16)(camera->viewport_scale[0] * scene_wider * zoom);
    viewport->vp.vscale[1] = (s16)(camera->viewport_scale[1] * zoom);
    viewport->vp.vscale[2] = (s16)camera->viewport_scale[2];
    viewport->vp.vtrans[0] = (s16)(SCREEN_WIDTH * 2 + (camera->viewport_trans[0] - SCREEN_WIDTH * 2) * zoom);
    viewport->vp.vtrans[1] = (s16)(SCREEN_HEIGHT * 2 + (camera->viewport_trans[1] - SCREEN_HEIGHT * 2) * zoom);
    viewport->vp.vtrans[2] = (s16)camera->viewport_trans[2];

    // @recomp A widened camera's viewport in the middle, what it was moved by in its projection. A view inside a
    // scene's margin (margin_view) on the engine's split screen's viewport from the window's centre, its middle first
    // moved as far as the middle of the piece the engine widens is from the game's, so that its 3D stays centred in it:
    // Shell Shocked's top-left quarter, x 24 to 159 about its viewport's middle at 92, as the piece from 0 to 159,
    // about 80. One of a scene split at its middle has its viewport's middle in the piece's already. A view of two one over the other (stacked_view) is widened as the whole screen's: its viewport is the
    // whole screen's size already.
    view = widened(camera) || stacked_view(camera, &stacked[0], &stacked[1], &stacked[2], &stacked[3]);
    if (!view && margin_view(camera, &left, &right)) {
        if (!scene_split) {
            viewport->vp.vtrans[0] +=
                (s16)(2 * (left + right) - (fixed(camera->scissor[0]) + fixed(camera->scissor[2])) / 2);
        }
        view = CAMERA_VIEW_SPLIT;
    }
    camera_view_projection(gfx, index, viewport, camera->persp_norm, &matrices->projection, view);
    gSPMatrix((*gfx)++, (u32)&matrices->modelview + 0x80000000, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    // @recomp A cut of the camera to another shot, its models not interpolated across it.
    mp_model_camera(index, &matrices->modelview, &matrices->projection);
}

// The pass RT64 draws in ended, and a new one started at the next thing drawn: RT64 starts one where the depth image
// changes, as it does where the game clears the depth buffer. The depth image, set away and back, is the same.
static void new_pass(Gfx** gfx) {
    gDPPipeSync((*gfx)++);
    gDPSetDepthImage((*gfx)++, 0);
    gDPSetDepthImage((*gfx)++, DEPTH_IMAGE);
}

RECOMP_PATCH void func_8002064C_2124C(s16 index, Gfx** gfx) {
    Camera* camera = &D_800C9B80_CA780[index];
    s32 left = fixed(camera->scissor[0]);
    s32 top = fixed(camera->scissor[1]);
    s32 right = fixed(camera->scissor[2]);
    s32 bottom = fixed(camera->scissor[3]);
    s32 margin_left, margin_right, stacked[4];

    // @recomp A view of two one over the other to the window's sides, and its outer edge to the window's top or bottom.
    if (stacked_view(camera, &stacked[0], &stacked[1], &stacked[2], &stacked[3])) {
        camera_view_scissor(gfx, stacked[0], stacked[1], stacked[2], stacked[3]);
        return;
    }
    // @recomp The whole screen, or the border, to the window's edges.
    if (widened(camera)) {
        camera_view_scissor(gfx, left >> 2, top >> 2, right >> 2, bottom >> 2);
        return;
    }
    // @recomp A view inside a scene's margin to the window's sides, its edge at the screen's middle where the game has
    // it, cut as the engine cuts a piece of a split screen: in a pass of its own, its edges origins; one from 0 to 320
    // (the winner's view grown to the margin) as the whole screen.
    if (margin_view(camera, &margin_left, &margin_right)) {
        // A quarter cut OVERSCAN in from the screen's top or bottom (scene_split_cut), to it.
        if (scene_split_cut && (top == OVERSCAN * 4)) {
            top = 0;
        }
        if (scene_split_cut && (bottom == (SCREEN_HEIGHT - OVERSCAN) * 4)) {
            bottom = SCREEN_HEIGHT * 4;
        }
        camera_view_split_scissor(gfx, margin_left, top >> 2, margin_right, bottom >> 2);
        return;
    }

    // @recomp A view of a scene drawn at 4:3, at each side cut exactly OVERSCAN in from the screen's, to the screen's,
    // and so a quarter of scene_split_cut's in a window no wider than 4:3.
    if (board_back_4x3() || scene_split_cut) {
        if (left == OVERSCAN * 4) {
            left = 0;
        }
        if (right == (SCREEN_WIDTH - OVERSCAN) * 4) {
            right = SCREEN_WIDTH * 4;
        }
    }
    // @recomp Its 3D widened as its own, not fitted to 4:3 with what the frame drew before it.
    if (!board_back_4x3() && (left > OVERSCAN * 4 || right < (SCREEN_WIDTH - OVERSCAN) * 4)) {
        new_pass(gfx);
    }
    gDPSetScissorFrac((*gfx)++, G_SC_NON_INTERLACE, left, top, right, bottom);
}

// A sprite's projected quad, its corners in screen pixels: on the screen (1) or not (0), against the wide screen above.
RECOMP_PATCH s32 DispCheck(Vec2f* corners) {
    f32 left = corners[0].unk_00;
    f32 right = left;
    f32 top = corners[0].unk_04;
    f32 bottom = top;
    s32 i;

    for (i = 1; i < 4; i++) {
        f32 x = corners[i].unk_00;
        f32 y = corners[i].unk_04;
        if (x < left) left = x;
        if (x > right) right = x;
        if (y < top) top = y;
        if (y > bottom) bottom = y;
    }
    return (left < WIDE_RIGHT) && (right >= WIDE_LEFT) && (top < SCREEN_HEIGHT) && (bottom >= 0.0f);
}

// The scenes the game draws at 4:3 whatever the window's width, by their overlay (OvlLoad, overlays.c, calls
// widescreen_overlay as each loads): the engine keeps black at the window's sides while one plays (board_back.h's
// board_back_scene_widest, at 4:3), its src/wipe.cpp drawing it over whatever the scene's 3D reaches past 4:3 at the end of each
// frame (us.toml's hook at func_800286FC_292FC's gDPFullSync), and the camera's view and the HUD stay inside 4:3.
// - 0x03, Coffin Congestion: the stone room, its round towers, the barred arch and the two lamps on its back wall, is a
//   2D picture of the screen's size, and the lamps' flickering glow three 3D quads in front of them. Stretched over a
//   wide window, the glow stayed where the lamps are at 4:3, toward the arch, the lamps out past it.
// - 0x04, Hammer Slammer (the decomp's; the space tower the players hit to launch their rockets): its space, planets and
//   a comet, is the engine's tile background (map 0x3D), one picture of the screen's size that shakes as the tower is
//   hit, and the tower, rockets and seesaw are 3D in front of it. Nothing in it repeats to carry it on with, and a
//   copy past 4:3 would show its planets twice.
// - 0x05, Give Me a Brake (Western Land's item minigame): its desert, the cacti and fence with it, is a picture of the
//   screen's size, and the frame's white clear showed past it. Its sides don't go on from each other, and the cacti and
//   fence stand on it at their places: carried past 4:3, it would take art the game doesn't have.
// - 0x06, the item minigame of block stacks in a ring, knocked down with a mallet (the decomp's MalletGoRound; Hammer
//   Slammer by its players' name): the ruins around the ring end at 4:3's edges, and Baby Bowser, who leaps off their
//   top left corner as an item is won, stood on in the black past it. Nothing in them repeats to carry them on with: it
//   would take art the game doesn't have.
// - 0x09, Bumper Balloon Cars: its arena, the sand and the fence and stands around it, is a 2D picture of the screen's
//   size, and the cars that drive on the sand are 3D, kept to it as it is at 4:3. Stretched over a wide window, the
//   sand went on far past where the cars turn back.
// - 0x0A, Rakin' 'Em In: the ground around the 3D table, the dark pit it stands in and four empty stumps, is a 2D
//   picture of the screen's size, the stumps behind the players' at 4:3. Stretched over a wide window, the pit was
//   nearly three times the table's width and the empty stumps stood out at the window's sides.
// - 0x17, Archerival: the counter, the bushes and the brick wall the targets stand behind are a 2D picture of the
//   screen's size. Stretched over a wide window, only the wall's middle was drawn, blank grey boxes beside it, and the
//   targets bunched over the middle. Its sides don't go on from each other, and the targets are placed on its wall:
//   carried past 4:3, it would take art the game doesn't have.
// - 0x1B, Balloon Burst: each team's platform and its gauges are in a 2D picture of the screen's size, and the
//   players stand on it in 3D. Stretched over a wide window, the platforms moved out from under the players.
// - 0x18, Toad Bandstand: a stage of the screen's size, and past 4:3 the leaves around Toad, seen close as he conducts.
// - 0x1D, Speed Hockey: the rink, its walls and the sockets of each team's score lights along the top wall are a 2D
//   picture of the screen's size, and a team's lit lights are sprites drawn on it apart. Stretched over a wide window,
//   the lit lights stayed at 4:3's places, over the inner sockets' edges, and the outer sockets stood empty.
// - 0x20, Magnet Carta: the coin room, the star floor the carts drive on and each team's scoreboard are a 2D picture of
//   the screen's size, and a board's score is drawn on it apart. Stretched over a wide window, the boards stood empty
//   at the window's sides, their scores still at 4:3's edges, and the floor went on past where the carts turn back.
// - 0x24, Toad in the Box: a stage of the screen's size, and its curtains and floor past it.
// - 0x38, Quicksand Cache: the rock ring around the sand is built about as wide as 4:3, its corners short of it.
// - 0x39, Bowser's Big Blast: the room's side walls end at 4:3's edges.
// - 0x3C, Deep Sea Salvage: the sky, the sea and the reef far off are a 2D picture of the screen's size, and the sea
//   the players swim in, tinted, and its rocks are 3D that ends at 4:3's edges. Stretched over a wide window, the
//   picture's sea went on past them beside the water's tinted box. The rocks end 2 pixels short of 4:3's edges too,
//   and its 3D is drawn 2% wider to reach them (scene_wider).
// - 0x70, a board's results after each minigame: the board dimmed behind the table is a map of the screen's size
//   (func_801042D8_410738_Results), which the engine judges 4:3 by its edges each frame; it is 4:3 by its overlay too,
//   so nothing the HUD aligns to the window's edges is drawn over the black at its sides in any frame. At 2D Backgrounds'
//   Zoom to Fill the map is zoomed to the window's sides (background.c's zoom_to_fill), and the overlay is wide.
// - 0x57, the boot's logos (Nintendo 64, Nintendo, Hudson): each a 2D picture of the screen's size on black, which a
//   wide window stretched to its width.
static const u8 overlays_4x3[] = { 0x03, 0x04, 0x05, 0x06, 0x09, 0x0A, 0x17, 0x18, 0x1B, 0x1D,
                                   0x20, 0x24, 0x38, 0x39, 0x3C, 0x57, 0x70 };

// The minigames whose 3D ends short of a wide window's edges, and the widest each is drawn, its width over its height:
// where its stage ends at its narrowest across the minigame's play, at a 32:9 window. The engine draws one to the
// window's edges up to that width and black past it (board_back_scene_widest), the camera's view stopping there, so a
// window no wider shows it as before, and a wider one shows black bars rather than the frame's clear around the stage.
// - 0x01, Bowser Slots: the hall's side walls and their pillars (file 0x110008), 1.45; a room's walls, which a stretch
//   would widen with the slot machine's pillars before them.
// - 0x02, Roll Out the Barrels: the side walls' outer edges, 2.1, past them the clear's teal.
// - 0x1E, Cake Factory: its conveyor belts' far ends, 1.95; its wall goes on past them (widescreen_cake_wall).
// - 0x14, Shock, Drop or Roll: the room's corners as the camera turns, 2.35.
// - 0x23, Crazy Cutters: its paper and wire, sprites laid out to the window (crazy_cutters.c), as far as DispCheck
//   draws a sprite, 2.66.
// - 0x25, Mecha-Marathon: the grass field's edges, 2.05 (past its far edge, in the top left, the clear is the far
//   grass's colour, widescreen_mecha_marathon_clear).
// - 0x29, Totem Pole Pound: the canyon's rock walls, 1.8 (the right one's top, the left one's foot), widened past it as
//   it plays (widescreen_totem_canyon).
// - 0x2F, Skateboard Scamper: the start room's end wall, 1.8; the hall the players run fills a 32:9 window.
// - 0x31, Shy Guy Says: its near clouds, a flat picture widened to the window's edges up to 2.0, as far as they are
//   stretched (widescreen_shy_guy_clouds).
// - 0x32, Sneak 'n' Snore: the outer wall's bottom edge, 1.45, past it the clear's grey.
// - 0x3A, Torpedo Targets: the cave wall's ends behind the targets, 1.8, as a submarine near one turns the view to it.
// - 0x3B, Destruction Duet: the cave's arch, 1.5.
typedef struct {
    u8 overlay;
    f32 widest;
} ShortScene;

// The minigames that draw pictures as wide as the screen in front of their widened 3D (recomp_hud_front_pictures):
// - 0x15, Lights Out, its room's front railing and dark lower corners, a sprite, and in its dark the black around the
//   players' lights (func_8010335C_170CEC_LightsOut, hooked in us.toml). Stretched across a 16:9 window the railing was
//   wider than the room's 3D, a grey copy of it at 4:3's width showing through below it, and the dark stopped at 4:3's
//   edges.
// - 0x23, Crazy Cutters, its barbed wire, a picture of the screen's size; stretched, its barbs and posts were wider
//   than they are; at its own width its bar goes on in pieces to the window's sides (crazy_cutters.c).
static s32 front_pictures(s32 overlay) {
    return (overlay == 0x15) || (overlay == 0x23);
}

static const ShortScene short_scenes[] = {
    { 0x01, 1.45f }, { 0x02, 2.1f }, { 0x14, 2.35f }, { 0x1E, 1.95f }, { 0x23, 2.66f }, { 0x25, 2.05f },
    { 0x29, 1.8f },  { 0x2F, 1.8f }, { 0x31, 2.0f },  { 0x32, 1.45f }, { 0x3A, 1.8f },  { 0x3B, 1.5f },
};

// The overlay last loaded, which background.c's zoom_to_fill reads.
static s32 current_overlay = -1;

s32 widescreen_current_overlay(void) {
    return current_overlay;
}

static void tipsy_line_reset(void);
static void tile_rope_reset(void);
static void cake_leaving_reset(void);
void widescreen_honeycomb_line(void);

void widescreen_overlay(s32 overlay) {
    f32 widest = 0.0f;
    u32 i;

    current_overlay = overlay;
    widescreen_cutters_reset();
    face_lift_pipes_model = -1;
    picture_start = NULL;
    tipsy_line_reset();
    tile_rope_reset();
    cake_leaving_reset();
    if (overlay == 0x2D) {
        widescreen_honeycomb_line();
    }

    for (i = 0; i < sizeof(overlays_4x3); i++) {
        if ((overlays_4x3[i] == overlay) && !((overlay == 0x70) && recomp_bg_zoom_2d())) {
            widest = 4.0f / 3.0f;
        }
    }
    scene_zoomed = (overlay == 0x35) && recomp_bg_zoom_2d();
    if (overlay == 0x35) {
        widest = scene_zoomed ? LUMBERJACKS_WIDEST : 4.0f / 3.0f;
    }
    recomp_hud_sprite_zoom(NULL, 0.0f);
    for (i = 0; i < sizeof(short_scenes) / sizeof(short_scenes[0]); i++) {
        if (short_scenes[i].overlay == overlay) {
            widest = short_scenes[i].widest;
        }
    }
    board_back_scene_widest(widest);
    scene_wider = (overlay == 0x3C) ? DEEP_SEA_WIDER : 1.0f;
    scene_margin = (overlay == 0x22) ? SHELL_SHOCKED_MARGIN : 0;
    scene_split = (overlay == 0x16) || (overlay == 0x1F) || (overlay == 0x21) || (overlay == 0x2C);
    camera_view_split_right_bare(overlay == 0x1F);
    scene_split_cut = (overlay == 0x2C);
    scene_stacked = (overlay == 0x19) || (overlay == 0x1C) || (overlay == 0x3A);
    recomp_hud_front_pictures(front_pictures(overlay));
}

// The seas of short_scenes that are widened in x so that they reach a wide window's edges (lib/mario-party-engine's
// board_back_stage_widened, which moves the scene's widest out with them): a sea with nothing standing at its edges,
// which reads the same wider. A room's walls, a stage built for 4:3 and a painted backdrop keep their cap, but for the
// opening's theater (widescreen_theater_stage), whose curtains end in a plain colour and hide what is widened.

// The model instances (0xC0 bytes each), their place at 0x1C, their turn at 0x28 and their scale at 0x34, which the object manager copies an object's onto only for
// its first model, and the model's data at 0x64.
typedef struct {
    u8 unk_00[0x1C];
    Vec trans;
    Vec rot;
    Vec scale;
    u8 unk_40[0x64 - 0x40];
    u8* data;
    u8 unk_68[0xC0 - 0x68];
} ModelInstance;
extern ModelInstance* D_800FC834_FD434;

// Bumper Balls' lava (file 0x3A000C), the stage's second model, under the arena and as wide as its far edge at 1.65:
// us.toml's hook calls this each frame from the stage's frame function, which scrolls the lava's textures and never
// writes its scale. The lava is the first of the minigame's three arenas, which the game picks by a byte at
// 0x800FA656 as it starts (func_80102800_2111A0_BumperBalls); the other two keep the cap: the snowy peak's mountains
// are a backdrop, and the island's sea is a part inside one of its models that the game finds by name and rewrites
// each frame, not a model of its own to scale.
void widescreen_bumper_lava(omObjData* stage) {
    D_800FC834_FD434[stage->model[1]].scale.x = board_back_stage_widened(1.65f);
}

// Totem Pole Pound's canyon (overlay 0x29, file 0x390001), the stage's second model, its ground and the tan rock walls
// at its sides (func_80105558_20F4A8_TotemPolePound makes it, after the sky's picture, file 0x390000): the walls end at
// 1.8, the right one's top and the left one's foot, and a window wider than that showed the sky's picture past them.
// The poles and the players are objects of their own and keep their size and places; the walls move out with the
// canyon, a little wider. us.toml's hook calls this each frame as the stage's frame function starts
// (func_80105368_20F2B8_TotemPolePound), which never writes its scale.
void widescreen_totem_canyon(omObjData* stage) {
    D_800FC834_FD434[stage->model[1]].scale.x = board_back_stage_widened(1.8f);
}

// Lava Tile Isle's lava (overlay 0x08), the same file (0x3A000C) as Bumper Balls', the stage's first model, its rocks
// the seven after it (func_80103300_114780_LavaTileIsle makes them): seen from above at a slant, the lava's sides run
// from the screen's top about at 4:3's edges out to its sides lower down, and its narrowest across the screen, along
// the top, is 1.3. A 16:9 window showed black in the corners past its sides, top left and top right. us.toml's hook
// calls this each frame from the stage's frame function (func_801036B4_114B34_LavaTileIsle), which scrolls the lava's
// textures; neither it nor the code that makes the stage writes the stage's scale. Being the first model, the lava takes
// the object's scale, which the object manager copies onto it each frame (a write to the model's own is overwritten),
// so the object's is widened. The lava is widened only in a window wider than 4:3, so 4:3 shows it as the game draws it,
// and the rocks keep their size and places.
void widescreen_lava_tile_lava(omObjData* stage) {
    stage->scale.x = (mp_aspect_ratio() <= 4.0f / 3.0f + 0.01f) ? 1.0f : board_back_stage_widened(1.3f);
}

// Hexagon Heat's lava (overlay 0x2E, file 0x3E0000), the stage's first model, the hexagons in it objects of their own:
// its far edge is as wide as 1.35 at its narrowest, and past it a window showed black corners beside the lava's near
// part. us.toml's hook calls this each frame as func_80104384_22FCF4_HexagonHeat starts, which both of the stage's
// frame functions (the opening's and the play's) call with the stage's object to scroll the lava's textures, and
// nothing writes the stage's scale. As Lava Tile Isle's, it takes the object's scale.
void widescreen_hexagon_lava(omObjData* stage) {
    stage->scale.x = (mp_aspect_ratio() <= 4.0f / 3.0f + 0.01f) ? 1.0f : board_back_stage_widened(1.35f);
}

// Bob-omb Barrage's field (overlay 0x12, file 0x220000), the first of the stage's 32 models
// (func_801036F0_161A10_BobOmbBarrage makes them; the pond is the third, its texture scrolled by the stage's frame
// function): seen from above at a slant, its sides run from its far edge, 1.53 wide at the screen's top, out to the
// screen's sides lower down, and a wider window showed black in the top corners past them. Its ground is a mottled
// pixel texture that reads the same wider, and the pond, the rocks, the grass and the players are models and objects of
// their own that keep their size and places. As Lava Tile Isle's lava, it takes the object's scale, so the object's is
// widened, in a window wider than 4:3 only. us.toml's hook calls this each frame as the stage's frame function starts
// (func_80103D58_162078_BobOmbBarrage), with the stage's object in a0; nothing writes the stage's scale.
void widescreen_bomb_field(omObjData* stage) {
    stage->scale.x = (mp_aspect_ratio() <= 4.0f / 3.0f + 0.01f) ? 1.0f : board_back_stage_widened(1.53f);
}

// Bombs Away's sea (overlay 0x2B, file 0x3B0005), a model of no object's (func_80102800_218BF0_BombsAway makes it and
// keeps its number at 0x8010DB24): its far corners, where it meets the horizon, end at 1.85, and a wider window showed
// black past them beside the sky's picture. Its water reads the same wider, and the island, the ship and the players are
// models of their own. Its own scale is widened, which nothing writes after the game makes it; from widescreen_blooper,
// each frame.
#define BOMBS_SEA_MODEL 0x8010DB24

static void bombs_away_sea(void) {
    s16 model = *(s16*)BOMBS_SEA_MODEL;

    if (model >= 0) {
        D_800FC834_FD434[model].scale.x =
            (mp_aspect_ratio() <= 4.0f / 3.0f + 0.01f) ? 1.0f : board_back_stage_widened(1.85f);
    }
}

// Day at the Races' lawn (overlay 0x0B, file 0x1B0000), the first of the 30 objects its stage is made of
// (func_80103368_126B48_DayAtTheRaces, from a table at 0x8010A060; the objects at the pointer at 0x8010AC10), a striped
// field under the track, 2300 by 1150 at the object's scale, -524 to 1800 along the track and -721 to 424 across it. A
// wide window showed the frame's clear past its edges: past the far side in the top right of the opening's view and
// behind the start, the top left, as the race starts (where 4:3 shows a sliver of it too). The lawn can't be widened by
// its scale: its start's and goal's star emblems are in it, and its stripes, and both came out visibly wider. So its
// outermost vertices, of the cells along its four edges, are moved out 6000 (1500 at its scale), their texture
// coordinates on at their cells' rate, its texture repeated across what it gains: the stripes go on as they are, the
// emblems and the cells inside keep theirs, and its edges are out of sight in a window as wide as 32:9 as the race is
// seen. Its 115 vertices are in the model's data, the pointer at 0x40 of what the model instance's at 0x64 points to,
// their count at 0x14; the moves are made only where those are as the game loads them, and undone in a window no
// wider than 4:3, which shows the lawn as the game draws it. us.toml's hook calls this each frame from the frame
// function of the stage's fourth object (func_80102850_126030_DayAtTheRaces), which runs for as long as it plays.
typedef struct {
    s16 ob[3];
    u16 flag;
    s16 tc[2];
    u8 cn[4];
} ModelVtx;

typedef struct {
    u8 index;
    s16 game[4];  // x, z, s, t as the game loads them
    s16 wide[4];  // and moved out
} LawnEdge;

#define LAWN_VERTICES 115

static const LawnEdge lawn_edges[] = {
    { 0, { 6097, 1696, 292, 28 }, { 6097, 7696, 292, -6765 } },
    { 1, { 7200, 1696, 2060, 28 }, { 13200, 7696, 11677, -6765 } },
    { 2, { 7200, -999, 2060, 3079 }, { 13200, -999, 11677, 3079 } },
    { 4, { -1048, -2884, 1156, 1024 }, { -1048, -8884, 1156, 3704 } },
    { 5, { -2097, -2884, 0, 1024 }, { -8097, -8884, -6612, 3704 } },
    { 6, { -2097, -999, 0, 182 }, { -8097, -999, -6612, 182 } },
    { 9, { -2097, -999, -33, 3069 }, { -8097, -999, -9047, 3069 } },
    { 10, { -2097, 1696, -33, -1 }, { -8097, 7696, -9047, -6836 } },
    { 11, { -1048, 1696, 1543, -1 }, { -1048, 7696, 1543, -6836 } },
    { 12, { 0, 1696, 49, -1 }, { 0, 7696, 49, -6836 } },
    { 13, { 999, 1696, 1988, -1 }, { 999, 7696, 1988, -6830 } },
    { 15, { -1048, 1696, 519, -1 }, { -1048, 7696, 519, -6836 } },
    { 16, { 0, 1696, 2097, -1 }, { 0, 7696, 2097, -6836 } },
    { 19, { 4999, 1696, 1596, 28 }, { 4999, 7696, 1596, -6765 } },
    { 23, { 3996, 1696, 963, -22 }, { 3996, 7696, 963, -7247 } },
    { 28, { 4999, 1696, 572, 28 }, { 4999, 7696, 572, -6765 } },
    { 29, { 6097, 1696, 2340, 28 }, { 6097, 7696, 2340, -6765 } },
    { 31, { 7200, -999, 2048, 182 }, { 13200, -999, 8641, 182 } },
    { 32, { 7200, -2884, 2048, 1024 }, { 13200, -8884, 8641, 3704 } },
    { 33, { 6097, -2884, 836, 1024 }, { 6097, -8884, 836, 3704 } },
    { 34, { 999, -2884, 1365, 1024 }, { 999, -8884, 1365, 3704 } },
    { 35, { 0, -2884, 264, 1024 }, { 0, -8884, 264, 3704 } },
    { 38, { 999, -2884, 341, 1024 }, { 999, -8884, 341, 3704 } },
    { 43, { 3996, -2884, 2620, 1024 }, { 3996, -8884, 2620, 3704 } },
    { 44, { 2997, -2884, 1519, 1024 }, { 2997, -8884, 1519, 3704 } },
    { 47, { 0, -2884, 1288, 1024 }, { 0, -8884, 1288, 3704 } },
    { 48, { -1048, -2884, 132, 1024 }, { -1048, -8884, 132, 3704 } },
    { 51, { 4999, -2884, 1673, 1024 }, { 4999, -8884, 1673, 3704 } },
    { 52, { 3996, -2884, 572, 1024 }, { 3996, -8884, 572, 3704 } },
    { 53, { 6097, -2884, 1860, 1024 }, { 6097, -8884, 1860, 3704 } },
    { 54, { 4999, -2884, 649, 1024 }, { 4999, -8884, 649, 3704 } },
    { 66, { 3996, -2884, 572, 1024 }, { 3996, -8884, 572, 3704 } },
    { 68, { 3996, 1696, -10, 28 }, { 3996, 7696, -10, -6759 } },
    { 69, { 4999, 1696, 1596, 28 }, { 4999, 7696, 1596, -6765 } },
    { 73, { 0, 1696, 49, -1 }, { 0, 7696, 49, -6836 } },
    { 76, { 999, 1696, 5, -22 }, { 999, 7696, 5, -7247 } },
    { 81, { 999, 1696, 5, -22 }, { 999, 7696, 5, -7247 } },
    { 82, { 2497, 1696, 2532, -22 }, { 2497, 7696, 2532, -7247 } },
    { 87, { 2497, 1696, 484, -22 }, { 2497, 7696, 484, -7247 } },
    { 88, { 3996, 1696, 3011, -22 }, { 3996, 7696, 3011, -7247 } },
    { 103, { 1998, -2884, 1442, 1024 }, { 1998, -8884, 1442, 3704 } },
    { 104, { 999, -2884, 341, 1024 }, { 999, -8884, 341, 3704 } },
    { 105, { 2997, -2884, 1519, 1024 }, { 2997, -8884, 1519, 3704 } },
    { 106, { 1998, -2884, 418, 1024 }, { 1998, -8884, 418, 3704 } },
};

#define LAWN_EDGES (sizeof(lawn_edges) / sizeof(lawn_edges[0]))

// Whether vertex v is as the table has it, the game's (0) or moved out (1).
static s32 lawn_vertex_is(ModelVtx* v, const s16* at) {
    return (v->ob[0] == at[0]) && (v->ob[2] == at[1]) && (v->tc[0] == at[2]) && (v->tc[1] == at[3]);
}

void widescreen_races_lawn(void) {
    omObjData** objects = *(omObjData***)0x8010AC10;
    u8* data;
    ModelVtx* vertices;
    s32 wide = mp_aspect_ratio() > 4.0f / 3.0f + 0.01f;
    u32 i;

    if ((objects == NULL) || (objects[0] == NULL) || (objects[0]->model == NULL)) {
        return;
    }
    data = D_800FC834_FD434[objects[0]->model[0]].data;
    if ((data == NULL) || (*(u16*)(data + 0x14) != LAWN_VERTICES)) {
        return;
    }
    vertices = *(ModelVtx**)(data + 0x40);
    for (i = 0; i < LAWN_EDGES; i++) {
        ModelVtx* v = &vertices[lawn_edges[i].index];

        if (!lawn_vertex_is(v, lawn_edges[i].game) && !lawn_vertex_is(v, lawn_edges[i].wide)) {
            return;
        }
    }
    for (i = 0; i < LAWN_EDGES; i++) {
        ModelVtx* v = &vertices[lawn_edges[i].index];
        const s16* to = wide ? lawn_edges[i].wide : lawn_edges[i].game;

        v->ob[0] = to[0];
        v->ob[2] = to[1];
        v->tc[0] = to[2];
        v->tc[1] = to[3];
    }
}

// Face Lift's pipes (overlay 0x21, file 0x310000), the cross between its quarters with the model's face in a frame at
// its middle: six flat quads, two for the frame (6 vertices) and one for each pipe (4 each), drawn by a camera of the whole
// screen. The pipes across reach 899 to each side from 158 by the frame, 168 pixels from the middle as the minigame is
// played, a little past 4:3's sides, and darken on the way there; a wide window showed them cut short between the
// quarters drawn out to its own sides (scene_split). Their outer ends are moved out as far as the window is wider than
// 4:3, so that they are past its sides and as dark there as at 4:3's, their texture coordinates on at the game's rate,
// so that the collars by the frame and the pipe's shading keep their size. At 4:3 they are the game's. At most 5 times
// as long, for a window of 5.7:1: a texture coordinate is an s16.
// The model's 24 vertices are found as Day at the Races' lawn's are, and moved only where they are as the game loads
// them or as this leaves them. us.toml's hook gives the model's index as func_80104DA0_1D2100_FaceLift has loaded it,
// and they are placed each frame (widescreen_face_lift_backdrop), for the window's shape then.
#define FACE_LIFT_PIPES_VERTICES 24
#define FACE_LIFT_PIPES_INNER 158
#define FACE_LIFT_PIPES_END 899
#define FACE_LIFT_PIPES_HALF_HEIGHT 39
#define FACE_LIFT_PIPES_TEXTURE 0x1480
#define FACE_LIFT_PIPES_LONGEST 5.0f

// The pipes' outer vertices, each with the one at its height by the frame: left, then right.
static const u8 face_lift_pipes_ends[][2] = { { 6, 9 }, { 7, 8 }, { 20, 19 }, { 21, 18 } };
#define FACE_LIFT_PIPES_ENDS (sizeof(face_lift_pipes_ends) / sizeof(face_lift_pipes_ends[0]))

void widescreen_face_lift_pipes(s16 model) {
    face_lift_pipes_model = model;
}

static void face_lift_pipes_place(void) {
    f32 longer;
    u8* data;
    ModelVtx* vertices;
    u32 i;

    if (face_lift_pipes_model < 0) {
        return;
    }
    data = D_800FC834_FD434[face_lift_pipes_model].data;
    if ((data == NULL) || (*(u16*)(data + 0x14) != FACE_LIFT_PIPES_VERTICES)) {
        return;
    }
    vertices = *(ModelVtx**)(data + 0x40);
    for (i = 0; i < FACE_LIFT_PIPES_ENDS; i++) {
        ModelVtx* end = &vertices[face_lift_pipes_ends[i][0]];
        ModelVtx* inner = &vertices[face_lift_pipes_ends[i][1]];
        s32 side = (i < 2) ? -1 : 1;

        if ((inner->ob[0] != side * FACE_LIFT_PIPES_INNER) || (end->ob[0] * side < FACE_LIFT_PIPES_END) ||
            (inner->ob[1] != end->ob[1]) ||
            ((end->ob[1] != FACE_LIFT_PIPES_HALF_HEIGHT) && (end->ob[1] != -FACE_LIFT_PIPES_HALF_HEIGHT))) {
            return;
        }
    }
    // How many times the game's length reaches as far past the window's side as the game's does past 4:3's.
    longer = (FACE_LIFT_PIPES_END * (mp_aspect_ratio() / (4.0f / 3.0f)) - FACE_LIFT_PIPES_INNER) /
             (FACE_LIFT_PIPES_END - FACE_LIFT_PIPES_INNER);
    longer = (longer < 1.0f) ? 1.0f : (longer > FACE_LIFT_PIPES_LONGEST) ? FACE_LIFT_PIPES_LONGEST : longer;
    for (i = 0; i < FACE_LIFT_PIPES_ENDS; i++) {
        ModelVtx* end = &vertices[face_lift_pipes_ends[i][0]];
        s32 out = FACE_LIFT_PIPES_INNER + (s32)((FACE_LIFT_PIPES_END - FACE_LIFT_PIPES_INNER) * longer + 0.5f);

        end->ob[0] = (i < 2) ? -out : out;
        end->tc[1] = (s32)(FACE_LIFT_PIPES_TEXTURE * longer + 0.5f);
    }
}

// The game's: a model file loaded as an instance, its place, turn and scale, its flags (cleared, then set; 4 hides it)
// and the cameras that draw it.
s16 func_80018A30_19630(s32 file, s32 flags);
void func_80029714_2A314(s16 model, f32 x, f32 y, f32 z);
void func_8002979C_2A39C(s16 model, f32 x, f32 y, f32 z);
void func_800297E8_2A3E8(s16 model, f32 x, f32 y, f32 z);
void func_800298A4_2A4A4(s16 model, s32 clear, s32 set);
void func_80029EDC_2AADC(s16 model, s32 cameras);
#define MODEL_HIDDEN 4

// Tipsy Tourney's line of stars between its quarters (overlay 0x2C, file 0x3C0003), drawn by a camera of the whole
// screen: 18 flat quads of 4 vertices each, 9 across, 355 wide from x -1599 to 1599, then 9 down. A wide window showed
// the line across end just past 4:3's sides, between quarters drawn out to its own (scene_split). It is carried on with
// the model loaded once more for each side, only its quads across drawn (the others drawn to a point), moved on by 8 of
// them, so that the ninth, the game's last again, is left out too: its two pictures take turns, so the line goes on in
// step, to 411 pixels from the middle, past a window of 3.4:1. us.toml's hook loads them as
// func_801032FC_22482C_TipsyTourney has loaded the game's, with its object, and each frame they are where it is
// (widescreen_tipsy_stars), hidden in a window no wider than 4:3.
#define TIPSY_LINE_FILE 0x3C0003
#define TIPSY_LINE_FLAGS 0x499
#define TIPSY_LINE_CAMERAS 0x10
#define TIPSY_LINE_VERTICES 72
#define TIPSY_LINE_ACROSS 36
#define TIPSY_LINE_LAST 32
#define TIPSY_LINE_END 1599
#define TIPSY_LINE_STEP 2843
static s16 tipsy_line_game = -1;
static s16 tipsy_line_sides[2] = { -1, -1 };

static void tipsy_line_reset(void) {
    tipsy_line_game = tipsy_line_sides[0] = tipsy_line_sides[1] = -1;
}

// One side's model made of the game's: FALSE, and hidden, where its vertices aren't as the game loads them.
static s32 tipsy_line_side(s16 model, s32 side) {
    u8* data = D_800FC834_FD434[model].data;
    ModelVtx* vertices;
    s32 left_out = (side < 0) ? TIPSY_LINE_LAST : 0;
    s32 i;

    func_800298A4_2A4A4(model, MODEL_HIDDEN, MODEL_HIDDEN);
    if ((data == NULL) || (*(u16*)(data + 0x14) != TIPSY_LINE_VERTICES)) {
        return FALSE;
    }
    vertices = *(ModelVtx**)(data + 0x40);
    if ((vertices[2].ob[0] != -TIPSY_LINE_END) || (vertices[TIPSY_LINE_LAST + 2].ob[0] != TIPSY_LINE_END) ||
        (vertices[0].ob[0] != TIPSY_LINE_END - TIPSY_LINE_STEP)) {
        return FALSE;
    }
    for (i = 0; i < TIPSY_LINE_VERTICES; i++) {
        if ((i >= TIPSY_LINE_ACROSS) || ((i >= left_out) && (i < left_out + 4))) {
            vertices[i].ob[0] = vertices[i].ob[1] = vertices[i].ob[2] = 0;
        } else {
            vertices[i].ob[0] += side * TIPSY_LINE_STEP;
        }
    }
    return TRUE;
}

void widescreen_tipsy_line(omObjData* line) {
    s32 i;

    tipsy_line_game = line->model[0];
    for (i = 0; i < 2; i++) {
        s16 model = func_80018A30_19630(TIPSY_LINE_FILE, TIPSY_LINE_FLAGS);

        func_80029EDC_2AADC(model, TIPSY_LINE_CAMERAS);
        tipsy_line_sides[i] = tipsy_line_side(model, (i == 0) ? -1 : 1) ? model : -1;
    }
}

static void tipsy_line_place(void) {
    s32 wide = !board_back_4x3() && (mp_aspect_ratio() > 4.0f / 3.0f + 0.01f);
    s32 i;

    for (i = 0; i < 2; i++) {
        s16 model = tipsy_line_sides[i];
        ModelInstance* game;

        if ((model < 0) || (tipsy_line_game < 0)) {
            continue;
        }
        game = &D_800FC834_FD434[tipsy_line_game];
        func_80029714_2A314(model, game->trans.x, game->trans.y, game->trans.z);
        func_8002979C_2A39C(model, game->rot.x, game->rot.y, game->rot.z);
        func_800297E8_2A3E8(model, game->scale.x, game->scale.y, game->scale.z);
        func_800298A4_2A4A4(model, MODEL_HIDDEN, wide ? 0 : MODEL_HIDDEN);
    }
}

// Cake Factory's wall (overlay 0x1E): four sprites side by side across 4:3, each the same 80x240 picture (0x2E0005,
// its loaded data at 0x80107FA8) at x 40, 120, 200 and 280 (func_8010518C_1BB77C_CakeFactory, the setup's loop), so
// the wall stopped at 4:3's edges while the belts in front of it went on to 1.95 (short_scenes). Here one more copy
// of the picture is made at each side, at x -40 and 360, made as the game makes its own: that reaches 80 past 4:3,
// more than the 74 the scene shows at 1.95. us.toml's hook calls this after the loop, as the scene sets up.
extern s16 func_8001AAAC_1B6AC(s16 data, s16 bank, s16 mode);
extern void func_8001A708_1B308(s16 id, s32 attr);
extern void func_8001A91C_1B51C(s16 id, f32 x, f32 y);
extern void espDispOn(s16 id);
extern void espPosSet(s16 id, s16 x, s16 y);

#define CAKE_WALL_DATA (*(s16*)0x80107FA8)
#define CAKE_WALL_W 80
#define CAKE_WALL_Y 120

void widescreen_cake_wall(void) {
    static const s16 xs[] = { -CAKE_WALL_W / 2, 320 + CAKE_WALL_W / 2 };
    s32 i;

    for (i = 0; i < 2; i++) {
        s16 id = func_8001AAAC_1B6AC(CAKE_WALL_DATA, 0, 1);

        if (id < 0) {
            return;
        }
        func_8001A708_1B308(id, 0x4008);
        espPosSet(id, xs[i], CAKE_WALL_Y);
        espDispOn(id);
        func_8001A91C_1B51C(id, 1.0f, 1.0f);
    }
}

// Cake Factory's items on their conveyor belts (overlay 0x1E): each comes onto its belt at x 540 or -540, where the
// game puts it, and goes off it at the other, past 4:3's sides at the belts' depths but inside a wide window, which
// showed them come out of nothing on the belt and vanish on it. The belts reach further (short_scenes), so here an item
// is also drawn on the way in and on the way out, up to 160 past those places, off the window's sides: each belt's
// object (func_801036E8_1B9CD8_CakeFactory, its frame function) loads 11 copies of its item and uses 9, the six that
// can be on the belt and the three of a team's cake, so the two left over, which it leaves at x 1000, are the next one
// in and the last one out. Nothing of the game's own is moved or timed differently: an item can be taken only once the
// game has put it on the belt, as before. us.toml's hook calls this at the end of the frame function, each frame.
#define CAKE_BELTS 4
#define CAKE_ITEMS 6
#define CAKE_END 540.0f
#define CAKE_PAST 700.0f
#define CAKE_AWAY 1000.0f
#define CAKE_Y 50.0f
#define CAKE_SPACING 180.0f
#define CAKE_NEXT_MODEL 7
#define CAKE_LAST_MODEL 11

typedef struct {
    /* 0x00 */ u8 unk_00[4];
    /* 0x04 */ f32 speed; // this frame's, signed
    /* 0x08 */ f32 way;   // 1 or -1
    /* 0x0C */ f32 x[11]; // the items', CAKE_AWAY where there is none, from 1
    /* 0x38 */ f32 y[11];
    /* 0x64 */ f32 z[11];
    /* 0x90 */ f32 moved; // since the last place for an item came in, up to CAKE_SPACING
    /* 0x94 */ u8 unk_94[0xA2 - 0x94];
    /* 0xA2 */ u8 gap;    // how many places are left empty before the next item
    /* 0xA3 */ u8 gone;   // and how many have been
    /* 0xA4 */ u8 belt;
    /* 0xA5 */ u8 unk_A5;
    /* 0xA6 */ u8 kind;   // 1 or 2, or no items
} CakeBelt;

_Static_assert(__builtin_offsetof(CakeBelt, moved) == 0x90, "CakeBelt's moved");
_Static_assert(__builtin_offsetof(CakeBelt, kind) == 0xA6, "CakeBelt's kind");

// Where each belt's items come in: x, y, z of six floats.
#define CAKE_IN(belt) ((f32*)(0x80107B4C + 24 * (belt)))
// Items come in from 2 on.
#define CAKE_STATE (*(s32*)0x80107DBC)

// The last item off each belt: its x (CAKE_AWAY for none) and z.
static f32 cake_leaving[CAKE_BELTS][2];

static void cake_leaving_reset(void) {
    s32 i;

    for (i = 0; i < CAKE_BELTS; i++) {
        cake_leaving[i][0] = CAKE_AWAY;
        cake_leaving[i][1] = CAKE_AWAY;
    }
}

void widescreen_cake_items(omObjData* object) {
    CakeBelt* belt = (CakeBelt*)object->unk_50;
    f32* leaving;
    f32* in;
    f32 x, last, step, left;
    s32 i;

    if ((belt == NULL) || (belt->belt >= CAKE_BELTS) || (object->mdlcnt <= CAKE_LAST_MODEL)) {
        return;
    }
    leaving = cake_leaving[belt->belt];
    in = CAKE_IN(belt->belt);
    x = CAKE_AWAY;
    last = CAKE_AWAY;
    if (mp_aspect_ratio() > 4.0f / 3.0f + 0.01f) {
        // The next one in, as far back from where it comes in as the belt has yet to move before it does.
        // It comes in the frame after the belt has moved CAKE_SPACING, in whole steps of the frames' until then.
        step = belt->speed * belt->way;
        if ((CAKE_STATE >= 2) && ((belt->kind == 1) || (belt->kind == 2)) && (belt->gone == belt->gap) &&
            (step > 0.01f)) {
            x = in[0];
            for (left = belt->moved; left < CAKE_SPACING; left += step) {
                x -= belt->speed;
            }
            if ((x > CAKE_PAST) || (x < -CAKE_PAST)) {
                x = CAKE_AWAY;
            }
        }
        // The last one out, on with the belt.
        if (leaving[0] != CAKE_AWAY) {
            leaving[0] += belt->speed;
            if ((leaving[0] > CAKE_PAST) || (leaving[0] < -CAKE_PAST)) {
                leaving[0] = CAKE_AWAY;
            }
        }
        last = leaving[0];
        // One past the belt's end, which the game takes away in the next frame: this frame it draws it itself.
        for (i = 1; i <= CAKE_ITEMS; i++) {
            if ((belt->x[i] * belt->way > CAKE_END) && (belt->x[i] * belt->way < CAKE_PAST) && (belt->x[i] != CAKE_AWAY)) {
                leaving[0] = belt->x[i];
                leaving[1] = belt->z[i];
                last = CAKE_AWAY;
            }
        }
    }
    func_80029714_2A314(object->model[CAKE_NEXT_MODEL], x, CAKE_Y, (x == CAKE_AWAY) ? CAKE_AWAY : in[1]);
    func_80029714_2A314(object->model[CAKE_LAST_MODEL], last, CAKE_Y, (last == CAKE_AWAY) ? CAKE_AWAY : leaving[1]);
}

// Mecha-Marathon's grass (overlay 0x25), seen from above at a slant past the track: the stage's three tiles of ground
// (file 0x350000, each 1500 long, side by side along the track and moved back by 4500 as the runners pass,
// func_80102D60_1F1AA0_MechaMarathon), its track and grass one model, end in a straight far edge just past 4:3's top
// left; stretched deeper, the track would be too. A 16:9 window showed the frame's clear, black, past it, a wedge in
// the top left corner all through the race (in the corner's top 10% and left 30%, 9% of it at 16:9, 19% at 2.05; none
// at 4:3). The grass beside that edge is a single colour, 48, 69, 26 within 4 either way, the ground's texture flat
// there, so the frame is cleared to it (func_8002CA48_2D648, which a minigame calls for its own clear and omMain sets
// back to black as the next overlay starts): the nearest the clear's 5 bits a channel come to it, 49, 66, 25, and the
// wedge reads as more of the grass, which moving the tiles' edge vertices out (as Day at the Races' lawn's are) would
// draw the same. us.toml's hook calls this each frame from the stage's frame function, so a window no wider than 4:3
// has the game's black.
void func_8002CA48_2D648(s32 r, s32 g, s32 b);

void widescreen_mecha_marathon_clear(void) {
    if (mp_aspect_ratio() > 4.0f / 3.0f + 0.01f) {
        func_8002CA48_2D648(49, 66, 25);
    } else {
        func_8002CA48_2D648(0, 0, 0);
    }
}

// A board's opening (overlay 0x55), the parade under the board's name: Toad and the players run across the screen,
// off at one side, and come back in the board's costumes, each to a spot in a line and then off at the other side
// (func_80102B58_361A48_name_55 starts a process for each: Toad's func_80102F34_361E24_name_55 and the players'
// func_8010308C_361F7C_name_55, or func_801036B4_3625A4_name_55 and func_8010390C_3627FC_name_55 on board 5). The
// places they run between are in the overlay's data, x past 4:3's sides where they turn back, change and stop. A
// wide window showed all of that: Toad stopped in the window's left side and the players piled up beside him running
// on the spot. (The runners vanishing short of the window's edges with their shadows left running on was RT64's, not
// the game's, which still draws them: it dropped a pass made only of triangles past 4:3's sides, and the runners have
// an RSP task of their own. CMakeLists.txt turns RT64_DRAW_PAST_SIDES on for that.)
//
// The camera (func_801053B0_3642A0_name_55) is at z -900 looking along z, 45 degrees high, so at a place's z a
// window wider than 4:3 shows (z + 900) * tan(22.5 degrees) * (its aspect - 4/3) more at each side. us.toml's hook
// calls widescreen_parade as func_80102B58_361A48_name_55 starts, before its processes read them, and it moves each
// x past 4:3 out by that much from the game's. Each run gets longer by the same at its start and its end, so the
// characters turn back as far past the window's edge as past 4:3's, in the same order and as far apart as at 4:3;
// the spots in the line are on the screen and stay. The overlay is loaded again each time, but this writes x from
// the game's, not from what is there.
#define PARADE_CAMERA_Z -900.0f
#define TAN_22_5 0.41421356f

typedef struct {
    u32 address; // a place's x, of 3 floats
    f32 x;       // the game's
    f32 z;
} ParadePlace;

static const ParadePlace parade_places[] = {
    // Toad's run in, and each player's start and end of theirs, in their own clothes.
    { 0x8010B7D0, 500.0f, 200.0f },   { 0x8010B7DC, -600.0f, 200.0f },  { 0x8010B7E8, 700.0f, 200.0f },
    { 0x8010B7F4, -850.0f, 200.0f },  { 0x8010B800, 950.0f, 200.0f },   { 0x8010B80C, -1050.0f, 200.0f },
    { 0x8010B818, 1200.0f, 200.0f },  { 0x8010B824, -1300.0f, 200.0f }, { 0x8010B830, 1450.0f, 200.0f },
    { 0x8010B83C, -1550.0f, 200.0f },
    // In costume: Toad's start and end, the players' starts, and where they all go off.
    { 0x8010B848, -900.0f, 0.0f },    { 0x8010B854, 700.0f, 0.0f },     { 0x8010B860, -900.0f, 0.0f },
    { 0x8010B878, -900.0f, 0.0f },    { 0x8010B890, -900.0f, 0.0f },    { 0x8010B8A8, -900.0f, 0.0f },
    { 0x8010B8C0, 700.0f, 0.0f },
    // Board 5's, the same runs in their own clothes.
    { 0x8010B8D0, 500.0f, 200.0f },   { 0x8010B8DC, -600.0f, 200.0f },  { 0x8010B8E8, 700.0f, 200.0f },
    { 0x8010B8F4, -850.0f, 200.0f },  { 0x8010B900, 950.0f, 200.0f },   { 0x8010B90C, -1050.0f, 200.0f },
    { 0x8010B918, 1200.0f, 200.0f },  { 0x8010B924, -1300.0f, 200.0f }, { 0x8010B930, 1450.0f, 200.0f },
    { 0x8010B93C, -1550.0f, 200.0f },
    // Board 5's in costume: Toad's start (he stops in the middle), each player's start and end, and where Toad goes.
    { 0x8010B948, -2250.0f, 0.0f },   { 0x8010B960, -600.0f, 0.0f },    { 0x8010B96C, 700.0f, 0.0f },
    { 0x8010B978, -600.0f, 0.0f },    { 0x8010B984, 700.0f, 0.0f },     { 0x8010B990, -600.0f, 0.0f },
    { 0x8010B99C, 700.0f, 0.0f },     { 0x8010B9A8, -600.0f, 0.0f },    { 0x8010B9B4, 700.0f, 0.0f },
    { 0x8010B9C0, 700.0f, 0.0f },
};

f32 mp_aspect_ratio(void);

// Driver's Ed's grass (overlay 0x33), the course's (file 0x430000, the first model of func_80102A2C_253CAC_DriversEd's
// object), seen from high up at a slant as the opening's view pans over the course: the grass ends in a straight edge,
// 1.6 wide at its narrowest, and a wider window showed the frame's clear, black, past it in a top corner while it
// panned. The course can't be widened: the cones and balloons stand on it at their places. The grass near its edge is
// one green, its texture's blades and flowers 8 either way about 104, 168, 88, so the frame is cleared to that (as
// Mecha-Marathon's, widescreen_mecha_marathon_clear), and the corner reads as more grass. us.toml's hook calls this each
// frame from the course's frame function (func_80102A24_253CA4_DriversEd, which does nothing else), so a window no
// wider than 4:3 has the game's black.
void widescreen_drivers_ed_clear(void) {
    if (mp_aspect_ratio() > 4.0f / 3.0f + 0.01f) {
        func_8002CA48_2D648(104, 168, 88);
    } else {
        func_8002CA48_2D648(0, 0, 0);
    }
}

void widescreen_parade(void) {
    f32 wider = mp_aspect_ratio() - 4.0f / 3.0f;
    u32 i;

    for (i = 0; i < sizeof(parade_places) / sizeof(parade_places[0]); i++) {
        const ParadePlace* place = &parade_places[i];
        f32 out = (place->z - PARADE_CAMERA_Z) * TAN_22_5 * wider;

        *(f32*)place->address = place->x + ((place->x < 0.0f) ? -out : out);
    }
}

// Bombs Away's Bloopers (overlay 0x2B), one at each side, each an object of its own (func_80107B60_21DF50_BombsAway, its
// frame function func_80107C48_21E038_BombsAway): one waits hidden at its side's home, x -800 or 800 at z 300, until a
// player falls in the sea on its side, swims from there to them, and carries them off to x -1000 or 1000 at z 200, where
// it is hidden as soon as it is within 50 of it. Both places are in the overlay's data (D_8010D620_223A10_BombsAway's
// homes, D_8010D600_2239F0_BombsAway's ends, with the carried player's place beside the Blooper), which the frame
// function copies as it starts. 4:3 shows neither: the home is about 130 units past 4:3's side at its depth and the end
// about 220. A wide window showed both: the Blooper came in from nowhere inside the window's side, and vanished there
// with the player it carried, at a 2048x1080 window about 80 pixels from its left edge.
//
// The camera, as the opening's fly-in leaves it (func_80109180_21F570_BombsAway), is 1378 from (-5, 254.5, 1) looking
// 22 degrees down, 45 degrees high (func_80102800_218BF0_BombsAway's func_800202DC_20EDC). A Blooper swims at y -80, so
// the home is 1226 deep and the end 1319, and a window wider than 4:3 shows depth * tan(22.5 degrees) * (its aspect -
// 4/3) more at each side there (308 at the end in a 2048x1080 window, 244 at 16:9). us.toml's hook calls this as the
// frame function starts, each frame, and it moves each place out by that from the game's, so the Blooper comes in and
// goes as far past the window's edge as past 4:3's; a window no wider than 4:3 has the game's. It swims as fast as
// before, and so takes longer to reach a player and carry them off; a player in the sea is out of the game.
#define BLOOPER_HOME_DEPTH 1226.0f
#define BLOOPER_END_DEPTH 1319.0f

typedef struct {
    u32 address; // a place's x
    f32 x;       // the game's
    f32 depth;
} BlooperPlace;

static const BlooperPlace blooper_places[] = {
    { 0x8010D620, -800.0f, BLOOPER_HOME_DEPTH }, // the left one's home
    { 0x8010D628, 800.0f, BLOOPER_HOME_DEPTH },  // the right one's
    { 0x8010D608, 1000.0f, BLOOPER_END_DEPTH },  // the right one's end
    { 0x8010D618, -1000.0f, BLOOPER_END_DEPTH }, // the left one's
};

void widescreen_blooper(void) {
    f32 wider = mp_aspect_ratio() - 4.0f / 3.0f;
    u32 i;

    if (wider < 0.0f) {
        wider = 0.0f;
    }
    for (i = 0; i < sizeof(blooper_places) / sizeof(blooper_places[0]); i++) {
        const BlooperPlace* place = &blooper_places[i];
        f32 out = place->depth * TAN_22_5 * wider;

        *(f32*)place->address = place->x + ((place->x < 0.0f) ? -out : out);
    }
    bombs_away_sea();
}

// Honeycomb Havoc's (overlay 0x2D) player the bees catch, the one at the front of the line (slot 0), runs off to the
// left at 24 a frame beside the swarm (func_80105CB8_22C788_HoneycombHavoc, its state 5), which goes as fast. Once the
// swarm's x is under -848.5, an immediate in the code (0x80105FE4), the swarm's state goes to 6 and the player's object
// stops moving (its byte 0x21 set), still playing its run. The players stand at z 0 and y 0, under a camera at
// (0, 410, 1200) looking at (0, 400, -100), 45 degrees high (func_80102800_2292D0_HoneycombHavoc), so 1200 deep, where
// 4:3 ends at x -663 and -848.5 is past it; a 16:9 window ends at -884, and showed the player running in place inside
// its left edge. us.toml's hook gives this the limit as the game compares it, and it moves it out by as much more as
// the window shows at that depth, so the player runs on at the same speed, as far past the window's edge as past
// 4:3's, before stopping. The round goes on a few frames later (9 at 16:9).
//
// The line goes round the same way. A player whose turn is over walks off to the left at 15.6 a frame (each player's
// frame function, func_80102FB4_229A84_HoneycombHavoc), and once its x is under -750, an immediate in the code
// (0x80103F40), it is put at x 750 and the line moves up (func_80104180_22AC50_HoneycombHavoc): each player walks left
// at that speed until it is at its slot's x, 0, 150, 300 or 450, the one put at 750 to the back. Where the players
// first come from as the game starts (func_80102CDC_2297AC_HoneycombHavoc), and again after a catch
// (func_801043A0_22AE70_HoneycombHavoc), is a slot's own place at 750, 900, 1050 or 1200, a table in the overlay's
// data (0x80107388), and the one at 750 is put there too. Both ends are past 4:3's sides (663 and the players' width),
// and in the first frame it is at 750 the game draws a player tipped over, its basket and body pulled out to its side:
// a 16:9 window showed it there, inside its right edge, for that frame, then the player standing as it walked in, and
// the one leaving gone inside its left edge. Here both move out by as much more as the window shows at that depth:
// us.toml's hook gives widescreen_honeycomb_left the limit as the game compares it, and widescreen_honeycomb_line
// writes the table, as the overlay loads (for the start) and from each player's frame function (another hook) before
// it reads it, so a window resized in play has its own.
// Each player walks the same speed, as far past the window's side as past 4:3's, so each turn ends a few frames later
// (14 at 16:9) and a player comes back to the line as many later.
#define HONEYCOMB_CAUGHT_DEPTH 1200.0f
#define HONEYCOMB_PLACES ((f32*)0x80107388)
#define HONEYCOMB_SLOTS 4
#define HONEYCOMB_FIRST_PLACE 750.0f
#define HONEYCOMB_PLACE_STEP 150.0f

static f32 honeycomb_out(void) {
    f32 wider = mp_aspect_ratio() - 4.0f / 3.0f;

    if (wider < 0.0f) {
        wider = 0.0f;
    }
    return HONEYCOMB_CAUGHT_DEPTH * TAN_22_5 * wider;
}

f32 widescreen_honeycomb_caught(f32 x) {
    return x - honeycomb_out();
}

f32 widescreen_honeycomb_left(f32 x) {
    return x - honeycomb_out();
}

void widescreen_honeycomb_line(void) {
    f32 out = honeycomb_out();
    s32 i;

    for (i = 0; i < HONEYCOMB_SLOTS; i++) {
        HONEYCOMB_PLACES[i] = HONEYCOMB_FIRST_PLACE + HONEYCOMB_PLACE_STEP * i + out;
    }
}

// The opening's theater, where Toad tells the story (func_80105AB8_3D7FD8_TitleScreenAndIntro), widened to a wide
// window's edges up to 16:9. Its set, the red curtains, the pink borders above and below them and the floor's front
// (file 0xE0000, built about the middle), ends at 1.57 wide at the curtains' outer edges, and the characters waiting in
// the wings showed past it. The camera never moves, so the set is made as wide as the window and no wider (not
// board_back_stage_widened's spare): the curtains, wider, hide more of the wings, and their inner edges move out by as
// much. The painted backdrop between them is a sprite, each picture of the story a sprite group made anew, 236 wide
// about the middle with the curtains' inner edges 221 apart at 4:3, so it is widened by as much less, to meet them with
// a little to spare under them, and no slit of black opens beside it. Past 16:9 the set keeps that width, black beside
// it, so the painting is stretched by no more than 10%.
#define THEATER_WIDEST 1.55f
#define THEATER_MOST (16.0f / 9.0f / THEATER_WIDEST)
#define THEATER_PICTURE (226.0f / 236.0f)

static f32 theater_widened(void) {
    f32 times = mp_aspect_ratio() / THEATER_WIDEST;

    if (times < 1.0f) {
        times = 1.0f;
    }
    if (times > THEATER_MOST) {
        times = THEATER_MOST;
    }
    board_back_scene_widest(THEATER_WIDEST * times);
    return times;
}

// The set, from us.toml's hook as the theater is made: the game never writes its model's scale again.
void widescreen_theater_stage(s16 model) {
    D_800FC834_FD434[model].scale.x = theater_widened();
}

// A picture the theater shows, from us.toml's hook as func_80104448_3D6968_TitleScreenAndIntro has made and placed it,
// its sprite group at picture[2]: the backdrop is the one at the screen's middle, x 160 and y 100, the others lower.
void widescreen_theater_picture(s32* picture, s32 x, s32 y) {
    f32 times;

    if ((x == 160) && (y == 100)) {
        times = theater_widened() * THEATER_PICTURE;
        SprScaleSet(picture[2], 0, (times < 1.0f) ? 1.0f : times, 1.0f);
    }
}

// The Koopa who comes on as Bowser attacks waits in front of the curtains, out past 4:3 at x -650, and a wide window
// showed him standing there before he walked on: from us.toml's hook as the theater places him, the x (a float's bits)
// is moved out by as much as the set, past the window's edge.
s32 widescreen_theater_wing(s32 x) {
    union {
        s32 bits;
        f32 x;
    } at;

    at.bits = x;
    at.x *= theater_widened();
    return at.bits;
}

// Shy Guy Says' near clouds and the rainbow Shy Guy stands on (func_80105E50_249760_ShyGuySays: files 0x410028 and
// 0x41002B, its left and right halves) are a flat picture in front of the players, built 1.26 wide, about as wide as
// 4:3, and its bottom 4 pixels short of the screen's: a console's TV hid the strips beside and below it in its
// overscan. Past it a wide window showed the far clouds to its sides, its edges a straight cut down them, and a strip of
// the far rainbow below it. It is widened to a wide window's edges up to 2:1 (a 4K monitor's 1.9:1 window too), and a
// little taller, its bottom past the screen's: clouds and a rainbow read the same wider. Past 2:1 it keeps that width,
// black beside it (short_scenes), so it is stretched by no more than 1.6 times.
#define CLOUDS_WIDEST 1.25f
#define CLOUDS_MOST (2.0f / CLOUDS_WIDEST)
#define CLOUDS_TALLER 1.07f

// A half of the picture, from us.toml's hook as the game has made and placed it: it never writes its scale again.
void widescreen_shy_guy_clouds(s16 model) {
    f32 times = mp_aspect_ratio() / CLOUDS_WIDEST;

    if (times < 1.0f) {
        times = 1.0f;
    }
    if (times > CLOUDS_MOST) {
        times = CLOUDS_MOST;
    }
    D_800FC834_FD434[model].scale.x = times;
    D_800FC834_FD434[model].scale.y = CLOUDS_TALLER;
}

// Tile Driver's dim as it starts: a dark plane (file 0x470002, made by func_8010339C_275ACC_TileDriver) under the top-down
// camera, drawn at alpha 150 and faded out by func_80103300_275A30_TileDriver, which darkens the four boards around the
// raised middle one, above it, while the picture to make is shown. The plane is as wide as 4:3's view, so a wide window
// dimmed only 4:3's middle, the grass and boards past it bright, a straight edge down each side. From us.toml's hook as
// the game has made and placed it (nothing writes its scale after), it is as much wider as the window, from the middle,
// and a little more so its edges lie past the window's; at 4:3, or in a scene drawn at 4:3, it keeps the game's size.
// It is its object's first model, so, as Lava Tile Isle's lava, the object's scale is widened, which the object manager
// copies onto it each frame (a write to the model's own is overwritten).
#define TILE_DIM_PAST 1.02f

void widescreen_tile_driver_dim(omObjData* dim) {
    f32 times = mp_aspect_ratio() / (4.0f / 3.0f);

    if (board_back_4x3() || (times <= 1.01f)) {
        return;
    }
    dim->scale.x = times * TILE_DIM_PAST;
}

// Tile Driver's rope (file 0x470001, made by func_8010323C_27596C_TileDriver), a cross between the four boards with a
// square of rope around the picture to make: flat quads, the divider across them two quads a side, from the square at
// 46 to 144 and on to 242, its texture's s 2048 a quad (a knot in each). It ends at 242, just past 4:3's sides (147 of
// 1280 pixels in a 16:9 window, 4:3's side at 160), so a wide window showed it stopped there, grass on past it to the
// window's sides. Each side's outer end (two vertices) is moved out as far as the window is wider than 4:3, so it ends
// as far past the window's side as the game's does past 4:3's, its texture coordinates on at the game's rate, the rope
// and its knots unstretched. The ends' texture repeats in s up to the tile's size and is clamped past it, which drew
// the longer quad's outer part one smear of its last column, so while it is longer that tile is set to repeat on
// instead: each G_SETTILE of tile 0 in the model's display lists (between its data and its vertices) that clamps in s,
// found once; the rope's other parts never reach their tile's edge, so they look the same either way. Nothing loads
// more of the rope: Tile Driver's memory is full, the game stopped while setting up with one more copy of the model
// loaded. At 4:3, or in a scene drawn at 4:3, it is the game's, clamped. At most 5 times 4:3's width, for a window of
// 6.7:1: a texture coordinate is an s16. The model's vertices are found as Day at the Races' lawn's are and moved only
// where they are as the game loads them or as this leaves them; us.toml's hook calls this each frame from the rope
// object's own frame function (func_801031B4_2758E4_TileDriver), for the window's shape then.
#define TILE_ROPE_VERTICES 56
#define TILE_ROPE_KNOT 144
#define TILE_ROPE_END 242
#define TILE_ROPE_HALF_THICK 11
#define TILE_ROPE_QUAD 2048
#define TILE_ROPE_WIDEST 5.0f
// A G_SETTILE's clamp in s.
#define TILE_ROPE_CLAMP_S 0x00000200
#define TILE_ROPE_SETTILES 128

// Each side's outer vertices, each with the one at its height at the knot: right, then left.
static const u8 tile_rope_ends[][2] = { { 9, 8 }, { 10, 11 }, { 38, 37 }, { 39, 40 } };
#define TILE_ROPE_ENDS (sizeof(tile_rope_ends) / sizeof(tile_rope_ends[0]))

// The model the tiles were looked for in, and where the tiles are.
static u8* tile_rope_data = NULL;
static u32* tile_rope_settiles[TILE_ROPE_SETTILES];
static s32 tile_rope_settile_count = 0;

static void tile_rope_reset(void) {
    tile_rope_data = NULL;
    tile_rope_settile_count = 0;
}

// The G_SETTILEs of tile 0 in the model's display lists, from its data to its vertices, that clamp in s at the tile's
// size, each one followed by its G_SETTILESIZE as a loaded texture's is (the data holds the textures and other vertices
// too): a mesh's tile is set before its vertices are loaded, at times in another list, so it is each one the game
// clamps.
static void tile_rope_find(u8* data, ModelVtx* vertices) {
    u32* gfx;

    tile_rope_data = data;
    tile_rope_settile_count = 0;
    if ((u8*)vertices <= data) {
        return;
    }
    for (gfx = (u32*)(((u32)data + 7) & ~7); (gfx + 4 <= (u32*)vertices) &&
                                              (tile_rope_settile_count < TILE_ROPE_SETTILES); gfx += 2) {
        if (((gfx[0] >> 24) == G_SETTILE) && ((gfx[1] >> 24) == G_TX_RENDERTILE) && (gfx[1] & TILE_ROPE_CLAMP_S) &&
            ((gfx[2] >> 24) == G_SETTILESIZE) && (((gfx[3] >> 24) & 7) == G_TX_RENDERTILE)) {
            tile_rope_settiles[tile_rope_settile_count++] = gfx;
        }
    }
}

void widescreen_tile_driver_rope(omObjData* rope) {
    f32 times = mp_aspect_ratio() / (4.0f / 3.0f);
    u8* data;
    ModelVtx* vertices;
    s32 out;
    s32 i;

    if ((rope->model == NULL) || (rope->model[0] < 0)) {
        return;
    }
    data = D_800FC834_FD434[rope->model[0]].data;
    if ((data == NULL) || (*(u16*)(data + 0x14) != TILE_ROPE_VERTICES)) {
        return;
    }
    vertices = *(ModelVtx**)(data + 0x40);
    for (i = 0; i < (s32)TILE_ROPE_ENDS; i++) {
        ModelVtx* end = &vertices[tile_rope_ends[i][0]];
        ModelVtx* knot = &vertices[tile_rope_ends[i][1]];
        s32 side = (i < 2) ? 1 : -1;

        if ((knot->ob[0] != side * TILE_ROPE_KNOT) || (end->ob[0] * side < TILE_ROPE_END) ||
            (knot->ob[1] != end->ob[1]) ||
            ((end->ob[1] != TILE_ROPE_HALF_THICK) && (end->ob[1] != -TILE_ROPE_HALF_THICK)) ||
            (knot->tc[0] != TILE_ROPE_QUAD)) {
            return;
        }
    }
    if (data != tile_rope_data) {
        tile_rope_find(data, vertices);
    }
    if (board_back_4x3() || (times < 1.0f) || (tile_rope_settile_count == 0)) {
        times = 1.0f;
    }
    times = (times > TILE_ROPE_WIDEST) ? TILE_ROPE_WIDEST : times;
    out = (s32)(TILE_ROPE_END * times + 0.5f);
    for (i = 0; i < (s32)TILE_ROPE_ENDS; i++) {
        ModelVtx* end = &vertices[tile_rope_ends[i][0]];
        s32 side = (i < 2) ? 1 : -1;
        // The texture runs on from the knot at 2048 a quad, up the right arm and down the left one.
        s32 s = TILE_ROPE_QUAD * (out - TILE_ROPE_KNOT) / (TILE_ROPE_END - TILE_ROPE_KNOT);

        end->ob[0] = side * out;
        end->tc[0] = TILE_ROPE_QUAD + side * s;
    }
    for (i = 0; i < tile_rope_settile_count; i++) {
        if (out > TILE_ROPE_END) {
            tile_rope_settiles[i][1] &= ~TILE_ROPE_CLAMP_S;
        } else {
            tile_rope_settiles[i][1] |= TILE_ROPE_CLAMP_S;
        }
    }
}

// A board's models with a place of their own on it (the coins piled by a Koopa Bank, each one a model) are hidden once
// they're off the screen: func_80043A60_44660 projects each one's place onto the 320 by 240 screen, the board's pan and
// all (func_800537F8_543F8), and hides it past X 370 or -50, Y 290 or -20, 4:3's edges and 50 units more, so that one
// whose middle has just left the screen still shows the half of it that hasn't. A wider picture reaches past 4:3's
// sides by 120 times its aspect less 160 units (53 at 16:9), so one was hidden while it still showed at the window's
// sides: as the map scrolled Pirate Land's Koopa Bank in from the left of a 2340x1234 window (67.5 units past 4:3's
// edge), the bank's base came in empty, its coins shown only once their place reached X -48, 20 units inside the window
// (with RT64_DRAW_PAST_SIDES on, CMakeLists.txt, without which RT64 dropped them until they reached 4:3). us.toml's
// hook calls this with the projected place between the projection and the test: its X moved toward the middle by as far
// as the window reaches past 4:3's edges, so it is hidden 50 units past the window's, and at 4:3 left where it was. Not
// past the middle, which the test never hides.
void widescreen_board_shown(f32* screen) {
    f32 past = 120.0f * mp_aspect_ratio() - 160.0f;

    if (past <= 0.0f) {
        return;
    }
    if (screen[0] > 160.0f) {
        screen[0] = (screen[0] - past > 160.0f) ? screen[0] - past : 160.0f;
    } else {
        screen[0] = (screen[0] + past < 160.0f) ? screen[0] + past : 160.0f;
    }
}

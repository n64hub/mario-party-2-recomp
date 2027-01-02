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
// own already. A scene drawn at 4:3 (board_back.c) starts none, so its 3D stays inside 4:3, and overlay 0x48's camera, 8
// pixels inside the screen at each side, is drawn to the screen's edges, by camera_view.c while its scene is drawn at
// 4:3 and as the whole screen in a wide window (wide_inset). A view of a scene drawn at 4:3
// whose side is cut exactly OVERSCAN in from the screen's, where the game cuts its cameras' outer sides (x 8, 312), is
// drawn to the screen's side instead, as camera_view.c draws a camera cut OVERSCAN in all round in a 4:3 scene: what a
// TV hid there, a wide window shows beside 4:3's edge, and the 3D ended 8 pixels short of it, dark strips beside it.
// Dungeon Dash's right half starts its pass with no triangle of no area under the whole screen's scissor
// (camera_view.c's split_whole; camera_view_split_right_bare, set in widescreen_overlay), and so does its right piece
// as it slides in from the screen's right side with the chain (SPLIT_BARE_SLIDING): with one, RT64 textured the
// half's Thwomps with what the frame drew before them, hollow blocks in stone, fire and pink specks, and dark rings
// while the chain slid in.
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
//
// A picture the game draws as rectangles across the screen RT64 stretches over the window by itself. Where its art
// stops short of the screen's sides, hidden at 4:3 by what the game draws over its ends, it is drawn from its art's
// ends instead: Look Away's rainbow (widescreen_look_away_rainbow). Where what it cuts out of such a picture has to stay
// over the 3D, the cut is brought in by as much as the picture is stretched: the ending's curtain call's spotlights
// (widescreen_curtain_call_mask).

#include "patches.h"

void widescreen_cutters_reset(void);
#include "rt64_extended_gbi.h"
#include "../lib/mario-party-engine/patches/camera_view.h"
#include "../lib/mario-party-engine/patches/board_back.h"

// stage_curtains.c's: the scene that starts has the red curtains at a wide window's sides, or not.
void stage_curtains_hang(s32 curtains);

// What a 4:3 scene has at the window's sides (the engine's recomp_hud_picture_sides): black, or a picture as wide as
// the screen with its edges carried out to the window's.
void recomp_hud_picture_sides(s32 sides);
#define SIDES_BLACK 0
#define SIDES_CARRIED 1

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

// The widest the scene playing is zoomed to fill, its width over its height (zoomed_scenes, below), 0 for none.
static f32 scene_zoomed = 0.0f;
// The line of the 4:3 screen the scene playing is zoomed about (zoomed_scenes' centre), the middle for none.
static s32 scene_centre = SCREEN_HEIGHT / 2;

// The window's own shape, for what only draws (a picture's sides, the HUD); what stays in the game's memory reads
// play_aspect_ratio (frame_facts.c's: the match's agreed shape in online play, the window's out of one).
f32 mp_aspect_ratio(void);
f32 mp_hud_share(void);
f32 play_aspect_ratio(void);
// A stage model widened for the shape the game plays by (lib/mario-party-engine's board_back.c), its scale in x: its
// vertices stay in the game's memory, so every window of a match widens it alike.
static f32 stage_widened(f32 widest) { return board_back_stage_widened_at(widest, play_aspect_ratio()); }
void recomp_hud_sprite_zoom(void* sprite, f32 zoom);
void recomp_hud_scene_zoom(f32 widest);
void recomp_hud_scene_pattern(s32 width);
void scene_patches_overlay(s32 overlay);
void recomp_hud_scene_centre(s32 line);
void recomp_hud_scene_sides(s32 mirror, s32 floor_top, const s32* floor_rows, Gfx* floor_lists);
void recomp_hud_panels_kept(s32 on);
void rakin_em_in_sides(void);
// The sprite groups' addresses, by group: a group's sprites' addresses from 0xC.
extern u8* D_800FA1B0_FADB0[];

// How much further than the window's aspect asks the zoomed scene is zoomed, for its picture to reach the screen's
// sides (widescreen_lumberjacks_bank), 1 for no further; widescreen_overlay sets it back to 1.
static f32 scene_closer = 1.0f;

// How much the zoomed scene is zoomed: as much as the shape the game plays by is wider than 4:3 (the match's in online
// play, so every window's game moves its camera and text alike; a narrower window crops more of it), up to its widest
// (zoomed_scenes), and as much further as its picture needs (scene_closer).
static f32 scene_zoom(void) {
    f32 widest = play_aspect_ratio();

    if (scene_zoomed <= 0.0f) {
        return 1.0f;
    }
    if (widest > scene_zoomed) {
        widest = scene_zoomed;
    }
    return ((widest > 4.0f / 3.0f) ? widest / (4.0f / 3.0f) : 1.0f) * scene_closer;
}

// The most the bank zooms the scene further (scene_closer): the right pair's close-up needs 1.09.
#define BANK_CLOSER_MOST 1.2f

// How far past the screen's sides the bank is zoomed to, in the game's pixels: its picture's drawn edge stops about half
// a pixel short of where its place and size put it, which left a column of the window's black, a few pixels wide.
#define BANK_PAST_SIDES 1.0f

// The bank, from us.toml's hook in the function that runs its object each frame
// (func_80104B5C_269B0C_LooneyLumberjacks), just after the game placed and sized it for the frame by its camera
// (SprPosPerspectiveSet), its sprite group's index: its sprite zoomed as the 3D is (lib/mario-party-engine's
// recomp_hud_sprite_zoom), on top of the scale the game zooms it out from as the minigame opens, which the camera
// follows. The sprite, a picture of the screen's size, is drawn about its place (0x48, 0x4C) at its scale (0x50, 0x54)
// times the camera's (0x60, 0x64). In the winners' close-up the camera grows it 1.77 times about where it puts the
// world's middle, x 25 for the pair on the right, so the game's own bank ends at x 307.5, short of the screen's right
// edge, and its 4:3 picture is black past that (a TV's overscan hid it); zoomed to a 2340x1234 window's sides, that was
// the window's right 95 pixels. So the scene is zoomed as much further as the bank needs to reach the screen's sides
// (scene_closer), and a pixel past them (BANK_PAST_SIDES), its 3D with it, about the screen's middle, which cuts the
// close-up's top and bottom a little more.
void widescreen_lumberjacks_bank(s32 index) {
    u8* group = D_800FA1B0_FADB0[index];
    u8* sprite;
    f32 middle = SCREEN_WIDTH / 2.0f;
    f32 reach = middle + BANK_PAST_SIDES;
    f32 at, half, left, right;

    if ((scene_zoomed <= 0.0f) || (group == NULL)) {
        return;
    }
    sprite = ((u8**)(group + 0xC))[0];
    at = *(f32*)(sprite + 0x48);
    half = middle * *(f32*)(sprite + 0x50) * *(f32*)(sprite + 0x60);
    // How far its left and right edges are from the screen's middle.
    left = middle - (at - half);
    right = at + half - middle;
    scene_closer = 1.0f;
    if ((left > 0.0f) && (right > 0.0f)) {
        if (reach > left * scene_closer) {
            scene_closer = reach / left;
        }
        if (reach > right * scene_closer) {
            scene_closer = reach / right;
        }
        if (scene_closer > BANK_CLOSER_MOST) {
            scene_closer = BANK_CLOSER_MOST;
        }
    }
    recomp_hud_sprite_zoom(sprite, scene_zoom());
}

void mp_model_camera(s32 camera, Mtx* view, Mtx* projection);
// Whether the camera last set up cut to another shot, asked with 1 (a picture behind it that moved on, cutting nothing).
s32 mp_model_camera_backdrop(s32 panned);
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

// Psychic Safari's camera (overlay 0x48, a board's duel), cut OVERSCAN inside the screen on all four sides, over a
// viewport of the whole screen. A TV's overscan hid the 8 pixels, and the engine draws such a camera to the screen's
// edges while the scene is drawn at 4:3 (camera_view.c's INSET); in a wide window the scene isn't (duel_sides.c), and
// its 3D stopped 8 of 4:3's pixels short of the picture's edges, all round. It is cut as the whole screen instead.
#define PSYCHIC_SAFARI 0x48
s32 widescreen_current_overlay(void);
static s32 wide_inset(Camera* camera) {
    return (widescreen_current_overlay() == PSYCHIC_SAFARI) && !board_back_4x3() &&
           (fixed(camera->scissor[0]) == OVERSCAN * 4) &&
           (fixed(camera->scissor[1]) == OVERSCAN * 4) &&
           (fixed(camera->scissor[2]) == (SCREEN_WIDTH - OVERSCAN) * 4) &&
           (fixed(camera->scissor[3]) == (SCREEN_HEIGHT - OVERSCAN) * 4);
}

static s32 widened(Camera* camera) {
    s32 left = fixed(camera->scissor[0]);
    s32 right = fixed(camera->scissor[2]);

    return wide_inset(camera) || (!((left | right) & 3) && camera_view_widened(left >> 2, right >> 2));
}

// The margin a scene draws all its views inside, in pixels at each side of the screen, black where a TV's overscan hid
// it (widescreen_overlay): Shell Shocked's (overlay 0x22), 24, its four quarters x 24 to 159 and 161 to 296, and the
// winner's view, grown over the others as it ends, to 26 or 24 to 296. 0 in any other scene.
#define SHELL_SHOCKED_MARGIN 24
static s32 scene_margin = 0;
// Whether the scene splits the screen at its middle into views side by side (widescreen_overlay): two, each a team's,
// its cameras' scissors x 0 to 160 and 160 to 320, Filet Relay's (overlay 0x16) and Dungeon Dash's (0x1F), or 0 to 144
// and 176 to 320, Handcar Havoc's (0x1A, scene_split_strip), or four quarters of 160x120, each a player's, Face Lift's
// (0x21), Tipsy Tourney's (0x2C) and Tile Driver's (0x37), whose fifth camera draws the grass and the rope behind them
// across the whole window. What the game draws over the line between them, Filet Relay's meter column, Dungeon Dash's
// chain, Handcar Havoc's track, Face Lift's pipes, Tipsy Tourney's line of stars and Tile Driver's rope, stays in the
// middle; Dungeon Dash's chain, sliding in to it, stays on its right view's edge (us.toml's mp_hud_split_group).
// Tile Driver's quarters not named here were drawn as wide only by an RT64 that judges each one's pass by its own
// scissor, as wide for its height as the screen, as this game's build has it; one that judges it by the whole screen
// (RT64_PARTIAL_SCREEN_PAIRS, Mario Party 3's and Mario Party Trinity's builds) kept them in 4:3 and cut the boards at
// its sides as the views close in at the end (mario-party-trinity-recomp#371).
// Dungeon Dash's right view draws no triangle of no area in its pass (the engine's camera_view_split_right_bare), nor
// while it slides in from the screen's right side (SPLIT_BARE_SLIDING): with one, its Thwomps were hollow blocks with a
// round hole through each, textured in turn with stone, fire and dark specks of pink, only the left view's whole, and
// dark rings as the chain slid in.
static s32 scene_split = FALSE;
// Whether those views' outer edges are cut OVERSCAN in from the screen's, each on a viewport centred in the quarter of
// the screen (widescreen_overlay): Tipsy Tourney's four quarters (overlay 0x2C), x 8 to 160 and 160 to 312, y 8 to 120
// and 120 to 232. A wide window has those edges at its own sides, top and bottom, the starry picture behind them out to
// there too; at 4:3 the sides are the screen's, and the top and bottom the game's.
static s32 scene_split_cut = FALSE;
// How far from the screen's middle those views' inner edges are, in pixels, where a strip as wide as the screen's own
// is drawn between them (widescreen_overlay), 0 where they meet: Handcar Havoc's 16, the track with the teams' places
// on it, x 144 to 176. The engine draws an inner edge as much further from the window's centre as the window is wider
// than 4:3, and the strip stays the game's width, so a band of the frame's clear, sky, stood between it and each view.
#define HANDCAR_STRIP 16
static s32 scene_split_strip = 0;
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
        // An edge beside a strip as far from the middle as is drawn at the strip's side, or less than a pixel under it.
        if (scene_split_strip > 0) {
            s32 strip = (s32)(scene_split_strip / (1.0f + camera_view_split_x(SCREEN_WIDTH / 2 + 1, 0.0f)));

            if (*right == SCREEN_WIDTH / 2 - scene_split_strip) {
                *right = SCREEN_WIDTH / 2 - strip;
            }
            if (*left == SCREEN_WIDTH / 2 + scene_split_strip) {
                *left = SCREEN_WIDTH / 2 + strip;
            }
        }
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
// edge still at the screen's middle, and goes back to the game's place and size where the half does. The sprite stays
// in the game's memory, so it reaches the side of the shape the game plays by (play_aspect_ratio: in online play the
// match's, the widest window in it): a narrower window in the match shows it to its own side, its halves inside it, and
// every PC's sprite is the same.
#define HAZE_FRAME 32.0f
extern void SprPosSet(s16 group, s16 index, s16 x, s16 y);
extern void SprScaleSet(s16 group, s16 index, f32 x, f32 y);

void widescreen_dash_haze(u8* object) {
    s32 side = object[0x4D];
    s16 sprite = ((s16*)0x8010B2B2)[side];
    s32 out = 0;

    if (scene_split && !board_back_4x3() && (play_aspect_ratio() > 4.0f / 3.0f + 0.01f)) {
        out = (s32)(SCREEN_HEIGHT / 2 * play_aspect_ratio() - SCREEN_WIDTH / 2 + 0.999f);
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
// with black past them. At 2D Backgrounds' Zoom to Fill it is zoomed about the screen's middle until it reaches the
// window's sides, as a map behind a menu is (background.c's zoom_to_fill), its top and bottom cut as much, by the
// engine (recomp_hud_backdrop_zoom); the 3D in front of it, the rainbow, the towers and the players, keeps its size.
// At Original (4:3) its sides don't meet each other and nothing in it stands out, so past 4:3 the whole picture is
// turned back at each side, as in a mirror, and again at each of its sides further out.
void recomp_hud_backdrop_zoom(Gfx** gfx, Gfx* start);

static void picture_zoomed(void) {
    Gfx* start = picture_start;
    s32 count = PICTURE_GFX - start;
    s32 i;

    picture_start = NULL;
    if ((start == NULL) || (count <= 0) || board_back_4x3() || (mp_aspect_ratio() <= 4.0f / 3.0f + 0.01f)) {
        return;
    }
    // Its strips stop a pixel short of the screen's right (x 0 to 319), carried to it as picture_copied carries
    // them, so the zoomed picture has no line of black at its right side.
    for (i = 0; i < count; i++) {
        if (((start[i].words.w0 >> 24) == GFX_TEXRECT) &&
            (((start[i].words.w0 >> 12) & 0xFFF) == (SCREEN_WIDTH - 1) * 4)) {
            start[i].words.w0 = (start[i].words.w0 & 0xFF000FFF) | ((u32)(SCREEN_WIDTH * 4) << 12);
        }
    }
    recomp_hud_backdrop_zoom(&PICTURE_GFX, start);
}

void widescreen_rainbow_sky(void) {
    if (recomp_bg_zoom_2d()) {
        picture_zoomed();
        return;
    }
    picture_mirrored(SCREEN_WIDTH);
}

// Look Away's rainbow (overlay 0x13, file 0x230001, a CI8 picture 320 by 48), drawn by its model's callback
// func_80102FD8_167D78_LookAway as twelve rectangles of 4 rows each from x 0 to 320, at y 96 to 144: RT64 stretches
// them over the window, as a rectangle reaching the scissor's right edge. The arch's art spans columns 14 to 305 only,
// its ends slanting in to columns 22 and 297 at its bottom row; at 4:3 the clouds the game draws over them hide them
// (and a TV's overscan the columns beside them), but those clouds stay in 4:3's middle, and a wide window showed the
// arch end short of its sides, about 14 of every 320 pixels in, where the curved horizon behind it went on to the edges.
// In a window wider than 4:3 its rectangles draw columns 22 to 298 over the 320 instead, so every band of the arch
// reaches the window's sides, 1.16 times as wide; at 4:3, or in a scene drawn at 4:3, they draw the game's. The
// picture's last row is empty, and the last rectangle's samples below it read past the picture (into its palette), a
// line of coloured specks the clouds hid at 4:3, so that rectangle then stops a row short, above it.
#define LOOK_AWAY_RAINBOW_LEFT 22
#define LOOK_AWAY_RAINBOW_COLUMNS (SCREEN_WIDTH - 2 * LOOK_AWAY_RAINBOW_LEFT)
static Gfx* look_away_rainbow_start;

// From us.toml's hook as the callback starts, with where it writes its display list's pointer.
void widescreen_look_away_start(Gfx** gfx) {
    look_away_rainbow_start = *gfx;
}

// From us.toml's hook after the callback has written its last rectangle and its display list's pointer.
void widescreen_look_away_rainbow(Gfx** gfx) {
    Gfx* start = look_away_rainbow_start;
    s32 count = *gfx - start;
    s32 last = -1;
    s32 i;

    look_away_rainbow_start = NULL;
    if ((start == NULL) || (count <= 0) || (count > PICTURE_COMMANDS) || board_back_4x3() ||
        (mp_aspect_ratio() <= 4.0f / 3.0f + 0.01f)) {
        return;
    }
    for (i = 0; i + 2 < count; i++) {
        if (((start[i].words.w0 >> 24) != GFX_TEXRECT) || ((start[i + 1].words.w0 >> 24) != GFX_RDPHALF_1) ||
            ((start[i + 2].words.w0 >> 24) != GFX_RDPHALF_2)) {
            continue;
        }
        // s in 10.5 fixed point, its step in 5.10.
        start[i + 1].words.w1 = ((u32)(LOOK_AWAY_RAINBOW_LEFT << 5) << 16) | (start[i + 1].words.w1 & 0xFFFF);
        start[i + 2].words.w1 = ((u32)((LOOK_AWAY_RAINBOW_COLUMNS << 10) / SCREEN_WIDTH) << 16) |
                                (start[i + 2].words.w1 & 0xFFFF);
        // Its bottom edge (10.2, exclusive) in w0's low 12 bits, its top in w1's.
        if ((last < 0) || ((start[i].words.w0 & 0xFFF) > (start[last].words.w0 & 0xFFF))) {
            last = i;
        }
        i += 2;
    }
    if ((last >= 0) && ((start[last].words.w0 & 0xFFF) - (start[last].words.w1 & 0xFFF) > 4)) {
        start[last].words.w0 -= 4;
    }
}

s32 widescreen_current_overlay(void);

// Sneak 'n' Snore (overlay 0x32), zoomed in to reach a 16:9 window's sides. Its room's outer wall ends at 1.45 wide
// (short_scenes), black past it, so a 16:9 window showed bars at its sides; zoomed in 16:9 / 1.45 = 1.23 times, the
// widest moved out by as much, the 3D fills the window and its ceiling and floor are what is cut. During play, the
// camera looks 25 degrees down at the room and the players in its doorways, so the zoom is about the screen's middle,
// trimming 9% above and below. As the minigame ends, its FINISH dolly levels the view (row 1 of its view matrix from
// 0.42 deep to 0) for the winner's pose, the winner from line 0.16 of the screen (Yoshi's head) to 0.92 (Luigi's
// kick): the zoom's centre moves with the pitch to line 156 (0.65), which shows lines 0.12 to 0.94, the winner whole.
// The WON! text is HUD, not zoomed. At 2D Backgrounds' Original, the game's 1.45 and its bars.
#define SNORE_OVERLAY 0x32
#define SNORE_WIDEST 1.45f
#define SNORE_FILLS (16.0f / 9.0f)
#define SNORE_END_CENTRE 156
#define SNORE_PLAY_PITCH 0.4226f

// An element (row * 4 + column) of a matrix in the game's fixed point: its whole parts first, then its fractions.
static f32 mtx_element(Mtx* mtx, s32 i) {
    s16* whole = (s16*)mtx;
    u16* fraction = (u16*)mtx + 16;

    return (f32)(s32)(((u32)(u16)whole[i] << 16) | fraction[i]) / 65536.0f;
}

// How much further Sneak 'n' Snore's scene is zoomed, 1 for not (or another scene); its widest set to match.
static f32 snore_zoom(void) {
    f32 aspect = play_aspect_ratio();
    f32 zoom = 1.0f;

    if (widescreen_current_overlay() != SNORE_OVERLAY) {
        return 1.0f;
    }
    if (aspect > SNORE_FILLS) {
        aspect = SNORE_FILLS;
    }
    if (recomp_bg_zoom_2d() && (aspect > SNORE_WIDEST)) {
        zoom = aspect / SNORE_WIDEST;
    }
    board_back_scene_widest(SNORE_WIDEST * zoom);
    return zoom;
}

// The line Sneak 'n' Snore's zoom is about: the middle while its view looks down at the room, line 156 as it levels.
static s32 snore_centre(Mtx* view) {
    f32 pitch = mtx_element(view, 6) / SNORE_PLAY_PITCH;

    if (pitch < 0.0f) {
        pitch = -pitch;
    }
    if (pitch > 1.0f) {
        pitch = 1.0f;
    }
    return (s32)(SNORE_END_CENTRE + (SCREEN_HEIGHT / 2 - SNORE_END_CENTRE) * pitch + 0.5f);
}

RECOMP_PATCH void func_800204C0_210C0(s16 index, Gfx** gfx) {
    Camera* camera = &D_800C9B80_CA780[index];
    CameraMatrices* matrices = &camera->matrices[D_800FFFD6_100BD6];
    Vp* viewport = &camera->viewports[D_800FFFD6_100BD6];
    s32 left, right, view, stacked[4];
    f32 zoom = scene_zoom();
    s32 centre = scene_centre;
    f32 snore = snore_zoom();

    if (snore > 1.0f) {
        zoom *= snore;
        centre = snore_centre(&matrices->modelview);
    }

    // @recomp The scene's 3D zoomed as it is (scene_zoom) about the
    // screen's middle (across; down, the line its picture is, scene_centre), as the bank is: its viewport's middle too, which Looney Lumberjacks' winners' close-up moves
    // onto them (x 277, y 65 for two at the left), so the window shows what the game shows at 4:3 and no more.
    viewport->vp.vscale[0] = (s16)(camera->viewport_scale[0] * zoom);
    viewport->vp.vscale[1] = (s16)(camera->viewport_scale[1] * zoom);
    viewport->vp.vscale[2] = (s16)camera->viewport_scale[2];
    viewport->vp.vtrans[0] = (s16)(SCREEN_WIDTH * 2 + (camera->viewport_trans[0] - SCREEN_WIDTH * 2) * zoom);
    viewport->vp.vtrans[1] = (s16)(centre * 4 + (camera->viewport_trans[1] - centre * 4) * zoom);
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
    // @recomp A cut of the camera to another shot, neither its models nor its projection interpolated across it. A shot
    // has its own field of view: with the models alone cut, the frame between at Bowl Over's cut from the pins to the
    // bowler was drawn at the bowler's place and a zoom partway from the pins', the bowler smaller than in either shot.
    mp_model_camera(index, &matrices->modelview, &matrices->projection);
    if (mp_model_camera_backdrop(1)) {
        camera_view_cut();
    }
    camera_view_projection(gfx, index, viewport, camera->persp_norm, &matrices->projection, view);
    gSPMatrix((*gfx)++, (u32)&matrices->modelview + 0x80000000, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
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
    // @recomp The whole screen, or the border, to the window's edges; Psychic Safari's camera, cut inside the screen all
    // round (wide_inset) as the whole screen.
    if (wide_inset(camera)) {
        camera_view_scissor(gfx, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
        return;
    }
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
        // Its edges inside the screen where they land whether RT64 fits its pass or not, for the HUD placement
        // (camera_view_hud_share): as the winner's view of Shell Shocked grew, the one beside it stopped 24 pixels of
        // 1280 short of the line between them for one step of the game (n64hub/mario-party-trinity-recomp#978).
        camera_view_hud_share(mp_hud_share());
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
// - 0x70, a board's results after each minigame: the board dimmed behind the table is a map of the screen's size
//   (func_801042D8_410738_Results), which the engine judges 4:3 by its edges each frame; it is 4:3 by its overlay too,
//   so nothing the HUD aligns to the window's edges is drawn over the black at its sides in any frame. At 2D Backgrounds'
//   Zoom to Fill the map is zoomed to the window's sides (background.c's zoom_to_fill), and the overlay is wide.
// - 0x57, the boot's logos (Nintendo 64, Nintendo, Hudson): each a 2D picture of the screen's size on black, which a
//   wide window stretched to its width.
static const u8 overlays_4x3[] = { 0x57, 0x70 };

// The minigames the game draws at 4:3 whose picture is a 2D picture of the screen's size, the players' 3D placed on it,
// and whose sides don't go on from each other: carried past 4:3 it would take art the game doesn't have, and stretched
// it slid out from under the 3D. At 2D Backgrounds' Zoom to Fill the picture and the 3D are zoomed together about the
// screen's centre until they reach the window's sides, the top and bottom cut, up to the widest each is drawn, past
// which the window is black beside it (board_back_scene_widest): the picture by lib/mario-party-engine's
// recomp_hud_scene_zoom, which zooms every sprite as wide as the screen, or by recomp_hud_sprite_zoom where it is
// narrower, the 3D by the camera's viewport (func_800204C0_210C0). A piece of the picture the game draws over the 3D
// is zoomed by a hook: a sprite by us.toml's SprDisp hook (widescreen_scene_piece), and what a function draws in its
// own rectangles by the engine's mp_hud_zoomed_picture_start and mp_hud_zoomed_picture_end around it. At Original
// each is drawn at 4:3, as overlays_4x3's are. The widest is where what must stay in view (the HUD, the scores, the
// players at the edges of their play) is still in view at the top and bottom:
// - 0x35, Looney Lumberjacks: its river bank, a sprite of the screen's size (file 0x450009,
//   func_80104A40_2699F0_LooneyLumberjacks) the players' 3D and their logs stand on, has a tree at its left edge and
//   the cabin at its right, and nothing past them; 2.0, where the players' feet still show at the bottom. The bank is
//   scaled as the minigame opens, so it is zoomed by its own hook (widescreen_lumberjacks_bank), which zooms the scene
//   further where the winners' close-up leaves the bank short of the screen's sides, a 4:3 window's too.
// - 0x18, Toad Bandstand: the stage; 2.0, the flowers' petals cut at the top, their faces and the players in view.
// - 0x1D, Speed Hockey: the rink, the ice and its lines, its walls and the sockets of each team's score lights, one
//   picture (file 0x2D0003) func_8007A7FC_7B3FC draws in its own rectangles, which the engine's mp_hud_picture_start
//   and mp_hud_picture_end (us.toml's hooks) zoom with the scene; 1.55, where the lights along the top wall are still
//   in view. Its walls inside the rink, the strip along its bottom and the lit lights, sprites drawn over
//   the 3D, are zoomed with it (widescreen_scene_piece). Past 1.55 the window isn't black: the stadium's brick walls at
//   the picture's sides, columns of slanted bricks 7 pixels wide from its top to its bottom, go on to the window's
//   sides (scene_patterns, below).
// - 0x24, Toad in the Box: the stage, its curtains and its floor, with the boxes and the players in front of it and
//   the sky's clouds and star pieces behind it past its sides; 1.5, where the stage's picture ends. The picture is
//   drawn in rectangles of its own by func_801097C4_1EF974_ToadInTheBox (the whole stage, then its top again as its
//   lights blink) and zoomed by its hooks in us.toml; unzoomed, it stayed 4:3 while the 3D grew past it to the sky.
//   The light that function lays over a player's column, a rectangle the game fills, is zoomed with them about the
//   screen's centre (widescreen_toad_box_column); the dim over the whole screen as it opens reaches the scene's sides
//   unzoomed, and the dim beside the winner's light at its end is drawn to them (widescreen_toad_box_sides). Zoomed
//   further, to a 1.9 window's sides, the players at the floor's front lost their legs. Past 1.5 the window isn't
//   black: the curtains at the picture's sides, their folds 19 pixels apart, go on to the window's sides
//   (scene_patterns, below) as in a mirror, as does the drape above them, and the floor's checker below goes on
//   square by square (toad_box_floor, #354).
// - 0x36, Dizzy Dancing: the music box, its lid, candles and tempo slider and the clouds the record spins over, one
//   picture with a dark disc painted under the 3D record, which a stretch widened to an oval around the record;
//   1.8, where the players at the clouds' near edge are still in view. The box's front, the picture's bottom third
//   drawn again over the 3D by func_8010311C_2707FC_DizzyDancing, is zoomed by its hooks in us.toml. Past 1.8 the
//   box's gold edge and the parquet it stands on go on to the window's sides (dizzy_dancing_sides.c), so its scene is
//   drawn to them (widest 0, as a pattern's) and no black is drawn beside it.
// - 0x38, Quicksand Cache: the rock ring around the sand; 1.6, where a player at the pit's near edge is still in view.
//   Its rock is a 3D wall, carried on up and out past 1.6 to the window's sides (widescreen_cave_wall), so its scene
//   is drawn to them (widest 0, as a pattern's) and no black is drawn beside it.
// - 0x53, a Bowser Space (his roulette and its events, Bowser's Multiplying Toads among them): Bowser's room, his stone
//   platform part of its picture (a map, background.c's zoom_to_fill), his 3D standing on it. Zoomed alone, the map
//   slid the platform down from under him and he hovered over a gap; 2.0, where his tallest pose (arms up, as he
//   cheers an event on) reaches the window's top.
// - 0x4F and 0x50, a board's ending (0x4F Western, Space and Pirate Land's, 0x50 Mystery, Horror and Bowser Land's):
//   Bowser, his Koopa and the winner before the board's places (the Bank, the treasure cave, the space domes), the
//   ground they stand on part of its picture (a map). Zoomed alone, the map slid the ground down from under them and
//   they hovered over it (#406); 2.0, as a Bowser Space. Their text boxes are the HUD's, drawn at 4:3 and not zoomed.
// - 0x40, Last 5 Turns, which a board's turn end calls five turns before the last: the land's Toad (Baby Bowser in
//   Bowser Land) and the guest who picks the winner (Koopa, Whomp, or Bowser in Bowser Land) on the land's stage, the
//   ground they stand on part of its picture (a map). Kept at 4:3 with the boards, it had black at a wide window's
//   sides; 2.0, as a board's ending. The text box is the HUD's, not zoomed. The players' places down the left, the
//   board's panels, go to the window's left edge, and stay at it as the one the guest picks rises to the top
//   (recomp_hud_panels_kept): eased into the 4:3 middle as a team row's would be, it slid away from their column.
// - 0x64 to 0x6C, Mini-Game Coaster's nine worlds: the track is part of the picture (a map), its spaces, the save
//   space's Toad and the cart in 3D on it. Zoomed alone, the map moved the track out from under them: they stood beside
//   the rails, small, and nearer the middle; 1.78 about line 100, where the cart on the first space at the top and the
//   lowest spaces are still in view. The world's name is
//   the HUD's, not zoomed, and so are the lives and the coins, at the window's sides (us.toml).
typedef struct {
    u8 overlay;
    f32 widest;
    // The line of the 4:3 screen it is zoomed about, 0 for the screen's middle (recomp_hud_scene_centre).
    s32 centre;
} ZoomedScene;

// The zoomed scenes whose picture has a pattern at its sides that goes on past the scene's widest to the window's
// sides, black no longer drawn there, and how wide it repeats in the screen's pixels: lib/mario-party-engine's
// recomp_hud_scene_pattern draws that much of each side of the picture, and of its pieces zoomed with it, again beside
// it as many times as reach the window's side. Speed Hockey's bricks, two of their columns (14), which its walls inside
// the rink, drawn over the picture's, line up with. Toad in the Box's curtains, one fold (19), each copy mirrored from
// the one before it (recomp_hud_scene_sides): copied as they are, the folds and the drape above them stepped at each
// copy's join. Its floor isn't copied but goes on as a checker (toad_box_floor).
typedef struct {
    u8 overlay;
    s32 width;
} ScenePattern;

static const ScenePattern scene_patterns[] = { { 0x1D, 14 }, { 0x24, 19 } };

// The minigames whose picture, a 2D picture of the screen's size, is held at its 4:3 size while their 3D goes to the
// window's sides at its own, blocks of the picture drawn again past its sides out to the window's by a table of the
// scene's (scene_patches.c, rakin_em_in.c): the engine's recomp_hud_scene_zoom at a widest of 4:3 itself, zoomed 1
// times, and recomp_hud_scene_patches. At 2D Backgrounds' Original each is drawn at 4:3, as overlays_4x3's are.
// - 0x03, Coffin Congestion: the stone room, the barred arch and the two lamps on its back wall, their flickering glow
//   three 3D quads in front of them; a wall of the room's stones goes on into shadow. Zoomed 1.33 times in a 16:9 window
//   it lost the lamps' tops, the arch's top and the lower coffins' feet, and it was black past 2.0
//   (n64hub/mario-party-trinity-recomp#1145, as the next two).
// - 0x05, Give Me a Brake! (Western Land's item minigame): its desert, drawn in rectangles of its own by
//   func_80107608_1045E8_GiveMeABrake (us.toml's hooks). Zoomed to 1.45, as its ring of carts fills the screen's height,
//   it lost the fence's top and the cactus at the bottom, with black beside it in a 16:9 window.
// - 0x06, Mallet-Go-Round (the decomp's MalletGoRound): the ruins around the ring of block stacks, drawn in rectangles
//   of its own by func_80104BC8_108388_MalletGoRound (us.toml's hooks). Zoomed to 1.7 it lost the ruins' top and the
//   stairs and the bush at the bottom, with a thin line of black beside it in a 16:9 window.
// - 0x07, Grab Bag: the six-sided ring in a crowd of Shy Guys, drawn in rectangles of its own
//   (func_80104D8C_10E39C_GrabBag, us.toml), its front rows again over the players.
// - 0x0A, Rakin' 'em In (rakin_em_in.c): the trees' leaves, the hedge and the grass go on. Zoomed to 1.6 it lost the
//   crane's arms, the HUD's top and the near players' stumps, with black beside it in a wider window
//   (n64hub/mario-party-trinity-recomp#1037).
// - 0x0D, Hot Bob-omb: the ring in a crowd of Bob-ombs, and the black row of them along the bottom, over the players.
//   Left to fill the window, Grab Bag's and Hot Bob-omb's painting alone was stretched, its ring and its crowd 1.33 times
//   as wide at 16:9 and the players no wider, and the ring's edge was not where they stop
//   (n64hub/mario-party-trinity-recomp#1033). Zooming them, as zoomed_scenes are, would cut the players at the ring's
//   near edge.
// - 0x1B, Balloon Burst: Bowser's balloons, the platforms and their gauges, one picture func_8007A7FC_7B3FC draws in
//   its own rectangles (us.toml's hooks). Zoomed 1.78 times it lost the top of the sky, a full balloon's head with it,
//   and a window wider than that was black at its sides (n64hub/mario-party-trinity-recomp#1035).
// - 0x3C, Deep Sea Salvage: the sky, the sea and the reef far off. Zoomed 1.6 times it lost the clouds and the timer's
//   row of the sky at the top and the sea floor at the bottom, and was black past 1.6 (#1035). The cliffs at its sides,
//   3D, go on with it (widescreen_salvage_cliffs); the submarines stop where they do at 4:3.
static const u8 held_scenes[] = { 0x03, 0x05, 0x06, 0x07, 0x0A, 0x0D, 0x1B, 0x3C };

// Mallet-Go-Round's picture is 318 pixels by 238 from the screen's top left, black in the two rows under it and the two
// columns at its right: beside sides that reach the window's bottom that was a black line. Held at this width over its
// height, zoomed 1.02 times about the middle, it ends at the screen's bottom.
#define MALLET_GO_ROUND_WIDEST 1.36f

// Toad in the Box's floor, a checker in perspective, from its row 188 at the picture's sides (above, the curtains' hems)
// to the screen's bottom: for each row, in sixteenths of a pixel, where the square its first pixel is in ends and how
// wide the squares are there, and where the one its last pixel is in starts and how wide those are, for the engine to
// draw the squares on past the picture's sides (recomp_hud_scene_sides). Measured off the picture to row 226, the last
// in view in a window of 1.9; further down, and the widths, from where its squares' edges lie along those rows (each
// side's own, x = 159 + w (y - 87) for each whole w). Copied as the curtains are, the squares of a row were as wide as
// a curtain's fold and stepped as a sawtooth (#354).
#define TOAD_BOX_FLOOR_TOP 188
static const s32 toad_box_floor[SCREEN_HEIGHT - TOAD_BOX_FLOOR_TOP][4] = {
{ 352, 544, 4752, 554 }, // 188
    { 339, 550, 4768, 559 }, // 189
    { 304, 555, 4806, 565 }, // 190
    { 288, 560, 4816, 570 }, // 191
    { 275, 566, 4864, 576 }, // 192
    { 254, 571, 4872, 581 }, // 193
    { 232, 577, 4894, 587 }, // 194
    { 211, 582, 4916, 592 }, // 195
    { 189, 587, 4938, 597 }, // 196
    { 168, 593, 4960, 603 }, // 197
    { 146, 598, 4982, 608 }, // 198
    { 125, 603, 5004, 614 }, // 199
    { 104, 609, 5026, 619 }, // 200
    { 82, 614, 5048, 625 }, // 201
    { 61, 619, 5070, 630 }, // 202
    { 39, 625, 5091, 636 }, // 203
    { 640, 630, 4472, 641 }, // 204
    { 632, 636, 4488, 647 }, // 205
    { 616, 641, 4505, 652 }, // 206
    { 600, 646, 4521, 658 }, // 207
    { 584, 652, 4538, 663 }, // 208
    { 567, 657, 4554, 669 }, // 209
    { 551, 662, 4571, 674 }, // 210
    { 544, 668, 4587, 680 }, // 211
    { 519, 673, 4604, 685 }, // 212
    { 503, 678, 4620, 691 }, // 213
    { 487, 684, 4636, 696 }, // 214
    { 471, 689, 4653, 702 }, // 215
    { 455, 695, 4669, 707 }, // 216
    { 439, 700, 4686, 713 }, // 217
    { 423, 705, 4702, 718 }, // 218
    { 407, 711, 4719, 724 }, // 219
    { 390, 716, 4735, 729 }, // 220
    { 374, 721, 4752, 735 }, // 221
    { 358, 727, 4768, 740 }, // 222
    { 342, 732, 4784, 745 }, // 223
    { 326, 737, 4801, 751 }, // 224
    { 310, 743, 4817, 756 }, // 225
    { 294, 748, 4834, 762 }, // 226
    { 278, 754, 4850, 767 }, // 227
    { 262, 759, 4867, 773 }, // 228
    { 246, 764, 4883, 778 }, // 229
    { 230, 770, 4900, 784 }, // 230
    { 213, 775, 4916, 789 }, // 231
    { 197, 780, 4932, 795 }, // 232
    { 181, 786, 4949, 800 }, // 233
    { 165, 791, 4965, 806 }, // 234
    { 149, 796, 4982, 811 }, // 235
    { 133, 802, 4998, 817 }, // 236
    { 117, 807, 5015, 822 }, // 237
    { 101, 813, 5031, 828 }, // 238
    { 85, 818, 5048, 833 }, // 239
};
// The lists the engine draws the floor's pieces in, as many and as long as it takes them (FLOOR_LISTS, FLOOR_COMMANDS).
static Gfx toad_box_floor_lists[4][1024];

static const ZoomedScene zoomed_scenes[] = {
    { 0x18, 2.0f },  { 0x1D, 1.55f }, { 0x24, 1.5f },
    { 0x35, 2.0f },  { 0x36, 1.8f },  { 0x38, 1.6f },
    { 0x40, 2.0f },  { 0x4F, 2.0f },  { 0x50, 2.0f },  { 0x53, 2.0f },
    { 0x64, 1.78f, 100 }, { 0x65, 1.78f, 100 }, { 0x66, 1.78f, 100 },
    { 0x67, 1.78f, 100 }, { 0x68, 1.78f, 100 }, { 0x69, 1.78f, 100 },
    { 0x6A, 1.78f, 100 }, { 0x6B, 1.78f, 100 }, { 0x6C, 1.78f, 100 },
};

// The minigames whose 3D ends short of a wide window's edges, and the widest each is drawn, its width over its height:
// where its stage ends at its narrowest across the minigame's play, at a 32:9 window. The engine draws one to the
// window's edges up to that width and black past it (board_back_scene_widest), the camera's view stopping there, so a
// window no wider shows it as before, and a wider one shows black bars rather than the frame's clear around the stage.
// - 0x02, Roll Out the Barrels: the side walls' outer edges, 2.1, past them the clear's teal.
// - 0x1E, Cake Factory: its conveyor belts' far ends, 1.95; its wall goes on past them (widescreen_cake_wall).
// - 0x23, Crazy Cutters: its paper and wire, sprites laid out to the window (crazy_cutters.c), as far as DispCheck
//   draws a sprite, 2.66.
// - 0x25, Mecha-Marathon: the grass field's edges, 2.05 (past its far edge, in the top left, the clear is the far
//   grass's colour, widescreen_mecha_marathon_clear).
// - 0x29, Totem Pole Pound: the canyon's rock walls, 1.8 (the right one's top, the left one's foot), widened past it as
//   it is made, the scene's widest with it from the minigame's load; the walls' feet and the ground's near corners
//   moved out past the window's bottom corners (widescreen_totem_canyon).
// - 0x31, Shy Guy Says: its near clouds, a flat picture widened to the window's edges up to 2.0, as far as they are
//   stretched (widescreen_shy_guy_clouds).
// - 0x32, Sneak 'n' Snore: the outer wall's bottom edge, 1.45, past it the clear's grey; zoomed in to reach a 16:9
//   window's sides (snore_zoom).
// - 0x3A, Torpedo Targets: the cave wall's ends behind the targets, 1.8, as a submarine near one turns the view to it.
typedef struct {
    u8 overlay;
    f32 widest;
} ShortScene;

// The minigames that draw pictures as wide as the screen in front of their widened 3D (recomp_hud_front_pictures):
// - 0x09, Bumper Balloon Cars, its arena and the front stands, and 0x20, Magnet Carta, its vault and the picture's
//   bottom over the carts: both at 4:3's size and whole, room_sides.c drawing more of the room past their sides.
// - 0x15, Lights Out, its room (a sprite behind the 3D) and the platform's front railing. Stretched across a 16:9
//   window the railing was wider than the room's 3D, a grey copy of it at 4:3's width showing through below it.
//   lights_out_walls.c draws more of the room's wall past its sides, and lights_out.c the dark, around the players'
//   lights, as wide as the window.
// - 0x17, Archer-ival, its yard (a sprite behind the 3D) and the bushes and brick wall the targets stand behind, drawn
//   over it at the same place: stretched, the yard would part from both. archer_ival_sides.c draws more of the yard
//   past its sides.
// - 0x23, Crazy Cutters, its barbed wire, a picture of the screen's size; stretched, its barbs and posts were wider
//   than they are; at its own width its bar goes on in pieces to the window's sides (crazy_cutters.c).
static s32 front_pictures(s32 overlay) {
    return (overlay == 0x09) || (overlay == 0x15) || (overlay == 0x17) || (overlay == 0x20) || (overlay == 0x23);
}

static const ShortScene short_scenes[] = {
    { 0x02, 2.1f }, { 0x1E, 1.95f }, { 0x23, 2.66f }, { 0x25, 2.05f },
    { 0x29, 1.8f }, { 0x31, 2.0f }, { 0x32, 1.45f }, { 0x3A, 1.8f },
};

// The overlay last loaded, which background.c's zoom_to_fill reads.
static s32 current_overlay = -1;

s32 widescreen_current_overlay(void) {
    return current_overlay;
}

// Whether a sprite of attribute attr (its 0x24) is a piece of the zoomed scene's picture drawn over its 3D, to be
// zoomed with it (us.toml's SprDisp hook, mp_hud_sprite_behind): Speed Hockey's walls inside its rink, the strip
// along its bottom and each team's lit score lights in their sockets, 0x1000 (func_8001AAAC_1B6AC sets every sprite
// the minigame makes to it), where the rest of its HUD is 0x1008.
s32 widescreen_scene_piece(u32 attr) {
    return (scene_zoomed > 0.0f) && (current_overlay == 0x1D) && ((attr & 0xFFFF) == 0x1000);
}

// How much the scene playing is zoomed whole (zoomed_scenes), 1 for not, which background.c's zoom_to_fill zooms its
// map by.
f32 widescreen_scene_zoom(void) {
    return scene_zoom();
}

// The line of the 4:3 screen the zoomed scene is zoomed about (zoomed_scenes' centre), which background.c's
// zoom_to_fill zooms its map about.
s32 widescreen_scene_centre(void) {
    return scene_centre;
}

// Toad in the Box's light over a player's column (func_801097C4_1EF974_ToadInTheBox), a G_FILLRECT 70 pixels wide
// over the stage, zoomed about the screen's centre as the stage and the players under it are: us.toml's hook, once
// the game has written the rectangle's first word (its lower right) at cmd and before it writes its second (its upper
// left), w1, which this returns zoomed. At the scene's widest, 1.5, the columns' edges stay inside 4:3's, the leftmost
// at 2.5; at 4:3, or at 2D Backgrounds' Original, it is the game's.
static u32 toad_box_edge(u32 word, f32 zoom) {
    s32 x = (s32)((word >> 14) & 0x3FF);
    s32 zoomed = (s32)(SCREEN_WIDTH / 2 + (x - SCREEN_WIDTH / 2) * zoom + 0.5f);

    if (zoomed < 0) {
        zoomed = 0;
    }
    if (zoomed > 0x3FF) {
        zoomed = 0x3FF;
    }
    return (word & ~(0x3FFU << 14)) | ((u32)zoomed << 14);
}

u32 widescreen_toad_box_column(u32* cmd, u32 w1) {
    f32 zoom = scene_zoom();

    if (zoom <= 1.0f) {
        return w1;
    }
    cmd[0] = toad_box_edge(cmd[0], zoom);
    return toad_box_edge(w1, zoom);
}

// Commands in a list of the dim beside the winner's light (widescreen_toad_box_sides): gEXEnable, gEXPushScissor,
// gEXSetScissor (2), then for each side gEXSetRectAlign (2) and its G_FILLRECT, then gEXSetRectAlign (2),
// gEXPopScissor and gSPEndDisplayList.
#define TOAD_BOX_SIDES_COMMANDS 15
static Gfx toad_box_sides_lists[FRAMES][TOAD_BOX_SIDES_COMMANDS];

// Toad in the Box's dim beside the winner's light (func_80109568_1EF718_ToadInTheBox): two G_FILLRECTs the game fills
// see-through black over the stage and the players as the winner is lit, one from the screen's left side to the left
// edge of the light over their column, one from its right edge to the screen's right side. us.toml's hook, once the
// game has written both at cmd, its place in the frame's display list, but for the second's last word, w1 (its upper
// left), which this returns. Where the scene is zoomed (scene_zoom) they go into a list of this frame's, called from
// cmd instead: their inner edges zoomed about the screen's centre as the light is (widescreen_toad_box_column), their
// outer edges aligned to the window's sides, under a scissor of them; the place of the second becomes a G_NOOP, and
// what this returns its w1. At their 4:3 places they stopped at 4:3's edges, the stage zoomed past them as bright as
// it was, a hard line down the window on each side, and they missed the zoomed light's edges (#354). In a window no
// wider than 4:3, or at 2D Backgrounds' Original, they are the game's.
u32 widescreen_toad_box_sides(Gfx* cmd, u32 w1) {
    f32 zoom = scene_zoom();
    Gfx* list;
    Gfx* gfx;
    u32 left_w0;
    u32 left_w1;
    u32 right_w0;

    if (zoom <= 1.0f) {
        return w1;
    }
    left_w0 = toad_box_edge(cmd[0].words.w0, zoom);
    left_w1 = cmd[0].words.w1;
    right_w0 = cmd[1].words.w0;
    w1 = toad_box_edge(w1, zoom);
    list = toad_box_sides_lists[D_800FFFD6_100BD6 & (FRAMES - 1)];
    gfx = list;
    gEXEnable(gfx++);
    gEXPushScissor(gfx++);
    gEXSetScissor(gfx++, G_SC_NON_INTERLACE, G_EX_ORIGIN_CENTER, G_EX_ORIGIN_CENTER, -SCREEN_WIDTH * 2, 0, SCREEN_WIDTH * 2, SCREEN_HEIGHT);
    gEXSetRectAlign(gfx++, G_EX_ORIGIN_CENTER, G_EX_ORIGIN_NONE, -SCREEN_WIDTH * 2 * 4, 0, 0, 0);
    gfx->words.w0 = left_w0;
    gfx->words.w1 = left_w1;
    gfx++;
    gEXSetRectAlign(gfx++, G_EX_ORIGIN_NONE, G_EX_ORIGIN_CENTER, 0, 0, SCREEN_WIDTH * 2 * 4, 0);
    gfx->words.w0 = right_w0;
    gfx->words.w1 = w1;
    gfx++;
    gEXSetRectAlign(gfx++, G_EX_ORIGIN_NONE, G_EX_ORIGIN_NONE, 0, 0, 0, 0);
    gEXPopScissor(gfx++);
    gSPEndDisplayList(gfx++);
    gSPDisplayList(&cmd[0], list);
    gDPNoOp(&cmd[1]);
    return 0;
}

static void tipsy_line_reset(void);
static void cake_items_reset(void);
static void sphinx_reset(void);
void widescreen_honeycomb_line(void);

// The scenes drawn at 4:3 whole, with dark blue stage curtains over the window's sides past it (stage_curtains.c): a picture
// made for 4:3, ending at its sides, with nothing at its top or bottom a zoom can cut. At 2D Backgrounds' Original the
// sides are black.
// - 0x04, Hammer Slammer (the space tower the players hit to launch their rockets): its space, planets and a comet, the
//   engine's tile background (map 0x3D), the tower's light at the top and the seesaw and the player at the bottom.
//   Zoomed to 1.55 it lost the light's tip and the space under the seesaw, with black beside it in a 16:9 window (Mario
//   Party Trinity #1099).
static const u8 curtain_scenes[] = { 0x04 };

void widescreen_overlay(s32 overlay) {
    f32 widest = 0.0f;
    s32 curtains = FALSE;
    s32 pattern;
    u32 i;

    current_overlay = overlay;
    widescreen_cutters_reset();
    face_lift_pipes_model = -1;
    picture_start = NULL;
    tipsy_line_reset();
    cake_items_reset();
    sphinx_reset();
    if (overlay == 0x2D) {
        widescreen_honeycomb_line();
    }

    for (i = 0; i < sizeof(overlays_4x3); i++) {
        if ((overlays_4x3[i] == overlay) && !((overlay == 0x70) && recomp_bg_zoom_2d())) {
            widest = 4.0f / 3.0f;
        }
    }
    for (i = 0; i < sizeof(curtain_scenes); i++) {
        if (curtain_scenes[i] == overlay) {
            widest = 4.0f / 3.0f;
            curtains = TRUE;
        }
    }
    scene_zoomed = 0.0f;
    scene_closer = 1.0f;
    scene_centre = SCREEN_HEIGHT / 2;
    for (i = 0; i < sizeof(zoomed_scenes) / sizeof(zoomed_scenes[0]); i++) {
        if (zoomed_scenes[i].overlay == overlay) {
            scene_zoomed = recomp_bg_zoom_2d() ? zoomed_scenes[i].widest : 0.0f;
            if (zoomed_scenes[i].centre > 0) {
                scene_centre = zoomed_scenes[i].centre;
            }
            widest = recomp_bg_zoom_2d() ? zoomed_scenes[i].widest : 4.0f / 3.0f;
        }
    }
    for (i = 0; i < sizeof(held_scenes); i++) {
        if (held_scenes[i] == overlay) {
            if (recomp_bg_zoom_2d()) {
                scene_zoomed = (overlay == 0x06) ? MALLET_GO_ROUND_WIDEST : 4.0f / 3.0f;
            } else {
                widest = 4.0f / 3.0f;
            }
        }
    }
    pattern = 0;
    for (i = 0; i < sizeof(scene_patterns) / sizeof(scene_patterns[0]); i++) {
        if ((scene_patterns[i].overlay == overlay) && (scene_zoomed > 0.0f)) {
            pattern = scene_patterns[i].width;
            widest = 0.0f;
        }
    }
    if (((overlay == 0x36) || (overlay == 0x38)) && (scene_zoomed > 0.0f)) {
        // The music box's floor and the cave's wall reach the window's sides (dizzy_dancing_sides.c,
        // widescreen_cave_wall).
        widest = 0.0f;
    }
    recomp_hud_sprite_zoom(NULL, 0.0f);
    recomp_hud_scene_zoom(scene_zoomed);
    recomp_hud_scene_pattern(pattern);
    if (scene_zoomed > 0.0f) {
        scene_patches_overlay(overlay);
    }
    recomp_hud_scene_centre(scene_centre);
    if ((overlay == 0x0A) && (scene_zoomed > 0.0f)) {
        rakin_em_in_sides();
    }
    recomp_hud_panels_kept(overlay == 0x40); // Last 5 Turns: the places down the left stay there (zoomed_scenes)
    if ((overlay == 0x24) && (pattern > 0)) {
        recomp_hud_scene_sides(TRUE, TOAD_BOX_FLOOR_TOP, &toad_box_floor[0][0], &toad_box_floor_lists[0][0]);
    }
    for (i = 0; i < sizeof(short_scenes) / sizeof(short_scenes[0]); i++) {
        if (short_scenes[i].overlay == overlay) {
            widest = short_scenes[i].widest;
        }
    }
    if (overlay == 0x29) {
        stage_widened(widest); // the canyon is widened as it is made (widescreen_totem_canyon)
    } else {
        board_back_scene_widest(widest);
    }
    scene_margin = (overlay == 0x22) ? SHELL_SHOCKED_MARGIN : 0;
    scene_split = (overlay == 0x16) || (overlay == 0x1A) || (overlay == 0x1F) || (overlay == 0x21) || (overlay == 0x2C) ||
                  (overlay == 0x37);
    camera_view_split_right_bare((overlay == 0x1F) ? SPLIT_BARE_SLIDING : 0);
    scene_split_cut = (overlay == 0x2C);
    scene_split_strip = (overlay == 0x1A) ? HANDCAR_STRIP : 0;
    scene_stacked = (overlay == 0x19) || (overlay == 0x1C) || (overlay == 0x3A);
    recomp_hud_front_pictures(front_pictures(overlay));
    // The cloth is read whatever 2D Backgrounds says, a setting of this PC's own, so the game's heap is the same on all.
    stage_curtains_hang(curtains);
    // A picture as wide as the screen in front of the scene goes on over the curtains.
    recomp_hud_picture_sides((curtains && recomp_bg_zoom_2d()) ? SIDES_CARRIED : SIDES_BLACK);
}

// The seas of short_scenes that are widened in x so that they reach a wide window's edges (lib/mario-party-engine's
// board_back_stage_widened, which moves the scene's widest out with them): a sea with nothing standing at its edges,
// which reads the same wider. A room's walls, a stage built for 4:3 and a painted backdrop keep their cap, but for the
// opening's theater (widescreen_theater_stage) and the ending's curtain call on the same set
// (widescreen_curtain_call_stage), whose curtains end in a plain colour and hide what is widened.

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
// 0x800FA656 as it starts (func_80102800_2111A0_BumperBalls); the snowy peak's mountains are a backdrop, and keep the
// cap, and the island's sea is a grid the game rewrites each frame, carried on past its edges instead
// (widescreen_bumper_sea).
void widescreen_bumper_lava(omObjData* stage) {
    D_800FC834_FD434[stage->model[1]].scale.x = stage_widened(1.65f);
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
    stage->scale.x = (play_aspect_ratio() <= 4.0f / 3.0f + 0.01f) ? 1.0f : stage_widened(1.3f);
}

// Hexagon Heat's lava (overlay 0x2E, file 0x3E0000), the stage's first model, the hexagons in it objects of their own:
// its far edge is as wide as 1.35 at its narrowest, and past it a window showed black corners beside the lava's near
// part. us.toml's hook calls this each frame as func_80104384_22FCF4_HexagonHeat starts, which both of the stage's
// frame functions (the opening's and the play's) call with the stage's object to scroll the lava's textures, and
// nothing writes the stage's scale. As Lava Tile Isle's, it takes the object's scale.
void widescreen_hexagon_lava(omObjData* stage) {
    stage->scale.x = (play_aspect_ratio() <= 4.0f / 3.0f + 0.01f) ? 1.0f : stage_widened(1.35f);
}

// Sky Pilots' sky (overlay 0x1C, file 0x2C0014), a flat picture twice as wide as it is high, one model for each of its two
// views (func_80107EAC_1B153C_SkyPilots makes them, their numbers bytes at 0x8010B354), which the game hangs 200 short of
// the camera's far end and turns with it each frame. The minigame turns the frame's clear off as it starts, the sky being
// all that is behind it, so past the sky's sides a wide window kept what earlier frames had drawn there: the start's
// roofs, clouds gone by and a trail of the progress bar's heads. The sky ends at 2.75 as the craft fly level and about
// 2.5 along a view's bottom with the camera looking down as far as it goes (20 degrees); the camera's roll in a turn, 5
// degrees or so, stays inside its top and bottom at 32:9. Its blue reads the same wider. Its own scale is widened, which
// nothing writes; us.toml's hook calls this each frame as the game places a view's sky.
#define SKY_PILOTS_SKY_MODELS 0x8010B354

void widescreen_sky_pilots_sky(s32 view) {
    D_800FC834_FD434[((u8*)SKY_PILOTS_SKY_MODELS)[view]].scale.x =
        (play_aspect_ratio() <= 4.0f / 3.0f + 0.01f) ? 1.0f : stage_widened(2.5f);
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
            (play_aspect_ratio() <= 4.0f / 3.0f + 0.01f) ? 1.0f : stage_widened(1.85f);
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
    s32 wide = play_aspect_ratio() > 4.0f / 3.0f + 0.01f;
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

// Bob-omb Barrage's field (overlay 0x12, file 0x220000), the first of the stage's 32 models
// (func_801036F0_161A10_BobOmbBarrage makes them): the ground, the pond's bank and its basin in one, 3992 wide (x -1996
// to 1996) and 3297 deep, its texture laid flat across it from side to side (s 0 to 2048). The pond's water is the
// third model, 1862 wide, and fills the basin to the bank. Seen from above at a slant, the field's sides run from its
// far corners, 1.28 wide at the screen's top, out to the screen's sides lower down, and a wide window showed black in
// the top corners past them. Its scale can't widen it: the bank went out with it and the water didn't, which left dry
// dirt at the pond's two sides. So its four corners, its only vertices at its sides, are moved out to three times as
// far (5988), their texture coordinates on at the same rate: the bank, the basin and the ground inside keep their
// places, and the sides are past a window as wide as 32:9 (3.8 wide at the top). The ground's texture (64 by 64, s 0
// to 2048 from side to side) is clamped, which drew its edge's texels out in streaks across what the ground gains, so
// it is mirrored in s instead, its seven tiles in the field's first display list (the first of the table of display
// lists at 0x3C of the model's data), the ground going on past each side as it looks beside it. The word at 0x2C is
// not that table but a block the load is done with: the table often goes in it after the load, but another model's
// data can too (a player's crash read that model's first word, 0x01100000, as the field's display list), so the table
// is the one at 0x3C, and it and its first list are walked only where they are in RDRAM. The corners are 18 of the
// model's vertices, found as Day at the Races' lawn's are and moved only where they are as the game loads them or as
// this leaves them; the tiles are changed only where they are the game's or this's. Both are back in a window no wider
// than 4:3, which shows the field as the game draws it (its texture coordinates there stay within the texture, where
// mirrored and clamped are the same). us.toml's hook calls this each frame as the stage's frame function starts
// (func_80103D58_162078_BobOmbBarrage), with the stage's object in a0.
#define BOMB_FIELD_VERTICES 279
#define BOMB_FIELD_SIDE 1996
#define BOMB_FIELD_WIDE (3 * BOMB_FIELD_SIDE)
#define BOMB_FIELD_FAR -1799
#define BOMB_FIELD_NEAR 1498

static const u8 bomb_field_corners[] = { 5, 6, 16, 17, 19, 24, 31, 32, 41, 44, 56, 57, 64, 67, 72, 76, 85, 86 };

#define BOMB_FIELD_CORNERS (sizeof(bomb_field_corners) / sizeof(bomb_field_corners[0]))

// The ground's tile: G_SETTILE of tile 0, CI 4-bit, 8 words a line, t clamped with a mask of 6, s's mode (bits 8 and
// 9) clamped (2) as the game has it or mirrored (1), with a mask of 6.
#define BOMB_GROUND_TILE_W0 0xF5400800u
#define BOMB_GROUND_TILE_W1 0x00098060u
#define BOMB_TILE_S_MODE 0x300u
#define BOMB_TILE_S_CLAMP 0x200u
#define BOMB_TILE_S_MIRROR 0x100u
// The field's first display list is 0x100 commands, to its G_ENDDL; a walk stops past this many.
#define BOMB_FIELD_COMMANDS 0x200

// The texture's s at x across the field, 0 at its left side and 2048 at its right.
static s16 bomb_field_s(s32 x) {
    return (s16)(1024 + x * 1024 / BOMB_FIELD_SIDE);
}

// Whether p is an address in RDRAM, below the patches' code, where a display list or its table can be.
static s32 bomb_field_in_rdram(void* p) {
    return ((u32)p >= 0x80000000u) && ((u32)p < 0x80800000u) && (((u32)p & 3) == 0);
}

// Whether v is one of the field's corners, at the game's place (side BOMB_FIELD_SIDE) or moved out (BOMB_FIELD_WIDE).
static s32 bomb_field_corner_at(ModelVtx* v, s32 side) {
    s32 x = (v->ob[0] < 0) ? -side : side;

    return ((v->ob[0] == x) && ((v->ob[2] == BOMB_FIELD_FAR) || (v->ob[2] == BOMB_FIELD_NEAR)) &&
            (v->tc[0] == bomb_field_s(x)));
}

void widescreen_bomb_field(omObjData* stage) {
    u8* data;
    ModelVtx* vertices;
    u32** lists;
    u32* command;
    s32 side = (play_aspect_ratio() > 4.0f / 3.0f + 0.01f) ? BOMB_FIELD_WIDE : BOMB_FIELD_SIDE;
    u32 i;

    if ((stage == NULL) || (stage->model == NULL)) {
        return;
    }
    data = D_800FC834_FD434[stage->model[0]].data;
    if ((data == NULL) || (*(u16*)(data + 0x14) != BOMB_FIELD_VERTICES)) {
        return;
    }
    vertices = *(ModelVtx**)(data + 0x40);
    for (i = 0; i < BOMB_FIELD_CORNERS; i++) {
        ModelVtx* v = &vertices[bomb_field_corners[i]];

        if (!bomb_field_corner_at(v, BOMB_FIELD_SIDE) && !bomb_field_corner_at(v, BOMB_FIELD_WIDE)) {
            return;
        }
    }
    for (i = 0; i < BOMB_FIELD_CORNERS; i++) {
        ModelVtx* v = &vertices[bomb_field_corners[i]];
        s32 x = (v->ob[0] < 0) ? -side : side;

        v->ob[0] = (s16)x;
        v->tc[0] = bomb_field_s(x);
    }
    lists = *(u32***)(data + 0x3C);
    if (!bomb_field_in_rdram(lists) || !bomb_field_in_rdram(lists[0])) {
        return;
    }
    for (command = lists[0], i = 0; (i < BOMB_FIELD_COMMANDS) && ((command[0] >> 24) != 0xDF); command += 2, i++) {
        if ((command[0] == BOMB_GROUND_TILE_W0) && ((command[1] & ~BOMB_TILE_S_MODE) == BOMB_GROUND_TILE_W1) &&
            (((command[1] & BOMB_TILE_S_MODE) == BOMB_TILE_S_CLAMP) ||
             ((command[1] & BOMB_TILE_S_MODE) == BOMB_TILE_S_MIRROR))) {
            command[1] = BOMB_GROUND_TILE_W1 | ((side == BOMB_FIELD_WIDE) ? BOMB_TILE_S_MIRROR : BOMB_TILE_S_CLAMP);
        }
    }
}

// Bumper Balls' sea, around the island, the third of its arenas (2 at 0x800FA656): a model of its own (made with
// func_80027FA4 from the display list func_8010851C_216EBC_BumperBalls builds, its number at 0x8010A558), a grid of
// 6 by 6 cells of 400, x -1200 to 1200 and z -1550 to 850, each cell its own four vertices and one tile of its
// texture (1024 in s and in t). The game rewrites the vertices' heights each frame into waves, 40 up and down, and
// their texture coordinates, which scroll (func_80109868_218208_BumperBalls), but never their x and z. Seen from
// above at a slant, the grid's far corners are inside a 16:9 window's top corners, and a wide window showed the
// frame's clear (a flat blue) past its sides there, and along the top past its far edge where the waves dipped it.
// So the grid's outermost lines, of the cells along its four edges, are moved out BUMPER_SEA_OUT, their texture
// coordinates on at their cells' rate from each cell's other corner: the outer cells' tiles repeat across what they
// gain, the waves and the cells inside keep theirs, and the sea's edges are out of sight in a window as wide as 32:9.
// The vertices are in two layers, the waves' (the table at 0x8010A518) and a second whose texture coordinates are the
// game's from the start (0x8010A538), each in as many buffers as the byte at 0x800FDBCA, the one drawn this frame the
// one at the byte at 0x800FDBE0: that one, in both layers, is moved, and back in a window no wider than 4:3, which
// shows the sea as the game draws it. us.toml's hook calls this each frame from the island's frame function
// (func_80103414_211DB4_BumperBalls), as the game's rewrite returns.
#define BUMPER_SEA_VERTICES 144
#define BUMPER_SEA_CELLS 6
#define BUMPER_SEA_CELL 400
#define BUMPER_SEA_LEFT -1200
#define BUMPER_SEA_FAR -1550
#define BUMPER_SEA_OUT 4000
#define BUMPER_SEA_TILE 0x400

// Where line `line` (0 to 6) of the grid is, from the grid's first at `first`, the outermost two moved out `out`.
static s16 bumper_sea_line(s32 line, s32 first, s32 out) {
    s32 at = first + line * BUMPER_SEA_CELL;

    if (line == 0) {
        at -= out;
    } else if (line == BUMPER_SEA_CELLS) {
        at += out;
    }
    return (s16)at;
}

// Whether v is one of the sea's buffers, its first vertex at the grid's far left corner, the game's or moved out.
static s32 bumper_sea_is(ModelVtx* v) {
    return bomb_field_in_rdram(v) &&
           ((v[0].ob[0] == BUMPER_SEA_LEFT) || (v[0].ob[0] == BUMPER_SEA_LEFT - BUMPER_SEA_OUT)) &&
           ((v[0].ob[2] == BUMPER_SEA_FAR) || (v[0].ob[2] == BUMPER_SEA_FAR - BUMPER_SEA_OUT));
}

// The cells of buffer v: their corners' places, and the texture coordinates of the corners on a moved line on from the
// cell's other corner along that side. `still` is the second layer's, whose texture coordinates are set back to the
// game's first, which nothing else rewrites.
static void bumper_sea_cells(ModelVtx* v, s32 out, s32 still) {
    s32 r, c, k;

    for (r = 0; r < BUMPER_SEA_CELLS; r++) {
        for (c = 0; c < BUMPER_SEA_CELLS; c++) {
            // The cell's corners: its far line's two (left, right), then its near line's.
            ModelVtx* corner[4];

            corner[0] = &v[r * 24 + c * 2];
            corner[1] = corner[0] + 1;
            corner[2] = &v[r * 24 + 12 + c * 2];
            corner[3] = corner[2] + 1;
            for (k = 0; k < 4; k++) {
                corner[k]->ob[0] = bumper_sea_line(c + (k & 1), BUMPER_SEA_LEFT, out);
                corner[k]->ob[2] = bumper_sea_line(r + (k >> 1), BUMPER_SEA_FAR, out);
                if (still) {
                    corner[k]->tc[0] = (k & 1) ? 0 : BUMPER_SEA_TILE;
                    corner[k]->tc[1] = (k >> 1) ? BUMPER_SEA_TILE : 0;
                }
            }
            for (k = 0; k < 4; k++) {
                s32 col = c + (k & 1);
                s32 row = r + (k >> 1);

                if ((col == 0) || (col == BUMPER_SEA_CELLS)) {
                    s32 from = corner[k ^ 1]->tc[0];

                    corner[k]->tc[0] = (s16)(from + (corner[k]->tc[0] - from) * (BUMPER_SEA_CELL + out) / BUMPER_SEA_CELL);
                }
                if ((row == 0) || (row == BUMPER_SEA_CELLS)) {
                    s32 from = corner[k ^ 2]->tc[1];

                    corner[k]->tc[1] = (s16)(from + (corner[k]->tc[1] - from) * (BUMPER_SEA_CELL + out) / BUMPER_SEA_CELL);
                }
            }
        }
    }
}

void widescreen_bumper_sea(void) {
    u8 buffer = *(u8*)0x800FDBE0;
    ModelVtx* waves;
    ModelVtx* still;
    s32 out = (play_aspect_ratio() > 4.0f / 3.0f + 0.01f) ? BUMPER_SEA_OUT : 0;

    if (buffer >= *(u8*)0x800FDBCA) {
        return;
    }
    waves = ((ModelVtx**)0x8010A518)[buffer];
    still = ((ModelVtx**)0x8010A538)[buffer];
    if (!bumper_sea_is(waves) || !bumper_sea_is(still)) {
        return;
    }
    bumper_sea_cells(waves, out, 0);
    bumper_sea_cells(still, out, 1);
}

// Totem Pole Pound's canyon (overlay 0x29, file 0x390001), the stage's second model, its ground and the tan rock walls
// at its sides (func_80105558_20F4A8_TotemPolePound makes it, after the sky's picture, file 0x390000): the walls end at
// 1.8, the right one's top and the left one's foot, and a window wider than that showed the sky's picture past them.
// The poles and the players are objects of their own and keep their size and places; the walls move out with the
// canyon, a little wider. us.toml's hooks call this as the stage's first run makes the canyon
// (func_80105558_20F4A8_TotemPolePound, where it returns) and then each frame as the stage's frame function starts
// (func_80105368_20F2B8_TotemPolePound), which never writes its scale; and widescreen_overlay sets the scene's widest
// to the widened one as the minigame loads, not short_scenes' 1.8. With the scene at 1.8 until the frame function first
// widened the canyon, the minigame's first two frames as it faded in were black past 1.8 at a wider window's sides:
// the canyon's first, drawn at the game's width, and the next, widened, before lib/mario-party-engine's HUD had the
// widest the widening moved out (it takes the scene's widest as each frame starts).
// The walls' near edges lean out as they rise, and at their feet, the screen's bottom corners, they were in from the
// widened canyon's sides: as the minigame starts (its first nine seconds, the camera low and near) a 16:9 window showed
// the clear's pale grey past them in its bottom corners, 8% of the half width at the bottom row, the same share at any
// width the canyon is widened for. Widening the whole canyon further would move the ground's dents out from under the
// poles, so only the edges' three lowest vertices on each side (each a pair where two faces meet) are moved out, the
// lowest farthest, and the walls' feet spread past the window's corners; and the ground's near corners (z 466, in front
// of the walls' feet at 375 to 388) with them, as far as the feet, their texture coordinates on at the same rate (the
// ground's near edge has vertices only there and at its middle), which fills the screen's last rows in front of the
// feet with sand. They are moved only where they are as the game loads them or as this leaves them, found as Day at the
// Races' lawn's are, and are back in a window no wider than 4:3.
#define TOTEM_CANYON_VERTICES 405

typedef struct {
    u16 index;
    s16 game[4];  // x, y, z, s as the game loads them
    s16 wide[2];  // x and s moved out
} CanyonEdge;

static const CanyonEdge canyon_edges[] = {
    { 43, { 906, -130, 388, 2027 }, { 1359, 2027 } },    { 44, { 931, 198, 391, 2040 }, { 1164, 2040 } },
    { 46, { 961, 402, 376, 1976 }, { 1057, 1976 } },     { 77, { 961, 402, 376, 1976 }, { 1057, 1976 } },
    { 174, { 899, -117, 466, 7216 }, { 1349, 6728 } },   { 193, { 899, -117, 466, 5168 }, { 1349, 6730 } },
    { 142, { -875, -129, 375, 1968 }, { -1313, 1968 } }, { 140, { -949, 199, 394, 2048 }, { -1186, 2048 } },
    { 141, { -949, 199, 394, 2048 }, { -1186, 2048 } },  { 8, { -985, 399, 373, 1964 }, { -1084, 1964 } },
    { 139, { -985, 399, 373, 1964 }, { -1084, 1964 } },  { 209, { -899, -117, 466, 975 }, { -1349, 1463 } },
    { 229, { -899, -117, 466, 975 }, { -1349, 1463 } },
};

#define CANYON_EDGES (sizeof(canyon_edges) / sizeof(canyon_edges[0]))

void widescreen_totem_canyon(omObjData* stage) {
    u8* data;
    ModelVtx* vertices;
    s32 wide = play_aspect_ratio() > 4.0f / 3.0f + 0.01f;
    u32 i;

    if ((stage == NULL) || (stage->model == NULL)) {
        return;
    }
    D_800FC834_FD434[stage->model[1]].scale.x = stage_widened(1.8f);
    data = D_800FC834_FD434[stage->model[1]].data;
    if ((data == NULL) || (*(u16*)(data + 0x14) != TOTEM_CANYON_VERTICES)) {
        return;
    }
    vertices = *(ModelVtx**)(data + 0x40);
    for (i = 0; i < CANYON_EDGES; i++) {
        const CanyonEdge* e = &canyon_edges[i];
        ModelVtx* v = &vertices[e->index];

        if ((v->ob[1] != e->game[1]) || (v->ob[2] != e->game[2]) ||
            !(((v->ob[0] == e->game[0]) && (v->tc[0] == e->game[3])) ||
              ((v->ob[0] == e->wide[0]) && (v->tc[0] == e->wide[1])))) {
            return;
        }
    }
    for (i = 0; i < CANYON_EDGES; i++) {
        const CanyonEdge* e = &canyon_edges[i];
        ModelVtx* v = &vertices[e->index];

        v->ob[0] = wide ? e->wide[0] : e->game[0];
        v->tc[0] = wide ? e->wide[1] : e->game[3];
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
    longer = (FACE_LIFT_PIPES_END * (play_aspect_ratio() / (4.0f / 3.0f)) - FACE_LIFT_PIPES_INNER) /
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
    s32 wide = !board_back_4x3() && (play_aspect_ratio() > 4.0f / 3.0f + 0.01f);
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

// Hot Rope Jump (overlay 0x0C): the four players wait on one spot, x and z -800, running in place, while the camera is
// close on the ring of flames (the game's state 0, 50 frames once the fade is over), then run in to their places by the
// rope (state 1). The spot is past a 4:3 picture's left side throughout; a wider one showed the four of them there, one
// inside the other. us.toml's hook calls this at the end of a player's frame function (func_80104518_130108_HotRopeJump),
// with the player's object and the place they run to: their model and its shadow, the object's first two, are hidden
// while they wait, as nobody is seen at 4:3 until they run in. By then the camera has moved, and the spot is past the
// side of a picture up to 2.45 wide. In a wider one still they are drawn further back along their way, as many times
// as it takes for the way to start past the window's side, and nearer their own place the further they get, on it from
// where the game slows them down. Only what is drawn moves: the game's places, speeds and frames are its own.
#define ROPE_WAIT -800.0f
#define ROPE_SLOWS 70.0f
#define ROPE_FILLS 2.45f
#define ROPE_WIDTH_A_TIME 2.2f
#define ROPE_STATE (*(s32*)0x8010C114)

// The player just placed further back, and where: from their frame function to omMain's write after it.
static omObjData* rope_drawn;
static f32 rope_x;
static f32 rope_z;

void widescreen_rope_players(omObjData* player, f32* to) {
    f32 aspect = play_aspect_ratio();
    s32 hidden = (ROPE_STATE == 0) && (aspect > 4.0f / 3.0f + 0.01f);
    f32 left;
    f32 back;
    s32 i;

    if (ROPE_STATE > 1) {
        return;
    }
    for (i = 0; i < 2; i++) {
        func_800298A4_2A4A4(player->model[i], MODEL_HIDDEN, hidden ? MODEL_HIDDEN : 0);
    }
    left = (to[0] - player->trans.x) - ROPE_SLOWS;
    if ((ROPE_STATE != 1) || (aspect <= ROPE_FILLS) || (left <= 0.0f)) {
        return;
    }
    back = (aspect - ROPE_FILLS) / ROPE_WIDTH_A_TIME * left / (to[0] - ROPE_WAIT - ROPE_SLOWS);
    rope_drawn = player;
    rope_x = player->trans.x + (ROPE_WAIT - to[0]) * back;
    rope_z = player->trans.z + (ROPE_WAIT - to[2]) * back;
    func_80029714_2A314(player->model[1], rope_x, 0.0f, rope_z);
}

// The body's place: omMain sets an object's first model to the object's own place right after its frame function, and
// us.toml's hook just after that calls this with the object.
void widescreen_rope_player_drawn(omObjData* player) {
    if (rope_drawn == player) {
        func_80029714_2A314(player->model[0], rope_x, player->trans.y, rope_z);
    }
    rope_drawn = NULL;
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
//
// The copies are the same but for their places, so an item keeps the one it is drawn through all its way: as the game
// puts one on the belt, it takes the copy that was drawn as the next one in, and as one goes off, its copy goes on as
// the last one out, each with the slot in the object's list of its models exchanged. And a copy put elsewhere than on
// with its belt has leapt (lib/mario-party-engine/src/model_ids.cpp): the game sends one that is gone to x 1000, and
// with no gap between the items, straight from the belt's end back to where they come in, and the frames drawn between
// the game's showed it on the way there, over the middle of the screen (n64hub/mario-party-trinity-recomp#370).
void recomp_model_leapt(s32 slot);

#define CAKE_BELTS 4
#define CAKE_ITEMS 6
#define CAKE_END 540.0f
#define CAKE_PAST 700.0f
#define CAKE_AWAY 1000.0f
#define CAKE_Y 50.0f
#define CAKE_SPACING 180.0f
#define CAKE_NEXT_MODEL 7
#define CAKE_LAST_MODEL 11
// The game makes the object for 11 models and loads 12 into it: the belt's, and the items' from 1 on. The last slot
// lies in what the list's allocation is rounded up by.
#define CAKE_MODELS 11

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
// The seconds left on the clock, and the frames until it goes down by one. No item comes in once it is below CAKE_LATE.
#define CAKE_CLOCK (*(s32*)0x80107DBC)
#define CAKE_CLOCK_FRAMES (*(u16*)0x80107DCA)
#define CAKE_LATE 2

// Where each belt's items were drawn along it in the last frame, by their slot in its object's list: 1 to 6, the next
// one in and the last one out. CAKE_AWAY where none was.
static f32 cake_was[CAKE_BELTS][CAKE_LAST_MODEL + 1];

static void cake_items_reset(void) {
    s32 i, n;

    for (i = 0; i < CAKE_BELTS; i++) {
        for (n = 0; n <= CAKE_LAST_MODEL; n++) {
            cake_was[i][n] = CAKE_AWAY;
        }
    }
}

// Two of a belt's slots exchange their copies, with where each was drawn.
static void cake_exchange(omObjData* object, f32* was, s32 a, s32 b) {
    s16 model = object->model[a];
    f32 x = was[a];

    object->model[a] = object->model[b];
    was[a] = was[b];
    object->model[b] = model;
    was[b] = x;
}

// A slot's copy at its place in this frame. It went there with the belt, or it leapt: it was away or is now, or it is
// back behind where it was.
static void cake_place(omObjData* object, CakeBelt* belt, f32* was, s32 slot, f32 x) {
    if ((x != was[slot]) &&
        ((x == CAKE_AWAY) || (was[slot] == CAKE_AWAY) || ((x * belt->way) < (was[slot] * belt->way)))) {
        recomp_model_leapt(object->model[slot]);
    }
    was[slot] = x;
    func_80029714_2A314(object->model[slot], x, CAKE_Y, (x == CAKE_AWAY) ? CAKE_AWAY : CAKE_IN(belt->belt)[1]);
}

void widescreen_cake_items(omObjData* object) {
    CakeBelt* belt = (CakeBelt*)object->unk_50;
    s32 wide = play_aspect_ratio() > 4.0f / 3.0f + 0.01f;
    f32* was;
    f32 next, last, step, left;
    s32 i, frames;

    if ((belt == NULL) || (belt->belt >= CAKE_BELTS) || (object->mdlcnt < CAKE_MODELS)) {
        return;
    }
    was = cake_was[belt->belt];
    step = belt->speed * belt->way;

    // The last one out, on with the belt.
    last = was[CAKE_LAST_MODEL];
    if (last != CAKE_AWAY) {
        last += belt->speed;
    }
    for (i = 1; i <= CAKE_ITEMS; i++) {
        s32 on = belt->x[i] != CAKE_AWAY;
        s32 back = on && ((belt->x[i] * belt->way) < (was[i] * belt->way));

        // One at the belt's end that is there no more went off it; one that goes from further back was taken.
        if (wide && (was[i] != CAKE_AWAY) && (!on || back) && ((was[i] * belt->way) + step > CAKE_END)) {
            last = was[i] + belt->speed;
            cake_exchange(object, was, i, CAKE_LAST_MODEL);
        }
        // One the game put on the belt since the last frame was the next one in.
        if (on && (back || (was[i] == CAKE_AWAY)) && (was[CAKE_NEXT_MODEL] != CAKE_AWAY)) {
            cake_exchange(object, was, i, CAKE_NEXT_MODEL);
        }
    }
    if (!wide || ((last * belt->way) > CAKE_PAST)) {
        last = CAKE_AWAY;
    }

    // The next one in, as far back from where it comes in as the belt has yet to move before it does.
    // It comes in the frame after the belt has moved CAKE_SPACING, in whole steps of the frames' until then. One that
    // the clock runs too low for before that never comes in, so it is not shown on its way either.
    next = CAKE_AWAY;
    if (wide && ((belt->kind == 1) || (belt->kind == 2)) && (belt->gone == belt->gap) && (step > 0.01f)) {
        next = CAKE_IN(belt->belt)[0];
        frames = 1;
        for (left = belt->moved; left < CAKE_SPACING; left += step) {
            next -= belt->speed;
            frames++;
        }
        if (((next * belt->way) < -CAKE_PAST) ||
            (frames >= ((CAKE_CLOCK - CAKE_LATE) * 30 + CAKE_CLOCK_FRAMES))) {
            next = CAKE_AWAY;
        }
    }

    for (i = 1; i <= CAKE_ITEMS; i++) {
        cake_place(object, belt, was, i, belt->x[i]);
    }
    cake_place(object, belt, was, CAKE_NEXT_MODEL, next);
    cake_place(object, belt, was, CAKE_LAST_MODEL, last);
}

// Platform Peril's course (overlay 0x28), seen from the side and above as the camera moves along it. Each piece of it
// (the platforms, what stands on them and what comes at the players) shows once the camera's place is near enough and
// goes once it is far enough past, at distances along the course that were just off a 4:3 screen. A wide window showed
// both: the green platform the race starts on and the wooden ones after it went while a part of them was still in the
// picture's bottom left corner, and the next ones came out of nothing at its top right
// (n64hub/mario-party-trinity-recomp#910). In a wide window each kind's distances are these. The screen's bottom ends
// what is behind and its top what is ahead, so past 32:9 no window asks for more.
//
// A piece that has gone is put down again as the next of its kind further on, so the two distances together must be no
// more than the least way between a piece and the one it becomes, or that one would come late: 4000 for the platforms
// (z -6300 and -10300), 3400 for what comes at the players (-2400 and -5800). The start's platform is the finish's too,
// 13700 on, and reaches from 400 before its place to 1700 past it.
//
// By the shape the game plays by, as when a piece is put down again stays in the game's memory. us.toml's hooks call
// this where the game compares the two, with the game's own distance.
typedef enum {
    PERIL_PLATFORM,
    PERIL_ENDS,     // the start's and the finish's
    PERIL_OBSTACLE, // on a platform
    PERIL_ENEMY
} PerilPiece;

#define PERIL_ENDS_TYPE 8

static const struct {
    f32 ahead;
    f32 behind;
} peril_reach[] = {
    [PERIL_PLATFORM] = { 2200.0f, 1800.0f },
    [PERIL_ENDS] = { 3800.0f, 2200.0f },
    [PERIL_OBSTACLE] = { 1900.0f, 1700.0f },
    [PERIL_ENEMY] = { 1800.0f, 1600.0f },
};

static s32 peril_wide(void) { return play_aspect_ratio() > 4.0f / 3.0f + 0.01f; }

f32 widescreen_peril_ahead(f32 game, s32 piece) { return peril_wide() ? peril_reach[piece].ahead : game; }

f32 widescreen_peril_behind(f32 game, s32 piece) { return peril_wide() ? peril_reach[piece].behind : game; }

// The platforms' one compare for all their types (their object's 0x4C).
f32 widescreen_peril_platform_behind(f32 game, s32 type) {
    return widescreen_peril_behind(game, (type == PERIL_ENDS_TYPE) ? PERIL_ENDS : PERIL_PLATFORM);
}

// And its clouds, sprites that drift down to the left: one wholly past x 0 is put back above the screen, between x 40
// and 320, or past x 320, which a wide window showed. How far past 4:3's sides the picture goes, in the game's pixels,
// for the hooks to move those places out by. It is the match's shape too: where a cloud comes back takes the game's
// random numbers.
f32 widescreen_peril_sky(void) {
    return peril_wide() ? SCREEN_HEIGHT / 2 * play_aspect_ratio() - SCREEN_WIDTH / 2 : 0.0f;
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
    f32 wider = play_aspect_ratio() - 4.0f / 3.0f;
    u32 i;

    for (i = 0; i < sizeof(parade_places) / sizeof(parade_places[0]); i++) {
        const ParadePlace* place = &parade_places[i];
        f32 out = (place->z - PARADE_CAMERA_Z) * TAN_22_5 * wider;

        *(f32*)place->address = place->x + ((place->x < 0.0f) ? -out : out);
    }
}

// Mystery Land's opening (overlay 0x55), the Bowser Sphinx that rises at "Your objective this time...": two sprites over
// the map (func_80109C58_368B48_name_55), the picture, 128x128, which moves up from y 224 to 96, and in front of it a
// 160x88 block of the ground, in the middle from y 152 down, that hides the part of the picture still under the ground.
// The block is a copy of the map's own pixels there, so at 4:3 it can't be told from the map but for a few dark pixels
// along its uneven top, which the game's picture has: a row of short dashes on the ground, in the original too, kept.
// At 2D Backgrounds' Zoom to Fill the map is zoomed (background.c's zoom_to_fill) and the two were not: the block stood
// on it as a rectangle of finer ground with hard edges, and stayed after the picture had sunk again, which removes the
// picture alone. So the two are zoomed as much as the map is drawn, about the same point, each time it is drawn
// (widescreen_map_sprites). The scene's 3D isn't, as in every board's opening.
//
// us.toml's hooks call widescreen_sphinx with the scene's two sprites (the game's esp ids) once it has made and placed
// them, and with NULL as it is about to remove the picture (func_8010A2E0_3691D0_name_55), whose memory another sprite
// may get. The block lasts until the overlay does (widescreen_overlay).
#define SPHINX_PICTURE 0
#define SPHINX_GROUND 1
static s16 sphinx_sprites[2] = { -1, -1 };

static void sphinx_reset(void) {
    sphinx_sprites[SPHINX_PICTURE] = -1;
    sphinx_sprites[SPHINX_GROUND] = -1;
}

// An esp sprite's own address, which recomp_hud_sprite_zoom knows it by (its slot: crazy_cutters.c), NULL for none.
static u8* esp_sprite(s16 id) {
    u8* group = (id >= 0) ? D_800FA1B0_FADB0[*(s16*)(*(u8**)0x800F93FC + id * 0x24 + 4)] : NULL;

    return (group != NULL) ? ((u8**)(group + 0xC))[0] : NULL;
}

void widescreen_sphinx(const s16* sprites) {
    if (sprites != NULL) {
        sphinx_sprites[SPHINX_PICTURE] = sprites[SPHINX_PICTURE];
        sphinx_sprites[SPHINX_GROUND] = sprites[SPHINX_GROUND];
    } else {
        u8* sprite = esp_sprite(sphinx_sprites[SPHINX_PICTURE]);

        if (sprite != NULL) {
            recomp_hud_sprite_zoom(sprite, 0.0f);
        }
        sphinx_sprites[SPHINX_PICTURE] = -1;
    }
}

// The sprites that are pieces of the map's own picture, zoomed by times, as much as the map is as it is drawn
// (background.c, each frame it is), 1 for not.
void widescreen_map_sprites(f32 times) {
    u32 i;

    for (i = 0; i < sizeof(sphinx_sprites) / sizeof(sphinx_sprites[0]); i++) {
        u8* sprite = esp_sprite(sphinx_sprites[i]);

        if (sprite != NULL) {
            recomp_hud_sprite_zoom(sprite, times);
        }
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
    f32 wider = play_aspect_ratio() - 4.0f / 3.0f;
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
    f32 wider = play_aspect_ratio() - 4.0f / 3.0f;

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

// The ending's credits (overlay 0x72): the characters that float across behind the names, one after another
// (func_80102F10_415EA0_Credits, from a table in the overlay's data, 0x80104EDC), each made at x 650 times the map's
// scale (func_80051810_52410) plus a few from its entry, held there 3 frames at y 0, then floated left and up for 270
// frames to -650 less a few, and taken away there. Both are past 4:3's sides at the characters' depth (z 11000 times
// the scale), so a TV never showed either; a 16:9 window showed each character pop in inside its right edge, low for
// its 3 frames at y 0 and then at its floating height, and vanish inside its left edge with part of it still showing.
// us.toml's hooks give these the start and the end as the game reads them, and each moves out by as much more as the
// window shows at its place, so the character comes in and leaves as far past the window's sides as past 4:3's, its
// first 3 frames out of sight. It still crosses in 270 frames, so the names and the music keep their time; it floats
// as much faster as its way is longer. Where the window shows to is worked out from the scene's camera (camera 0, the
// frame's view and projection, the game's own at 4:3, since the window's wider picture is the renderer's): the x at
// which a point at that height and depth is at the window's side, less the x at which it is at 4:3's.
#define CREDITS_DEPTH 11000.0f
#define CREDITS_START_HEIGHT 0.0f
#define CREDITS_END_HEIGHT 300.0f

f32 func_80051810_52410(void);

// The x at which camera 0 shows a point at height y and depth z at ndc across (1 at 4:3's right side), in *x; 0 when
// its matrices place none there. A point's clip coordinates are (x, y, z, 1) times the view and the projection; only
// their x and w are needed, each a part that goes with x and a part that does not.
static s32 credits_x_at(f32 ndc, f32 y, f32 z, f32* x) {
    CameraMatrices* matrices = &D_800C9B80_CA780[0].matrices[D_800FFFD6_100BD6];
    Mtx* view = &matrices->modelview;
    f32 with_x[2] = { 0.0f, 0.0f };
    f32 rest[2] = { 0.0f, 0.0f };
    f32 per_x;
    s32 out;
    s32 k;

    for (out = 0; out < 2; out++) {
        for (k = 0; k < 4; k++) {
            f32 projection = mtx_element(&matrices->projection, k * 4 + ((out == 0) ? 0 : 3));

            with_x[out] += mtx_element(view, k) * projection;
            rest[out] += (y * mtx_element(view, 4 + k) + z * mtx_element(view, 8 + k) + mtx_element(view, 12 + k)) *
                         projection;
        }
    }
    per_x = with_x[0] - ndc * with_x[1];
    if ((per_x < 0.0001f) && (per_x > -0.0001f)) {
        return 0;
    }
    *x = (ndc * rest[1] - rest[0]) / per_x;
    return 1;
}

// How much further out than 4:3's side the window shows at a side (1 right, -1 left) at the credits characters'
// height y: 0 at 4:3 or narrower, or when the camera says otherwise.
static f32 credits_past(f32 side, f32 y) {
    f32 wider = play_aspect_ratio() * 0.75f;
    f32 scale = func_80051810_52410();
    f32 window;
    f32 past_4_3;

    if ((wider <= 1.0f) || !credits_x_at(side * wider, y * scale, CREDITS_DEPTH * scale, &window) ||
        !credits_x_at(side, y * scale, CREDITS_DEPTH * scale, &past_4_3)) {
        return 0.0f;
    }
    return ((window - past_4_3) * side > 0.0f) ? (window - past_4_3) : 0.0f;
}

f32 widescreen_credits_start(f32 x) {
    return x + credits_past(1.0f, CREDITS_START_HEIGHT);
}

f32 widescreen_credits_end(f32 x) {
    return x + credits_past(-1.0f, CREDITS_END_HEIGHT);
}

// The opening's theater, where Toad tells the story (func_80105AB8_3D7FD8_TitleScreenAndIntro), widened to a wide
// window's edges. Its set, the red curtains, the pink borders above and below them and the floor's front (file 0xE0000,
// built about the middle), ends at 1.57 wide at the curtains' outer edges, and the characters waiting in the wings
// showed past it. The camera never moves, so up to 16:9 the set is made as wide as the window (not
// board_back_stage_widened's spare): the curtains, wider, hide more of the wings, and their inner edges move out by as
// much. The painted backdrop between them is a sprite, each picture of the story a sprite group made anew, 236 wide
// about the middle with the curtains' inner edges 221 apart at 4:3, so it is widened by as much less, to meet them with
// a little to spare under them, and no slit of black opens beside it. Past 16:9 the curtains' inner edges and the
// pictures keep 16:9's width, so a painting is stretched by no more than 10%, and the set's outer ends go on instead
// (theater_set_out): the curtains and the borders grow toward the window's sides, their patterns going on as they are.
// The ending's curtain call, on the same set, is widened by the same measure (widescreen_curtain_call_stage, below).
#define THEATER_WIDEST 1.55f
#define THEATER_MOST (16.0f / 9.0f / THEATER_WIDEST)
#define THEATER_PICTURE (226.0f / 236.0f)

// The set's 57 vertices (the model's data as Day at the Races' lawn's, below: the pointer at 0x40, 0x3C at 0x14) are
// the floor, its front, the borders and the two curtains, which end at x -566 and 566 (567 for a few), their inner edges
// at 333. Each vertex at an end is moved out 1200, its texture coordinate s on at its quad's rate (from the vertex across
// the quad from it, its partner here), so the curtains' folds, the borders' circles and the floor's boards repeat across
// what the set gains: it ends past the window's sides in a window up to 4.8 times as wide as it is tall (32:9 is 3.6).
// The moves are made only where the vertices are as the game loads them; a window no wider than 4:3 never shows them.
#define THEATER_SET_VERTICES 0x3C
#define THEATER_SET_END 566
#define THEATER_SET_OUT 1200
// How far past THEATER_WIDEST the set's ends now reach.
#define THEATER_REACH ((f32)(THEATER_SET_END + THEATER_SET_OUT) / THEATER_SET_END)

static const u8 theater_set_ends[][2] = {
    { 0, 3 }, { 1, 2 }, { 2, 1 }, { 3, 0 },                // the floor's front
    { 8, 11 }, { 9, 10 }, { 12, 13 }, { 13, 12 },           // the floor, round the trapdoor and whole
    { 17, 14 }, { 18, 40 }, { 37, 38 }, { 38, 37 },
    { 25, 28 }, { 26, 27 }, { 27, 26 }, { 28, 25 },         // the top border
    { 33, 36 }, { 34, 35 }, { 35, 34 }, { 36, 33 },         // the strip under it
    { 29, 32 }, { 30, 31 }, { 31, 30 }, { 32, 29 },         // the bottom border
    { 42, 41 }, { 43, 44 }, { 46, 45 }, { 47, 48 },         // the left curtain and its fringe
    { 50, 49 }, { 51, 52 }, { 54, 53 }, { 55, 56 },         // the right curtain and its fringe
};

#define THEATER_SET_ENDS (sizeof(theater_set_ends) / sizeof(theater_set_ends[0]))

static void theater_set_out(s16 model) {
    u8* data = D_800FC834_FD434[model].data;
    ModelVtx* vertices;
    s16 s[THEATER_SET_ENDS];
    u32 i;

    if ((data == NULL) || (*(u16*)(data + 0x14) != THEATER_SET_VERTICES)) {
        return;
    }
    vertices = *(ModelVtx**)(data + 0x40);
    for (i = 0; i < THEATER_SET_ENDS; i++) {
        ModelVtx* v = &vertices[theater_set_ends[i][0]];
        ModelVtx* partner = &vertices[theater_set_ends[i][1]];
        s32 x = v->ob[0];
        s32 out = (x < 0) ? -THEATER_SET_OUT : THEATER_SET_OUT;
        s32 across = x - partner->ob[0];
        s32 end = (x < 0) ? -x : x;

        // Not the set as the game loads it (moved out already, say).
        if ((end < THEATER_SET_END) || (end > THEATER_SET_END + 1) || (across == 0)) {
            return;
        }
        s[i] = v->tc[0] + (v->tc[0] - partner->tc[0]) * out / across;
    }
    for (i = 0; i < THEATER_SET_ENDS; i++) {
        ModelVtx* v = &vertices[theater_set_ends[i][0]];

        v->ob[0] += (v->ob[0] < 0) ? -THEATER_SET_OUT : THEATER_SET_OUT;
        v->tc[0] = s[i];
    }
}

// How many times the window is wider than the set is built, 1 at the least, and the inner parts' widening: that, up to
// 16:9's.
static f32 theater_window(void) {
    f32 times = play_aspect_ratio() / THEATER_WIDEST;

    return (times < 1.0f) ? 1.0f : times;
}

static f32 theater_widened(void) {
    f32 times = theater_window();

    if (times > THEATER_MOST) {
        times = THEATER_MOST;
    }
    board_back_scene_widest(THEATER_WIDEST * THEATER_REACH * times);
    return times;
}

// The set, from us.toml's hook as the theater is made: the game never writes its model's scale again.
void widescreen_theater_stage(s16 model) {
    theater_set_out(model);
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
// is moved out by as much as the window is wider than the set is built, past the window's edge.
s32 widescreen_theater_wing(s32 x) {
    union {
        s32 bits;
        f32 x;
    } at;

    at.bits = x;
    at.x *= theater_window();
    return at.bits;
}

// The ending's curtain call (overlay 0x61) is played on the same set (file 0xE0000), the first model of the stage's
// object at 0x801074D0 (func_8010492C_3D217C_name_61), and a wide window showed it ending at 1.57 wide, black beside it.
// It is widened as the opening's theater is (theater_widened), with what the game shows between its curtains: the
// set's fifth model (file 0xE0001), the curtain it drops and raises (its second model, file 0xE0004, which the game
// morphs toward its third and fourth, 0xE0005 and 0xE000E: func_80104C14_3D2464_name_61 and its kin), and the
// pictures behind it, the painted story and the stars the cast is introduced in front of
// (func_801053AC_3D2BFC_name_61), each a basic sprite at x 160 widened as the theater's pictures are.
#define CURTAIN_CALL_STAGE 0x801074D0

// From us.toml's hooks as the game has made and placed each part (it never writes their scales again): slots has a bit
// for each model of the stage's object to widen, the first through the object's scale, which the object manager
// copies onto it.
void widescreen_curtain_call_stage(s32 slots) {
    omObjData* stage = *(omObjData**)CURTAIN_CALL_STAGE;
    f32 times = theater_widened();
    s32 i;

    if (slots & 1) {
        theater_set_out(stage->model[0]);
        stage->scale.x = times;
    }
    for (i = 1; i < 5; i++) {
        if (slots & (1 << i)) {
            D_800FC834_FD434[stage->model[i]].scale.x = times;
        }
    }
}

// A picture, from us.toml's hook as func_801053AC_3D2BFC_name_61 has made it: sprite[1] is its basic sprite.
void widescreen_curtain_call_picture(s16* sprite) {
    f32 times = theater_widened() * THEATER_PICTURE;

    func_8001A91C_1B51C(sprite[1], (times < 1.0f) ? 1.0f : times, 1.0f);
}

// The ending's curtain call (overlay 0x61) lights the players in the dark with spotlights: a mask of 320x240 the game
// fills dark and cuts each light into (func_80106A04_3D4254_name_61, at the x the player's place on the stage projects
// to), drawn over the scene as 40 strips 320 wide (func_8010652C_3D3D7C_name_61's list). Strips reaching the scissor's
// right edge RT64 stretches over the window by itself, while the 3D is widened beside 4:3 unstretched, so in a wide
// window each light stood out from its player by as much as the window is wider than 4:3, Toad's on the right curtain,
// and those walking on and off were overtaken (#405). The mask is drawn stretched on purpose (G_EX_ASPECT_STRETCH, which
// a build whose RT64 doesn't stretch a rectangle by itself, the web's, draws the same), and us.toml's hook in
// func_80106A04_3D4254_name_61 brings each light's x toward the screen's middle and its width in by as much, so the
// stretch puts it back over its player at its own width, a player on a curtain past 4:3 lit too. In a window no wider
// than 4:3 the game's list is left as it is.
#define CURTAIN_CALL_COMMANDS 5
static Gfx curtain_call_lists[FRAMES][CURTAIN_CALL_COMMANDS];

// The mask's call, from us.toml's hook once func_8010652C_3D3D7C_name_61 has written it at cmd in the frame's list:
// cmd calls this frame's list instead, gEXEnable, gEXSetRectAspect (stretch), the game's call, gEXSetRectAspect (back to
// RT64's own) and gSPEndDisplayList.
void widescreen_curtain_call_mask(Gfx* cmd) {
    Gfx* list;
    Gfx* gfx;

    if (mp_aspect_ratio() <= 4.0f / 3.0f) {
        return;
    }
    list = curtain_call_lists[D_800FFFD6_100BD6 & (FRAMES - 1)];
    gfx = list;
    gEXEnable(gfx++);
    gEXSetRectAspect(gfx++, G_EX_ASPECT_STRETCH);
    gfx->words.w0 = cmd->words.w0;
    gfx->words.w1 = cmd->words.w1;
    gfx++;
    gEXSetRectAspect(gfx++, G_EX_ASPECT_AUTO);
    gSPEndDisplayList(gfx++);
    gSPDisplayList(cmd, list);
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
    f32 times = play_aspect_ratio() / CLOUDS_WIDEST;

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
    f32 times = play_aspect_ratio() / (4.0f / 3.0f);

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
// instead: each G_SETTILE of tile 0 that clamps in s in the model's two display lists: its part's first texture's, which
// the game draws before the other (func_800319EC_325EC; the right arm's end is under it), and the mesh's (153 commands,
// eight such tiles, the left arm's end's among them); the rope's other parts never reach their tile's edge, so they look
// the same either way. The left arm's texture goes on into its own start; the right arm's ends where the rope is thin
// and starts where it is thick, a step in the rope at each repeat, so its is mirrored at each: thin on into thin, thick
// into thick. The lists are walked each frame and their tiles never remembered: the model's parts are blocks of
// their own all over the heap, other things' memory between them, and tiles once looked for from its data to its
// vertices were mostly those others', still written to once that memory was the sprites' (a crash in the middle of the
// minigame, in its third visit of one ride). Nothing loads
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
// A G_SETTILE's mirror and clamp in s.
#define TILE_ROPE_MIRROR_S 0x00000100
#define TILE_ROPE_CLAMP_S 0x00000200
// The mesh's list is 153 commands, to its G_ENDDL; a walk stops past this many.
#define TILE_ROPE_COMMANDS 0x200
// A model's part records, and in a part's the display list that loads its first texture (0 without one).
#define MODEL_PARTS 0x64
#define MODEL_PART_TEXTURE 0x64

// Each side's outer vertices, each with the one at its height at the knot: right, then left.
static const u8 tile_rope_ends[][2] = { { 9, 8 }, { 10, 11 }, { 38, 37 }, { 39, 40 } };
#define TILE_ROPE_ENDS (sizeof(tile_rope_ends) / sizeof(tile_rope_ends[0]))

// Clears and sets bits of each G_SETTILE of tile 0 in one of the rope's display lists, all of them clamped in s as the
// game loads them, each one followed by its G_SETTILESIZE as a loaded texture's is.
static void tile_rope_tiles(u32* gfx, u32 clear, u32 set) {
    s32 i;

    for (i = 0; (i < TILE_ROPE_COMMANDS) && ((gfx[0] >> 24) != G_ENDDL); gfx += 2, i++) {
        if (((gfx[0] >> 24) == G_SETTILE) && ((gfx[1] >> 24) == G_TX_RENDERTILE) &&
            ((gfx[2] >> 24) == G_SETTILESIZE) && (((gfx[3] >> 24) & 7) == G_TX_RENDERTILE)) {
            gfx[1] = (gfx[1] & ~clear) | set;
        }
    }
}

void widescreen_tile_driver_rope(omObjData* rope) {
    f32 times = play_aspect_ratio() / (4.0f / 3.0f);
    u8* data;
    ModelVtx* vertices;
    u32** lists;
    u8* part;
    u32* texture;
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
    lists = *(u32***)(data + 0x3C);
    part = *(u8**)(data + MODEL_PARTS);
    if (!bomb_field_in_rdram(lists) || !bomb_field_in_rdram(lists[0]) || !bomb_field_in_rdram(part)) {
        return;
    }
    texture = *(u32**)(part + MODEL_PART_TEXTURE);
    if (!bomb_field_in_rdram(texture)) {
        return;
    }
    if (board_back_4x3() || (times < 1.0f)) {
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
    if (out > TILE_ROPE_END) {
        tile_rope_tiles(texture, TILE_ROPE_CLAMP_S, TILE_ROPE_MIRROR_S);
        tile_rope_tiles(lists[0], TILE_ROPE_CLAMP_S, 0);
    } else {
        tile_rope_tiles(texture, TILE_ROPE_MIRROR_S, TILE_ROPE_CLAMP_S);
        tile_rope_tiles(lists[0], 0, TILE_ROPE_CLAMP_S);
    }
}

// Bowser Slots' hall (overlay 0x01, file 0x110003), the room the slot machine stands in: a floor at -1199 and a back
// wall at z -1505, each across -1200 to 1200, the pillars before them. Past 920 a side each is a strip of its own quads
// (two of the floor, three of the wall), its texture on at the middle's rate and its light falling off outward, and
// past 1200 there was nothing: a wide window showed black beside the room, so the minigame was held to 1.45 (at 4:3
// the outer pillars hide where the wall ends, 4:3's sides 1418 out at the wall). Each strip's outer vertices (x 1200,
// 20 of them) are moved out to 1500 times as much as the window is wider than 4:3, so the floor and the wall reach
// past its sides at the back of the room, their texture coordinates on at the quad's own rate (the bricks and the
// floor's slabs repeat as in the middle, their tiles already wrapping) and their light falling off to the window's
// sides as it did to 1200. At 4:3, or in a scene drawn at 4:3, they are the game's. At most 7 times 4:3's width, for
// a window of 9.3:1: a texture coordinate is an s16. us.toml's hook calls this for each model the frame's walk queues (its slot's data),
// as the engine's mp_model_slot is; the hall's vertices are found as Day at the Races' lawn's are and moved only where
// they are as the game loads them or as this leaves them.
#define HALL_VERTICES 546
#define HALL_INNER 920
#define HALL_EDGE 1200
#define HALL_SEEN 1500
#define HALL_WIDEST 7.0f

typedef struct {
    u8 outer;
    u8 inner;   // the vertex at the outer one's height and depth at 920
    s16 s;      // the outer one's s as the game loads it
} HallEdge;

static const HallEdge hall_edges[] = {
    { 2, 1, 0 },     { 3, 0, 0 },     { 6, 5, 0 },     { 7, 4, 0 },     { 14, 17, 0 },
    { 15, 16, 0 },   { 18, 21, 0 },   { 19, 20, 0 },   { 36, 35, 0 },   { 37, 34, 0 },
    { 10, 13, 1024 }, { 11, 12, 1024 }, { 28, 27, 1024 }, { 29, 26, 1024 }, { 32, 31, 1024 },
    { 33, 30, 1024 }, { 40, 43, 1024 }, { 41, 42, 1024 }, { 44, 47, 1024 }, { 45, 46, 1024 },
};
#define HALL_EDGES (sizeof(hall_edges) / sizeof(hall_edges[0]))

// Quicksand Cache's cave (overlay 0x38): the green rock around the pit is one model of 40 vertices, a wall 824 high
// (its top at y 0, its foot at -824 on the sand) that curves from z -99 out to -1800 and back on each side, ten quads
// drawn more than once around the pit, its streaked texture once across each quad and down it from t 8 at the top to
// 760 at the foot. The camera looks down into the pit, so past the wall's top and its ends there was nothing: the
// minigame was held to 1.6 and the window black beside it (in Trinity at 1920x1013, n64hub/mario-party-trinity-recomp
// #97). Wider than 1.6 the wall's 20 top vertices are carried straight up and its two end quads (z -749 to -99, the
// ones nearest the camera) on along their own line, their texture coordinates on at the wall's own rate, so the rock
// goes on up and out to the window's edges with its streaks repeating (the tile wraps) and the wall the game draws
// left as it is: as tall (WALL_RISE) as a point that far up lands on the window's side, about 770 at 1.89 and 2750 at
// 32:9, and its ends 5/8 as far on. Moved only where the vertices are as the game loads them or as this leaves them,
// each time the model is queued, so a window resized mid-minigame follows; at 1.6 or narrower, in a scene drawn at 4:3,
// or with the scene not zoomed (widescreen_overlay), they are the game's. At most WALL_HIGHEST, 4:1.
#define CAVE_VERTICES 40
#define WALL_FOOT -824
#define WALL_RISE 5000.0f
#define WALL_HIGHEST 3000
#define WALL_END_Z -99
#define WALL_END_FROM -749

typedef struct {
    u8 vertex;
    s16 t;      // its t as the game loads it
} WallTop;

static const WallTop wall_tops[] = {
    { 0, 8 },  { 1, 8 },  { 4, 8 },  { 5, 248 }, { 10, 8 }, { 11, 8 }, { 14, 8 }, { 15, 8 }, { 16, 8 }, { 17, 8 },
    { 20, 8 }, { 21, 8 }, { 26, 8 }, { 27, 8 },   { 28, 8 }, { 29, 8 }, { 32, 8 }, { 33, 8 }, { 36, 8 }, { 37, 8 },
};
#define WALL_TOPS (sizeof(wall_tops) / sizeof(wall_tops[0]))

typedef struct {
    u8 vertex;  // at z -99
    u8 from;    // the vertex at its height at z -749, in its quad
    s16 x;      // its x and s as the game loads it
    s16 s;
} WallEnd;

static const WallEnd wall_ends[] = {
    { 5, 4, -605, 264 }, { 6, 7, -605, 8 }, { 13, 12, 605, 1016 }, { 14, 15, 605, 1016 },
};
#define WALL_ENDS (sizeof(wall_ends) / sizeof(wall_ends[0]))

static void widescreen_cave_wall(ModelVtx* vertices) {
    f32 aspect = play_aspect_ratio();
    s32 rise = 0;
    s32 on;
    u32 i;

    if ((vertices[0].ob[0] != -349) || (vertices[0].ob[2] != -1705) || (vertices[3].ob[1] != WALL_FOOT) ||
        (vertices[4].ob[0] != -605) || (vertices[4].ob[2] != WALL_END_FROM) || (vertices[7].ob[0] != -652) ||
        (vertices[12].ob[0] != 652) || (vertices[15].ob[0] != 605) || (vertices[15].ob[2] != WALL_END_FROM)) {
        return;
    }
    for (i = 0; i < WALL_TOPS; i++) {
        s32 y = vertices[wall_tops[i].vertex].ob[1];

        if ((y < 0) || (y > WALL_HIGHEST)) {
            return;
        }
    }
    for (i = 0; i < WALL_ENDS; i++) {
        ModelVtx* end = &vertices[wall_ends[i].vertex];

        if ((end->ob[2] < WALL_END_Z) || (vertices[wall_ends[i].from].ob[1] != end->ob[1]) ||
            ((end->ob[1] != WALL_FOOT) && (end->ob[1] < 0))) {
            return;
        }
    }
    if ((scene_zoomed > 0.0f) && !board_back_4x3() && (aspect > scene_zoomed)) {
        rise = (s32)(WALL_RISE * (1.0f - scene_zoomed / aspect) + 0.5f);
        rise = (rise > WALL_HIGHEST) ? WALL_HIGHEST : rise;
    }
    on = rise * 5 / 8;
    for (i = 0; i < WALL_TOPS; i++) {
        ModelVtx* top = &vertices[wall_tops[i].vertex];

        top->ob[1] = rise;
        top->tc[1] = wall_tops[i].t - rise * (760 - 8) / -WALL_FOOT;
    }
    for (i = 0; i < WALL_ENDS; i++) {
        ModelVtx* end = &vertices[wall_ends[i].vertex];
        ModelVtx* from = &vertices[wall_ends[i].from];

        end->ob[0] = wall_ends[i].x + (wall_ends[i].x - from->ob[0]) * on / (WALL_END_Z - WALL_END_FROM);
        end->ob[2] = WALL_END_Z + on;
        end->tc[0] = wall_ends[i].s + (wall_ends[i].s - from->tc[0]) * on / (WALL_END_Z - WALL_END_FROM);
    }
}

// Deep Sea Salvage's cliffs (overlay 0x3C, file 0x4C000A), the rock at both sides of its sea: one flat model of 112
// vertices, each side's rock twelve quads with the rock's texture once across each, whose outer edges end about 2 pixels
// short of 4:3's, where a TV's overscan hid it, and the sea behind them showed past them. Each side's 12 outer vertices
// (the right rock's at x 938 to 941; the left's, turned half round, at 134 to 137 in a place of its own) go straight
// out by CLIFF_SEEN for each time the window is wider than 4:3, and CLIFF_SHORT at 4:3 itself, which closes those 2
// pixels. Their texture goes on at one rate for all of them, so the quads' shared edges stay joined; the game has it
// clamped, so the two rocks' tiles (the model's parts 0 and 3; the others are corals) are set to repeat. The submarines
// stop at 4:3's sides as they do there. The vertices are found as Day at the Races' lawn's are and moved only where they
// are as the game loads them (the file's scaled by 0.588) or as this leaves them, each time the model is queued, so a
// window resized mid-minigame follows. At most CLIFF_MOST, for a window of 5:1: a texture coordinate is an s16.
#define CLIFF_VERTICES 112
#define CLIFF_SHORT 35
#define CLIFF_SEEN 1118.0f
#define CLIFF_MOST 2824
// The texture's s for 100 of the model's units, about a quad's width.
#define CLIFF_TILE 1024
#define CLIFF_TILE_ACROSS 100
// The size of a model's part record.
#define MODEL_PART_SIZE 0x68

typedef struct {
    u8 vertex;
    s16 x;      // its x, y and s as the game loads it
    s16 y;
    s16 s;
} CliffEdge;

static const CliffEdge cliff_edges[] = {
    { 10, 941, -464, 1024 }, { 11, 938, -269, 1014 }, { 14, 938, -269, 1008 }, { 15, 938, -134, 1008 },
    { 18, 938, -134, 1020 }, { 19, 938, 0, 1020 }, { 22, 938, 0, 1014 }, { 23, 938, 134, 1014 },
    { 26, 938, 134, 1024 }, { 27, 938, 269, 1020 }, { 30, 938, 269, 1027 }, { 31, 938, 415, 1024 },
    { 64, 134, -207, 1014 }, { 65, 137, -356, 1024 }, { 68, 134, -103, 1008 }, { 69, 134, -207, 1008 },
    { 72, 134, 0, 1020 }, { 73, 134, -103, 1020 }, { 76, 134, 103, 1014 }, { 77, 134, 0, 1014 },
    { 80, 134, 207, 1020 }, { 81, 134, 103, 1024 }, { 84, 134, 291, 1024 }, { 85, 134, 207, 1027 },
};
#define CLIFF_EDGES (sizeof(cliff_edges) / sizeof(cliff_edges[0]))

static const u8 cliff_rocks[] = { 0, 3 };

static void widescreen_salvage_cliffs(u8* data) {
    ModelVtx* vertices = *(ModelVtx**)(data + 0x40);
    u8* parts = *(u8**)(data + MODEL_PARTS);
    f32 times = play_aspect_ratio() / (4.0f / 3.0f);
    s32 out = CLIFF_SHORT;
    u32 i;

    for (i = 0; i < CLIFF_EDGES; i++) {
        ModelVtx* v = &vertices[cliff_edges[i].vertex];

        if ((v->ob[0] < cliff_edges[i].x) || (v->ob[0] > cliff_edges[i].x + CLIFF_MOST) ||
            (v->ob[1] != cliff_edges[i].y)) {
            return;
        }
    }
    if (!bomb_field_in_rdram(parts)) {
        return;
    }
    if ((scene_zoomed > 0.0f) && !board_back_4x3() && (times > 1.0f)) {
        out += (s32)(CLIFF_SEEN * (times - 1.0f));
        out = (out > CLIFF_MOST) ? CLIFF_MOST : out;
    }
    for (i = 0; i < CLIFF_EDGES; i++) {
        ModelVtx* v = &vertices[cliff_edges[i].vertex];

        v->ob[0] = cliff_edges[i].x + out;
        v->tc[0] = cliff_edges[i].s + out * CLIFF_TILE / CLIFF_TILE_ACROSS;
    }
    for (i = 0; i < sizeof(cliff_rocks); i++) {
        u32* texture = *(u32**)(parts + cliff_rocks[i] * MODEL_PART_SIZE + MODEL_PART_TEXTURE);

        if (bomb_field_in_rdram(texture)) {
            tile_rope_tiles(texture, TILE_ROPE_CLAMP_S, 0);
        }
    }
}

// Deep Sea Salvage's light from the surface (file 0x4C000B), a sheet of shafts over its sea: a flat grid of ten columns
// 161 wide by five rows, x -807 to 807, its texture wrapping, which the game sways by 34 and scrolls in copies it makes
// each frame from these vertices. 4:3's sides are 592 out, and past about 1.7:1 the sheet's own ragged end came into
// view. Its outer vertices (the left column's in 0 to 19, the right's in 20 to 39, each with its partner at the column's
// inner side, vertex i's being i ^ 3) go out to the window's sides and SHAFT_SWAY more, the texture on at the sheet's own
// rate. Found and moved as the cliffs are. At most SHAFT_MOST, 5 times 4:3's width.
#define SHAFT_VERTICES 200
#define SHAFT_ENDS 40
#define SHAFT_EDGE 807
#define SHAFT_INNER 646
#define SHAFT_SEEN 600.0f
#define SHAFT_SWAY 60
#define SHAFT_MOST 3060
#define SHAFT_TILE 512
#define SHAFT_COLUMN_S 409

// Whether the sheet's vertex i, of its first 40, is at its end.
static s32 shaft_outer(s32 i) {
    return (i < SHAFT_ENDS / 2) == ((i & 3) < 2);
}

static void widescreen_salvage_shafts(ModelVtx* vertices) {
    f32 times = play_aspect_ratio() / (4.0f / 3.0f);
    s32 out = SHAFT_EDGE;
    s32 i;

    for (i = 0; i < SHAFT_ENDS; i++) {
        ModelVtx* v = &vertices[i];
        s32 side = (i < SHAFT_ENDS / 2) ? -1 : 1;

        if (!shaft_outer(i)) {
            continue;
        }
        if ((v->ob[0] * side < SHAFT_EDGE) || (v->ob[0] * side > SHAFT_MOST) ||
            (vertices[i ^ 3].ob[0] != side * SHAFT_INNER) || (vertices[i ^ 3].ob[1] != v->ob[1])) {
            return;
        }
    }
    if ((scene_zoomed > 0.0f) && !board_back_4x3() && (times > 1.0f)) {
        out = (s32)(SHAFT_SEEN * times) + SHAFT_SWAY;
        out = (out < SHAFT_EDGE) ? SHAFT_EDGE : (out > SHAFT_MOST) ? SHAFT_MOST : out;
    }
    for (i = 0; i < SHAFT_ENDS; i++) {
        s32 side = (i < SHAFT_ENDS / 2) ? -1 : 1;

        if (shaft_outer(i)) {
            vertices[i].ob[0] = side * out;
            vertices[i].tc[0] = ((side < 0) ? 0 : SHAFT_TILE) +
                                side * (out - SHAFT_EDGE) * SHAFT_COLUMN_S / (SHAFT_EDGE - SHAFT_INNER);
        }
    }
}

// Skateboard Scamper (0x2F): a block that rises and sinks in the floor hides its model and stops for good once it is 500
// units behind the players, past a 4:3 picture's side. A wider one still has its place in view, a black hole in the
// floor, so there the model stays, as it stood when it stopped. us.toml's hooks call this right after each has hidden
// its own. Only what is drawn: the block has stopped, and its floor no longer carries anyone, as in the game.
void scamper_block_passed(s16 model) {
    if (!board_back_4x3() && (play_aspect_ratio() > (4.0f / 3.0f) * 1.0075f)) {
        func_800298A4_2A4A4(model, MODEL_HIDDEN, 0);
    }
}

void shock_room_queued(u8* data, s32 on);
void scamper_hall_queued(u8* data, s32 on);
void toad_walkway_queued(u8* data, s32 on);

void widescreen_model_queued(u8* data) {
    f32 times = play_aspect_ratio() / (4.0f / 3.0f);
    ModelVtx* vertices;
    s32 out;
    u32 i;

    if (current_overlay == 0x14) {
        shock_room_queued(data, !board_back_4x3() && (times > 1.0f + 0.0075f));
        return;
    }
    if (current_overlay == 0x2F) {
        scamper_hall_queued(data, !board_back_4x3() && (times > 1.0f + 0.0075f));
        return;
    }
    if (current_overlay == 0x2E) {
        toad_walkway_queued(data, !board_back_4x3() && (times > 1.0f + 0.0075f));
        return;
    }
    if ((current_overlay == 0x38) && (data != NULL) && (*(u16*)(data + 0x14) == CAVE_VERTICES)) {
        widescreen_cave_wall(*(ModelVtx**)(data + 0x40));
        return;
    }
    if ((current_overlay == 0x3C) && (data != NULL) && (*(u16*)(data + 0x14) == CLIFF_VERTICES)) {
        widescreen_salvage_cliffs(data);
        return;
    }
    if ((current_overlay == 0x3C) && (data != NULL) && (*(u16*)(data + 0x14) == SHAFT_VERTICES)) {
        widescreen_salvage_shafts(*(ModelVtx**)(data + 0x40));
        return;
    }
    if ((current_overlay != 0x01) || (data == NULL) || (*(u16*)(data + 0x14) != HALL_VERTICES)) {
        return;
    }
    vertices = *(ModelVtx**)(data + 0x40);
    for (i = 0; i < HALL_EDGES; i++) {
        ModelVtx* outer = &vertices[hall_edges[i].outer];
        ModelVtx* inner = &vertices[hall_edges[i].inner];
        s32 side = (inner->ob[0] < 0) ? -1 : 1;

        if ((inner->ob[0] != side * HALL_INNER) || (outer->ob[0] * side < HALL_EDGE) || (outer->ob[1] != inner->ob[1]) ||
            (outer->ob[2] != inner->ob[2]) || ((side < 0) != (i < HALL_EDGES / 2))) {
            return;
        }
    }
    times = (times > HALL_WIDEST) ? HALL_WIDEST : times;
    out = (board_back_4x3() || (times <= 1.0f + 0.0075f)) ? HALL_EDGE : (s32)(HALL_SEEN * times + 0.5f);
    for (i = 0; i < HALL_EDGES; i++) {
        ModelVtx* outer = &vertices[hall_edges[i].outer];
        ModelVtx* inner = &vertices[hall_edges[i].inner];
        s32 side = (i < HALL_EDGES / 2) ? -1 : 1;

        outer->ob[0] = side * out;
        outer->tc[0] = inner->tc[0] + (hall_edges[i].s - inner->tc[0]) * (out - HALL_INNER) / (HALL_EDGE - HALL_INNER);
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
    f32 past = 120.0f * play_aspect_ratio() - 160.0f;

    if (past <= 0.0f) {
        return;
    }
    if (screen[0] > 160.0f) {
        screen[0] = (screen[0] - past > 160.0f) ? screen[0] - past : 160.0f;
    } else {
        screen[0] = (screen[0] + past < 160.0f) ? screen[0] + past : 160.0f;
    }
}

// A Bowser Space's (0x53) text box. The game opens Bowser's first line at y 45 of 240, above his eyes, and each of his
// later lines at y 80 (the overlay's other 15 callers of func_8005AAC0_5B6C0), across his eyes; zoomed whole with his
// room (zoomed_scenes) in a wide window, those later lines covered his face; there they open at his first line's y.
// Not zoomed (4:3, or 2D Backgrounds at Original), they stay at the game's y. func_8005AAC0_5B6C0 as the game has it,
// the y moved.
s16 func_800888A8_894A8(s16 x, s16 y, s16 w, s16 h, s32 a4, s32 a5);
void func_80089B2C_8A72C(s16 window, s32 value);
void func_8008D88C_8E48C(s16 window);
void func_80089284_89E84(s16 window, s32 a, s32 b);
void func_80089A48_8A648(s16 window, s32 value);

#define BOWSER_LINE_Y       0x50
#define BOWSER_FIRST_LINE_Y 0x2D

RECOMP_PATCH s16 func_8005AAC0_5B6C0(s16 x, s16 y, s16 w, s16 h) {
    s16 window;

    if ((current_overlay == 0x53) && (y == BOWSER_LINE_Y) && (scene_zoom() > 1.0f)) {
        y = BOWSER_FIRST_LINE_Y;
    }
    window = func_800888A8_894A8(x, y, w, h, 0, 0);
    func_80089B2C_8A72C(window, 0xC8);
    func_8008D88C_8E48C(window);
    func_80089284_89E84(window, 0x40, 0x40);
    func_80089A48_8A648(window, 0);
    return window;
}

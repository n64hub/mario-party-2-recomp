// What goes on past the sides of a minigame's painted picture held at its own 4:3 size (widescreen.c's held_scenes) in a
// wider window: blocks of the picture itself, as they are, never stretched and never turned over, drawn again side by
// side out to the window's (the engine's recomp_hud_scene_patches). Each block was picked from the part of the picture
// that has nothing of the arena in it, and where its edges meet the picture's, its own next copy's and the block's
// above it with the least step in color.

#include "patches.h"

// The engine's ScenePatch (lib/mario-party-engine/src/hud.cpp): how many rows its picture has, then a block of that
// picture, its left, top, width and height in pixels of the 4:3 screen, the left and top it is drawn again at, and how
// far on each next copy is, negative to the left, until the window's side.
typedef struct {
    f32 rows, x, y, w, h, to_x, to_y, step;
} ScenePatch;

typedef struct {
    u8 overlay;
    const ScenePatch* patches;
    s32 count;
} PatchedScene;

#define PATCHES(table) table, sizeof(table) / sizeof(table[0])

void recomp_hud_scene_patches(const ScenePatch* patches, s32 count, Gfx* lists, s32 commands);

// Grab Bag (0x07): the crowd of Shy Guys around the ring, a row of blocks for each height. They are in the picture's own
// pixels and move with it as the camera closes in on the players (mp2_grab_bag_picture).
static const ScenePatch grab_bag_sides[] = {
    { 240, 32, 4, 16, 40, 320, 0, 60 },
    { 240, 287, 18, 20, 40, 336, 0, 60 },
    { 240, 8, 4, 24, 40, 356, 0, 60 },
    { 240, 17, 18, 20, 40, -20, 0, -52 },
    { 240, 18, 2, 16, 40, -36, 0, -52 },
    { 240, 2, 2, 16, 40, -52, 0, -52 },
    { 240, 20, 6, 16, 36, 320, 40, 52 },
    { 240, 17, 20, 20, 36, 336, 40, 52 },
    { 240, 4, 6, 16, 36, 356, 40, 52 },
    { 240, 29, 0, 16, 36, -16, 40, -52 },
    { 240, 10, 0, 20, 36, -36, 40, -52 },
    { 240, 45, 0, 16, 36, -52, 40, -52 },
    { 240, 14, 36, 20, 26, 320, 76, 20 },
    { 240, 17, 36, 16, 26, -16, 76, -16 },
    { 240, 4, 146, 24, 28, 320, 102, 40 },
    { 240, 302, 144, 16, 28, 344, 102, 40 },
    { 240, 1, 146, 24, 28, -24, 102, -40 },
    { 240, 302, 144, 16, 28, -40, 102, -40 },
    { 240, 302, 148, 16, 35, 320, 130, 56 },
    { 240, 3, 150, 24, 35, 336, 130, 56 },
    { 240, 276, 172, 16, 35, 360, 130, 56 },
    { 240, 1, 174, 24, 35, -24, 130, -80 },
    { 240, 278, 174, 40, 35, -64, 130, -80 },
    { 240, 25, 174, 16, 35, -80, 130, -80 },
    { 240, 285, 173, 20, 37, 320, 165, 92 },
    { 240, 271, 179, 40, 37, 340, 165, 92 },
    { 240, 13, 199, 32, 37, 380, 165, 92 },
    { 240, 12, 197, 32, 37, -32, 165, -96 },
    { 240, 273, 195, 40, 37, -72, 165, -96 },
    { 240, 2, 167, 24, 37, -96, 165, -96 },
    { 240, 1, 174, 32, 38, 320, 202, 112 },
    { 240, 13, 198, 40, 38, 352, 202, 112 },
    { 240, 277, 172, 40, 38, 392, 202, 112 },
    { 240, 276, 170, 16, 38, -16, 202, -80 },
    { 240, 11, 196, 40, 38, -56, 202, -80 },
    { 240, 292, 170, 24, 38, -80, 202, -80 },
};

// Hot Bob-omb (0x0D): the crowd of Bob-ombs around the ring, a row of blocks for each height, and the row of black
// Bob-ombs along the bottom, a picture of its own drawn over the players (112 rows from line 144 on, its last 16
// below the screen).
static const ScenePatch hot_bob_omb_sides[] = {
    { 240, 1, 0, 64, 38, 320, 0, 124 },
    { 240, 256, 2, 20, 38, 384, 0, 124 },
    { 240, 276, 2, 40, 38, 404, 0, 124 },
    { 240, 298, 0, 20, 38, -20, 0, -92 },
    { 240, 258, 0, 40, 38, -60, 0, -92 },
    { 240, 2, 0, 32, 38, -92, 0, -92 },
    { 240, 1, 38, 24, 34, 320, 38, 88 },
    { 240, 255, 10, 40, 34, 344, 38, 88 },
    { 240, 295, 10, 24, 34, 384, 38, 88 },
    { 240, 298, 38, 20, 34, -20, 38, -92 },
    { 240, 2, 2, 24, 34, -44, 38, -92 },
    { 240, 150, 0, 48, 34, -92, 38, -92 },
    { 240, 15, 28, 24, 30, 320, 72, 48 },
    { 240, 287, 32, 24, 30, 344, 72, 48 },
    { 240, 1, 34, 32, 30, -32, 72, -88 },
    { 240, 287, 34, 32, 30, -64, 72, -88 },
    { 240, 14, 30, 24, 30, -88, 72, -88 },
    { 240, 3, 146, 20, 30, 320, 102, 20 },
    { 240, 3, 146, 20, 30, -20, 102, -20 },
    { 240, 3, 176, 24, 34, 320, 132, 68 },
    { 240, 292, 170, 20, 34, 344, 132, 68 },
    { 240, 7, 176, 24, 34, 364, 132, 68 },
    { 240, 287, 174, 32, 34, -32, 132, -84 },
    { 240, 292, 170, 20, 34, -52, 132, -84 },
    { 240, 1, 176, 32, 34, -84, 132, -84 },
    { 240, 2, 180, 40, 34, 320, 166, 112 },
    { 240, 274, 194, 40, 34, 360, 166, 112 },
    { 240, 3, 198, 32, 34, 400, 166, 112 },
    { 240, 3, 174, 24, 34, -24, 166, -24 },
    { 240, 1, 190, 40, 40, 320, 200, 112 },
    { 240, 279, 188, 40, 40, 360, 200, 112 },
    { 240, 2, 192, 32, 40, 400, 200, 112 },
    { 240, 284, 188, 32, 40, -32, 200, -72 },
    { 240, 23, 196, 20, 40, -52, 200, -72 },
    { 240, 3, 196, 20, 40, -72, 200, -72 },
    { 112, 10, 144, 96, 112, 320, 144, 256 },
    { 112, 106, 144, 96, 112, 416, 144, 256 },
    { 112, 203, 144, 64, 112, 512, 144, 256 },
    { 112, 16, 144, 128, 112, -128, 144, -288 },
    { 112, 205, 144, 96, 112, -224, 144, -288 },
    { 112, 145, 144, 64, 112, -288, 144, -288 },
};

static const PatchedScene patched_scenes[] = {
    { 0x07, PATCHES(grab_bag_sides) },
    { 0x0D, PATCHES(hot_bob_omb_sides) },
};

// The engine's eight lists (PATCH_LISTS) the copies are drawn from, one for each picture in turn, three commands a copy
// and one more for each of the picture's rectangles: as many as the
// larger of them, Grab Bag, takes at 32:9 before its camera closes in, and a few more.
#define PATCH_COMMANDS 5000

static Gfx patch_lists[8][PATCH_COMMANDS];

// widescreen_overlay, after recomp_hud_scene_zoom, for a scene held whole at 4:3 (held_scenes).
void scene_patches_overlay(s32 overlay) {
    u32 i;

    for (i = 0; i < sizeof(patched_scenes) / sizeof(patched_scenes[0]); i++) {
        if (patched_scenes[i].overlay == overlay) {
            recomp_hud_scene_patches(patched_scenes[i].patches, patched_scenes[i].count, &patch_lists[0][0],
                                     PATCH_COMMANDS);
        }
    }
}

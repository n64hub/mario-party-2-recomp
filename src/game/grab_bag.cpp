// Grab Bag's arena, the crowd, the ring and its floor, is a 320 by 240 picture that func_80104D8C_10E39C_GrabBag draws
// grown 1 to 5 times about the screen's middle as the minigame's camera closes in on the players, and moved as far as
// the camera's viewport is from the screen's middle; func_801054D4_10EAE4_GrabBag draws the ring's front rows again so,
// over the players. In a wide window the picture is held at its 4:3 proportions and blocks of its crowd go on past it
// (patches/scene_patches.c), which have to grow and move with it.
//
// mp2_grab_bag_picture(scale, camera, rows), from us.toml's hooks as each of the two starts, with its own arguments (the
// scale's bits and the camera's index), tells the engine where that picture's own pixel 0, 0 is on the 4:3 screen and
// how big one of its pixels is (mp_hud_patches_picture, lib/mario-party-engine/src/hud.cpp). rows is the picture's rows
// as its blocks name it, 1 for the front rows, which have none.

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "recomp.h"

extern "C" void mp_hud_patches_picture(uint8_t* rdram, float rows, float x, float y, float scale);

namespace {

// The cameras (the pointer at D_800C9B80_CA780, 0x2B8 bytes each), each one's viewport's middle at 0x3C and 0x40, in
// quarter pixels as a viewport's are, the screen's middle being 640, 480.
constexpr uint32_t CAMERAS = 0x800C9B80;
constexpr int32_t CAMERA_BYTES = 0x2B8;
constexpr int32_t VIEW_X = 0x3C;
constexpr int32_t VIEW_Y = 0x40;

float as_float(int32_t bits) {
    float f;
    std::memcpy(&f, &bits, sizeof(f));
    return f;
}

} // namespace

extern "C" void mp2_grab_bag_picture(uint8_t* rdram, uint32_t scale, int32_t camera, float rows) {
    gpr view = (gpr)(int32_t)MEM_W(0, (gpr)(int32_t)CAMERAS);
    if (view == 0) {
        return;
    }
    view += camera * CAMERA_BYTES;
    float times = std::clamp(as_float((int32_t)scale), 1.0f, 5.0f);
    float x = (as_float(MEM_W(VIEW_X, view)) - 640.0f) / 4.0f - (times - 1.0f) * 160.0f;
    float y = (as_float(MEM_W(VIEW_Y, view)) - 480.0f) / 4.0f - (times - 1.0f) * 120.0f;
    mp_hud_patches_picture(rdram, rows, x, y, times);
}

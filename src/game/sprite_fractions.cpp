// A basic sprite (esp: espPosSet, espMain) holds its place as two s16s, so a game that works its place out as floats
// gives it only whole pixels, which espMain hands its sprite group each frame (SprPosSet, floats at 0x48 of its
// member). The cloud signs that ask "How many will play this time?" (overlay 0x58, before Mini-Game Land and a board)
// are 3D models that slide along their rails and swing to a stop, each with a cloud and its player icons, two basic
// sprites, put at where the sign's "cl_panel" part is on the screen each frame (func_801104FC_37BBFC_MinigameParkSetup
// and func_80108BA8_3742A8_MinigameParkSetup, from the floats at 0x801137B0). Truncated to whole pixels, the cloud
// and icons stood still for a frame or two and then jumped a pixel, four or five at a window's height, while the 3D
// sign and its clamp moved on smoothly: the icons jittered against their sign as it slid in, settled and slid out
// (n64hub/mario-party-2-recomp#400).
//
// mp2_sprite_fraction(index, place, down) is told the float place a basic sprite was just given (as whole pixels), x
// and y at place with down added to y, and
// mp2_sprite_fraction_apply(index), after espMain's SprPosSet of that sprite, puts the floats in its member in place
// of the whole pixels, so the engine's sprite code (mp_hud_sprite_fraction, lib/mario-party-engine/src/hud.cpp)
// glides it by quarter pixels. Only while the sprite is still at those whole pixels, and once: a place given again
// without a fraction, or another sprite in the slot, is left as the game gave it.

#include <cmath>
#include <cstdint>
#include <cstring>

#include "recomp.h"

// The basic sprites' table (0x24 bytes each, their x and y s16s at 0xA and 0xC) and the sprite groups' (0x800FA1B0,
// each group's first member at 0xC, its place the floats at 0x48).
#define ESP_TABLE 0x800F93FC
#define ESP_BYTES 0x24
#define ESP_X 0xA
#define ESP_Y 0xC
#define ESP_GROUP 0x4
#define GROUPS 0x800FA1B0
#define GROUP_MEMBERS 0xC
#define MEMBER_X 0x48
#define MEMBER_Y 0x4C

namespace {

struct Fraction {
    bool set;
    float x;
    float y;
};

constexpr int MAX_SPRITES = 512;
Fraction fractions[MAX_SPRITES];

int32_t as_bits(float f) {
    int32_t bits;
    std::memcpy(&bits, &f, sizeof(bits));
    return bits;
}

float as_float(int32_t bits) {
    float f;
    std::memcpy(&f, &bits, sizeof(f));
    return f;
}

} // namespace

extern "C" void mp2_sprite_fraction(uint8_t* rdram, int32_t index, gpr place, float down) {
    if (index < 0 || index >= MAX_SPRITES) {
        return;
    }
    float x = as_float(MEM_W(0, place));
    float y = as_float(MEM_W(4, place)) + down;
    if (!std::isfinite(x) || !std::isfinite(y)) {
        return;
    }
    fractions[index] = { true, x, y };
}

extern "C" void mp2_sprite_fraction_apply(uint8_t* rdram, int32_t index) {
    if (index < 0 || index >= MAX_SPRITES || !fractions[index].set) {
        return;
    }
    Fraction f = fractions[index];
    fractions[index].set = false;
    gpr esp = (gpr)(int32_t)MEM_W(0, (gpr)(int32_t)ESP_TABLE) + index * ESP_BYTES;
    // The whole pixels espPosSet was given (trunc.w.s, toward 0, as an s16).
    if ((int16_t)MEM_H(ESP_X, esp) != (int16_t)(int32_t)f.x || (int16_t)MEM_H(ESP_Y, esp) != (int16_t)(int32_t)f.y) {
        return;
    }
    int16_t group = (int16_t)MEM_H(ESP_GROUP, esp);
    if (group < 0) {
        return;
    }
    gpr groups = (gpr)(int32_t)MEM_W(group * 4, (gpr)(int32_t)GROUPS);
    if (groups == 0) {
        return;
    }
    gpr member = (gpr)(int32_t)MEM_W(GROUP_MEMBERS, groups);
    if (member == 0) {
        return;
    }
    MEM_W(MEMBER_X, member) = as_bits(f.x);
    MEM_W(MEMBER_Y, member) = as_bits(f.y);
}

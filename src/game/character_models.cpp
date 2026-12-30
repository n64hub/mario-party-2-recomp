// Character Models, an option on the General tab (lib/mario-party-engine's src/character_models.cpp words it): High
// Detail, the default, draws each character with their high detail model everywhere, a board's player pieces and its
// costumes too, and Original with the model a scene picks, as on the console (a board's pieces are the low one).
//
// Each of the six characters has three models, high, medium and low detail, files 0xD1, 0xD2 and 0xD3 in the
// character's directory of the game's file system (directories 2 to 7), and a low and a high model for each of the
// five costume boards: 0xD4 and 0xD5, 0xD6 and 0xD7, 0xD8 and 0xD9, 0xDA and 0xDB, 0xDC and 0xDD, low first (the high
// one about twice the low one's size for every character). The game keeps the first three in a table in main at
// 0x800CD438, 0x18 bytes a character (by GwPlayer's chr): the directory's file id (dir << 16) at 0x4, then the low
// model's file number at 0x8, the high's at 0xC and the medium's at 0x10. A scene, a board's piece included, takes the
// one it wants from that table or a board's own and reads it with DataRead or DataReadTemp (the only two that read the
// file system), so us.toml's hooks at the start of both ask mp2_character_model_file for the file to read in its
// place: a character's low or medium model is its high one, a costume's low model its high one. The models share the
// character's skeleton and motions, so any of them plays them.
//
// All but the face. A scene animates a character's face (the eyes) with func_80024938_25538(model, chr, flags), which
// picks the face by the detail in flags (0xC0: 0 low, 0x40 medium, 0x80 high): the face texture's name from a table of
// six a detail at 0x800C9C68 (high, `c000l_0_DEF` to `c005l_0_DEF`), 0x800C9C80 (medium, the same names) and 0x800C9C98
// (low, `c000n_0_DEF` to `c005n_0_DEF`), and the animation's file from 0x800C9CB0's rows, by detail: 0xDE the low
// model's, 0xDF the other two's. A costume's models name their face textures as the character's own do, the low one
// `n`, the high one `l`. The high model has no texture of the low one's name, so the face's animation would find none
// and the eyes would never move. So where the model is swapped, mp2_character_model_file reads 0xDF for 0xDE, and
// us.toml's hooks at the start of func_8003D8F0_3E4F0 and func_8003DBE8_3E7E8 (model, data, 0, texture name), which
// make a face's animation and set it playing on the model's texture of that name, ask mp2_character_face_name for the
// high table's name in place of a low one's.
//
// A scene's models are swapped or not as a whole, from when the scene sets its 3D up (func_800277B0_283B0, which omMain
// calls once omOvlGotoEx has asked for 3D buffers of other sizes than the last, and whose start
// mp2_character_models_setup is hooked to), since its models and their faces must agree. When the option is changed,
// a model read in the scene makes the first of those sizes (a u16 at 0x800FFDF2) odd, a size no scene asks for, so the
// next scene that names its sizes (omOvlGotoEx, by its flags 1, 2 or 4) finds them changed, names them again
// (func_8007935C_79F5C, which writes the even size) and sets its 3D up again with the option's value.

#include <cstdint>

#include "recomp.h"
#include "../../lib/mario-party-engine/src/character_models.h"

namespace {
    constexpr gpr MODEL_TABLE = (gpr)(int32_t)0x800CD438;
    constexpr int CHARACTERS = 6;
    constexpr int ROW = 0x18;
    constexpr int DIR = 0x4;
    constexpr int LOW = 0x8;
    constexpr int HIGH = 0xC;
    constexpr int MEDIUM = 0x10;

    // The costumes' models, low and high in pairs.
    constexpr uint32_t COSTUME_FIRST = 0xD4;
    constexpr uint32_t COSTUME_LAST = 0xDD;

    // The face's animation: the low model's, the medium and high models'.
    constexpr uint32_t LOW_FACE = 0xDE;
    constexpr uint32_t FACE = 0xDF;
    // The face textures' names, a pointer a character.
    constexpr gpr LOW_FACE_NAMES = (gpr)(int32_t)0x800C9C98;
    constexpr gpr HIGH_FACE_NAMES = (gpr)(int32_t)0x800C9C68;

    // The first of the 3D buffers' sizes the next scene asks for.
    constexpr gpr SIZE_WANTED = (gpr)(int32_t)0x800FFDF2;

    // Whether the scene's models are swapped, from when it set its 3D up (or from the first file read, before any).
    bool set = false;
    bool swapping = false;

    bool same_name(uint8_t* rdram, gpr a, gpr b) {
        for (int i = 0; i < 32; i++) {
            char ca = (char)MEM_B(i, a);
            if (ca != (char)MEM_B(i, b)) {
                return false;
            }
            if (ca == 0) {
                return true;
            }
        }
        return false;
    }
}

// A scene sets its 3D up: its models are swapped or not by the option now.
extern "C" void mp2_character_models_setup(uint8_t* rdram) {
    set = true;
    swapping = mp_character_models::high();
    MEM_H(0, SIZE_WANTED) = MEM_HU(0, SIZE_WANTED) & ~1;
}

// The file id (dir << 16 | file) DataRead or DataReadTemp reads in place of the one asked for.
extern "C" uint32_t mp2_character_model_file(uint8_t* rdram, uint32_t file) {
    // The first file read, or a match's first: it plays by the host's option.
    if (mp_character_models::match_began() || !set) {
        set = true;
        swapping = mp_character_models::high();
    }
    if (mp_character_models::high() != swapping) {
        MEM_H(0, SIZE_WANTED) = MEM_HU(0, SIZE_WANTED) | 1;
    }
    if (!swapping) {
        return file;
    }
    uint32_t dir = file & 0xFFFF0000;
    for (int c = 0; c < CHARACTERS; c++) {
        gpr row = MODEL_TABLE + c * ROW;
        if ((uint32_t)MEM_W(DIR, row) != dir) {
            continue;
        }
        uint32_t number = file & 0xFFFF;
        if (number == (uint32_t)MEM_W(LOW, row) || number == (uint32_t)MEM_W(MEDIUM, row)) {
            return dir | (uint32_t)MEM_W(HIGH, row);
        }
        if (number >= COSTUME_FIRST && number <= COSTUME_LAST && ((number - COSTUME_FIRST) & 1) == 0) {
            return dir | (number + 1);
        }
        if (number == LOW_FACE) {
            return dir | FACE;
        }
        return file;
    }
    return file;
}

// The texture name func_8003D8F0_3E4F0 and func_8003DBE8_3E7E8 look for in place of the one asked for: a character's
// low model's face is the high one's.
extern "C" gpr mp2_character_face_name(uint8_t* rdram, gpr name) {
    if (!swapping || name == 0) {
        return name;
    }
    for (int c = 0; c < CHARACTERS; c++) {
        if (same_name(rdram, name, (gpr)MEM_W(c * 4, LOW_FACE_NAMES))) {
            return (gpr)MEM_W(c * 4, HIGH_FACE_NAMES);
        }
    }
    return name;
}

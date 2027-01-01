// A faded model (a character or a prop the game draws see-through, such as whatever stands under Crane Game's beam): the game blends each of its triangles over what is behind it without writing their depth, so where
// two of its triangles overlap the picture gets two blends and where they meet at a seam the model's inside or far
// side shows through it, which draws its edges as light and dark lines. The console draws it so too
// (n64hub/mario-party-2-recomp#117), but at a higher resolution the lines are many pixels wide and plain to see. So
// such a part is drawn twice: first its depth alone, then its colour where that depth is the nearest, which gives each
// of its pixels one blend, of its nearest surface.
//
// The depth the first pass writes is the model's own: on the console nothing after the model sees it, and the beam
// drawn later over a faded pipe would stop at the pipe's surface if it did. So both passes are drawn between
// gEXPushDepth and gEXPopDepth, which have RT64 copy the depth buffer aside before them and back after them.
//
// The models' queue in func_800322BC_32EBC draws each part with func_800319EC_325EC(model, node, place), after it
// sets D_800F64C4_F70C4 to the place's attributes (its word at 0x50). A part with attribute 0x1 is drawn from the
// display list the game built for the node when the model was made (the model's word at 0x3C points at them), as a
// call (G_DL) that is the last command func_800319EC_325EC writes; a faded model has lists of its own, built with the
// faded render modes. The hook before the queue's call (us.toml) calls func_800319EC_325EC once more first, for the
// depth, and after each of the two calls the part's G_DL is replaced with the commands of its list, copied in with
// their render modes changed for that pass.
//
// A faded material (a blend that compares depth and does not write it, not a decal) is, in the first pass, one that
// writes depth and leaves the picture as it was (IN x 0 + MEMORY x 1), and in the second itself: between gEXPushDepth
// and gEXPopDepth, RT64 draws what compares depth and writes none a hair nearer, so it blends where its depth is the
// one the first pass wrote and not behind it. A decal (ZMODE_DEC) would too, but RT64 reads the depth buffer as a
// texture for a decal, which at a high resolution costs a frame its pace once a scene has dozens of parts. Its other
// materials draw nothing in the first pass (the same blend, with no depth) and are as they were in the second. A part
// with no faded material is drawn as it was, once.
//
// gEXPopDepth takes back the depth of those other materials too, which on the console stays: Bumper Balls' island is
// one list, its sand, rocks and grass opaque and one material see-through, and without its depth the sea, drawn after
// it, covered it, and a player who fell behind it showed through it (n64hub/mario-party-trinity-recomp#1059). So a
// part that also has a material writing depth is drawn a third time, after gEXPopDepth: the depth of those materials
// alone, the picture left as it was. What the part leaves in the depth buffer is then what the game's own draw does.
//
// Graphics' See-Through Models setting (src/game/config.cpp) turns it off: Original draws each part once, as the game
// does.

#include <cstdint>

#include "recomp.h"

#define F3DEX_GBI_2
#include "rt64_extended_gbi.h"

extern "C" int mp2_see_through_smooth(void);

namespace {
    constexpr uint32_t Z_CMP = 0x10;
    constexpr uint32_t Z_UPD = 0x20;
    constexpr uint32_t IM_RD = 0x40;
    constexpr uint32_t ZMODE_MASK = 0xC00;
    constexpr uint32_t ZMODE_DEC = 0xC00;
    constexpr uint32_t FORCE_BL = 0x4000;
    // P = IN, A = 0, M = MEMORY, B = 1, in both cycles.
    constexpr uint32_t BLEND_KEEP = 0x0F5A0000;
    // What of a render mode is not the blender, its depth or memory read: anti-aliasing and coverage.
    constexpr uint32_t COVERAGE = 0x33C8;
    // What of a render mode is its depth: compared, written, and how.
    constexpr uint32_t DEPTH_BITS = Z_CMP | Z_UPD | ZMODE_MASK;

    // G_SETOTHERMODE_L of the whole render mode, G_DL (a call; 0xDE01 is a branch), G_ENDDL.
    constexpr uint32_t SET_RENDER_MODE = 0xE200001C;
    constexpr uint32_t CALL = 0xDE000000;
    constexpr uint8_t OP_DL = 0xDE;
    constexpr uint8_t OP_ENDDL = 0xDF;
    // The longest list copied, in commands: the lists are some tens of them.
    constexpr int MAX_COMMANDS = 2048;
    // The commands written around a part's two copies: gEXEnable and gEXPushDepth before them, gEXPopDepth after.
    constexpr int DEPTH_COMMANDS = 3;

    // D_800F64C4_F70C4, the attributes of the place being drawn.
    constexpr gpr DRAW_ATTR = (gpr)(int32_t)0x800F64C4;
    constexpr gpr GFX = (gpr)(int32_t)0x800FDBCC;
    // The frame's display list starts at D_800FDBD0_FE7D0 and has D_8010116E_101D6E times 64 bytes, as the end of
    // func_800319EC_325EC checks.
    constexpr gpr GFX_START = (gpr)(int32_t)0x800FDBD0;
    constexpr gpr GFX_SIZE = (gpr)(int32_t)0x8010116E;

    // KEPT_DEPTH is the third: the depth of the materials that write it themselves.
    enum class Pass { NONE, DEPTH, COLOUR, KEPT_DEPTH };
    Pass pass = Pass::NONE;
    // Whether the part has such a material.
    bool keeps_depth = false;
    uint32_t list = 0;
    uint32_t start = 0;

    bool faded(uint32_t mode) {
        return ((mode & FORCE_BL) != 0) && ((mode & Z_CMP) != 0) && ((mode & Z_UPD) == 0) &&
            ((mode & ZMODE_MASK) != ZMODE_DEC);
    }

    uint32_t k0(uint32_t addr) {
        return ((addr & 0xFF000000u) == 0) ? (addr | 0x80000000u) : addr;
    }

    // The number of commands of a list before its G_ENDDL, if it is one that can be copied: in RDRAM, calling no other
    // list, and with a faded material. Otherwise 0. Sets keeps_depth.
    int commands(uint8_t* rdram, uint32_t dl) {
        if ((k0(dl) & 0xFF800000u) != 0x80000000u) {
            return 0;
        }
        bool any = false;
        keeps_depth = false;
        for (int i = 0; i < MAX_COMMANDS; i++) {
            gpr at = (gpr)(int32_t)(k0(dl) + i * 8);
            uint32_t w0 = (uint32_t)MEM_W(0, at);
            uint8_t op = (uint8_t)(w0 >> 24);
            if (op == OP_ENDDL) {
                return any ? i : 0;
            }
            if (op == OP_DL) {
                return 0;
            }
            if (w0 == SET_RENDER_MODE) {
                uint32_t mode = (uint32_t)MEM_W(4, at);
                any |= faded(mode);
                keeps_depth |= (mode & Z_UPD) != 0;
            }
        }
        return 0;
    }

    uint32_t pass_mode(uint32_t mode) {
        if (pass == Pass::DEPTH) {
            uint32_t depth = faded(mode) ? (Z_CMP | Z_UPD) : 0;
            return BLEND_KEEP | FORCE_BL | IM_RD | depth | (mode & COVERAGE);
        }
        if (pass == Pass::KEPT_DEPTH) {
            uint32_t depth = ((mode & Z_UPD) != 0) ? (mode & DEPTH_BITS) : 0;
            return BLEND_KEEP | FORCE_BL | IM_RD | depth | (mode & COVERAGE);
        }
        return mode;
    }

    void put(uint8_t* rdram, gpr& to, const GfxCommand& command) {
        MEM_W(0, to) = (int32_t)command.values.word0;
        MEM_W(4, to) = (int32_t)command.values.word1;
        to += 8;
    }

    // The part's list's commands for this pass. Returns the last render mode the list itself sets.
    uint32_t put_list(uint8_t* rdram, gpr& to) {
        uint32_t last = 0;
        for (int i = 0; ; i++) {
            gpr from = (gpr)(int32_t)(k0(list) + i * 8);
            uint32_t w0 = (uint32_t)MEM_W(0, from);
            if ((w0 >> 24) == OP_ENDDL) {
                return last;
            }
            uint32_t w1 = (uint32_t)MEM_W(4, from);
            if (w0 == SET_RENDER_MODE) {
                last = w1;
                w1 = pass_mode(w1);
            }
            MEM_W(0, to) = (int32_t)w0;
            MEM_W(4, to) = (int32_t)w1;
            to += 8;
        }
    }

    // The part's G_DL, the last command func_800319EC_325EC wrote, replaced with its list's commands for this pass: the
    // depth pass's after gEXEnable and gEXPushDepth, the colour pass's with gEXPopDepth after them and,
    // where the part has materials that write depth, the commands that write theirs again.
    bool copy(uint8_t* rdram) {
        uint32_t gfx = (uint32_t)MEM_W(0, GFX);
        if ((gfx < start + 8) || ((uint32_t)MEM_W(-8, (gpr)(int32_t)gfx) != CALL) ||
            ((uint32_t)MEM_W(-4, (gpr)(int32_t)gfx) != list)) {
            return false;
        }
        gpr to = (gpr)(int32_t)(gfx - 8);
        if (pass == Pass::DEPTH) {
            GfxCommand command;
            gEXEnable(&command);
            put(rdram, to, command);
            gEXPushDepth(&command);
            put(rdram, to, command);
        }
        put_list(rdram, to);
        if (pass == Pass::COLOUR) {
            GfxCommand command;
            gEXPopDepth(&command);
            put(rdram, to, command);
            if (keeps_depth) {
                // And the render mode left as the list leaves it, for a part that goes on with it.
                pass = Pass::KEPT_DEPTH;
                uint32_t last = put_list(rdram, to);
                MEM_W(0, to) = (int32_t)SET_RENDER_MODE;
                MEM_W(4, to) = (int32_t)last;
                to += 8;
            }
        }
        MEM_W(0, GFX) = (int32_t)to;
        return true;
    }
}

// mp2_faded_draw_begin(model, node): before the queue draws a place's part. Whether it is a faded one that can be
// drawn in two passes; if so its depth pass is next.
extern "C" int mp2_faded_draw_begin(uint8_t* rdram, gpr model, int32_t node) {
    pass = Pass::NONE;
    if (((MEM_W(0, DRAW_ATTR) & 1) == 0) || !mp2_see_through_smooth()) {
        return 0;
    }
    // A node with attribute 0x06000000 is drawn otherwise (func_800319EC_325EC's first branch).
    gpr nodes = (gpr)MEM_W(0x64, model);
    if ((MEM_W(node * 0x68 + 0x50, nodes) & 0x06000000) != 0) {
        return 0;
    }
    gpr table = (gpr)MEM_W(0x3C, model);
    list = (uint32_t)MEM_W(node * 4, table);
    if (list == 0) {
        return 0;
    }
    int n = commands(rdram, list);
    if (n == 0) {
        return 0;
    }
    // Room for the three passes' copies, the depth commands and what func_800319EC_325EC writes around them, which is a
    // few commands.
    start = (uint32_t)MEM_W(0, GFX);
    uint32_t end = (uint32_t)MEM_W(0, GFX_START) + ((uint32_t)MEM_HU(0, GFX_SIZE) << 6);
    if ((start >= end) || (end - start < (uint32_t)(3 * n + DEPTH_COMMANDS + 64) * 8)) {
        return 0;
    }
    pass = Pass::DEPTH;
    return 1;
}

// mp2_faded_draw_colour(): after the depth pass's draw. If its list could not be copied, the commands it wrote are
// taken back and the part is drawn once, as it was.
extern "C" void mp2_faded_draw_colour(uint8_t* rdram) {
    if (pass != Pass::DEPTH) {
        return;
    }
    if (!copy(rdram)) {
        MEM_W(0, GFX) = (int32_t)start;
        pass = Pass::NONE;
        return;
    }
    pass = Pass::COLOUR;
}

// mp2_faded_draw_end(): after the queue's own draw of the part, its colour pass.
extern "C" void mp2_faded_draw_end(uint8_t* rdram) {
    if ((pass == Pass::COLOUR) && !copy(rdram)) {
        // Drawn as the game wrote it, but the depth the first pass wrote still goes back.
        GfxCommand command;
        gEXPopDepth(&command);
        gpr to = (gpr)MEM_W(0, GFX);
        put(rdram, to, command);
        MEM_W(0, GFX) = (int32_t)to;
    }
    pass = Pass::NONE;
}

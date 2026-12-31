// Online play: this game's part of the engine's netplay (lib/mario-party-engine/src/netplay/engine_native.h), filled in
// before the first frame (marioparty2::init_netplay). patches/netplay.c is the patch half: func_80016F54_17B54, the pad
// flush, hands the engine this PC's controllers and the frame's facts and plays every PC's.
//
// - The noise list: the game memory two PCs in step may hold differently without the game differing (the screen
//   buffers, the sound, the threads' stacks and queues), each range with why. The desync checker leaves it out.
// - The dynamic noise, worked out each frame from game memory: background tiles on their way, the drawing lists with
//   their matrices and vertices, which a window's shape changes, the cameras' viewports, and the heaps' free blocks.
// - The settings a match plays the host's of, on every PC, to stay in step: Board Movement, Map Scrolling and Character Models change what
//   the game does, 2D Backgrounds what the zoomed scenes write and Message Box Text what a message box writes of its
//   sprites. What reads them asks the engine's src/match_settings.h.
// - The natives patches/netplay.c calls, and the play widening us.toml's hooks that move what stays in game memory
//   read (mp2_play_widening).
//
// Desktop builds only (online play has no web build); the web build has the natives as stubs that say "off".
//
// After drwienerful's online play for these games (GPL-3.0): his Mario Party 3 mod's noise list and dynamic noise,
// through mario-party-3-recomp's and mario-party-recomp's src/game/netplay.cpp. His Mario Party 2 mod wasn't readable
// here, so this game's ranges are found from its memory map and this game's test runs, each with its reason.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "recomp.h"
#include "marioparty2.h"

namespace mp_display_list {
float play_aspect();  // the engine's src/aspect_ratio.cpp: the match's shape, out of one the window's
}

#ifndef __EMSCRIPTEN__

#include "engine_native.h"

namespace {

using netplay::NoiseRange;
using netplay::Range;

constexpr uint32_t KSEG0 = 0x80000000u;
constexpr uint32_t RDRAM_END = 0x80800000u;

// A range by its addresses (end excluded), when (-1 always, else the bit of patches/netplay.c's noise mask: 0 a
// board's tile loader runs) and why.
NoiseRange noise(uint32_t start, uint32_t end, int when, const char* reason) {
    NoiseRange r;
    r.range.start = start - KSEG0;
    r.range.end = end - KSEG0;
    r.when = when;
    r.reason = reason;
    return r;
}

std::vector<NoiseRange> noise_list() {
    return {
        // Threads: an OSThread holds the runtime's own pointers and its links say which thread waits on what
        // (timing); the system threads' stacks are scratch that real-time code leaves differently.
        noise(0x800d53f0, 0x800d5750, -1, "the idle and main OSThreads (made at boot, 0x80000460): the runtime's pointers"),
        noise(0x800d8bf0, 0x800d91c0, -1, "the fault thread, its stack and queue (func_8001C45C_1D05C)"),
        noise(0x800d91c0, 0x800db5c0, -1, "the graphics thread's stack (func_8001CB00_1D700)"),
        noise(0x800dff48, 0x800e12c0, -1,
              "the board picture's threads 0x65 and 0x64 and their stacks (func_800513FC_51FFC): real-time loading"),
        // A tile sent on one frame is taken back on the next (patches/background.c), so at the pad flush between them each
        // PC's threads have come a different way with it. The game's own drain waits for every tile, so what it reads
        // is the same. Two copies on Pirate Land: only 0x800E12C0 differed, one's thread 0x64 not back at its queue yet.
        noise(0x800dfe68, 0x800dfe80, -1, "D_800DFE68_E0A68, the tiles to read: its count, its waiting thread (0x65)"),
        noise(0x800e12c0, 0x800e12d8, -1,
              "D_800E12C0_E1EC0, the tiles to unpack: its count, its waiting thread (0x64)"),
        noise(0x800e13a0, 0x800e13b8, -1, "D_800E13A0_E1FA0, the tiles unpacked, which the game's drain waits for"),
        noise(0x800df9d0, 0x800df9d4, -1, "D_800DF9D0, the tile thread 0x64 (func_800512F8_51EF8) has in hand, its own"),
        noise(0x800f9058, 0x800f9208, -1, "the graphics thread's OSThread"),
        noise(0x800eb910, 0x800ed608, -1,
              "the scheduler's clients, queues, threads 0x11-0x13 and counters (func_8007E2A0_7EEA0), the SI manager's "
              "queues and thread 0x14 (func_8007EA50_7F650)"),
        // Message queues and rings that fill and empty with the screen's refresh and the graphics card, not the game.
        noise(0x800dedc0, 0x800def58, -1, "the graphics task and its queues (func_8001CB00_1D700)"),
        noise(0x800def60, 0x800def64, -1, "the graphics thread's count of tasks waited on"),
        noise(0x800f8428, 0x800f842c, -1,
              "the task ring's place at 0x800F842A (func_8001D000_1DC00), in the whole word the check leaves out"),
        noise(0x800f8720, 0x800f8c20, -1, "the task ring: 0x40 messages to the graphics thread, only it reads them"),
        noise(0x800f8f30, 0x800f8f80, -1, "the screen buffers' task list, its queues and the pending count"),
        noise(0x800f9298, 0x800f92d0, -1, "the main loop's queues, which the refresh fills"),
        noise(0x800fc2d0, 0x800fc6d0, -1, "the main loop's refresh queue's 256 messages, on its frame (0x80040AF8)"),
        noise(0x800fc6e0, 0x800fc700, -1, "the main loop's other queue's 8 messages, on its frame (0x80040B20)"),
        noise(0x800fa730, 0x800fc2a8, -1,
              "the main thread's stack (0x800FC730 less osCreateThread's 16, func_800004C0_10C0) below the main loop's "
              "frame (func_800409E0_415E0, 0x478 bytes): scratch each call overwrites, the flush's look at this PC's own "
              "controllers among it"),
        noise(0x800fa5e0, 0x800fa5f8, -1, "the SI manager's event queue"),
        noise(0x800fd3c8, 0x800fd3e0, -1, "the SI manager's request queue"),
        // The controller thread (func_80016A44_17644) fills the ring with this PC's controllers every refresh; online,
        // patches/netplay.c takes them out and puts every PC's in, and the game sees only those.
        noise(0x800d8040, 0x800d8100, -1, "D_800D8040, the controller ring: 8 readings of 4 ports"),
        noise(0x800d8100, 0x800d8180, -1, "the controller thread's SI requests, one per ring entry (func_80016B44_17744)"),
        noise(0x800d8180, 0x800d8188, -1,
              "the ring's count, its oldest place and its write place D_800D8180/82/84, which the controller thread moves "
              "(to 0x800D8188: the check leaves out whole words)"),
        noise(0x800d8190, 0x800d81bc, -1, "the controller thread's auto-read state and the ring's lock D_800D81A0"),
        // Rumble: the SI manager's thread counts each controller's rumble down every refresh, real time.
        noise(0x800ed860, 0x800ed890, -1,
              "D_800ED860, the 4 rumble states, counted down in real time (func_80088080_88C80); only the rumble code "
              "(0x80088080 to 0x800885FC) reads them"),
        // Sound runs on the sound clock.
        noise(0x800d5770, 0x800d58f0, -1, "the sound driver's data (func_8000E0E4_ECE4 to func_8000FAD8_106D8)"),
        noise(0x800d58f0, 0x800d7bc0, -1,
              "the sound thread: its scheduler client, stack, OSThread, queues, timer and state (func_800160FC_16CFC)"),
        noise(0x800d7bc0, 0x800d7f80, -1,
              "the sound's 40 PI DMA requests (OSIoMesg), each answered to the queue at 0x800D7F80 as it finishes"),
        noise(0x800d7f80, 0x800d803c, -1, "the queue of 0x28 messages to the sound thread and its word"),
        noise(0x802e0000, 0x80360000, -1,
              "the sound heap: func_8001C4B0_1D0B0 hands func_8000E38C_EF8C 0x802E0000 and 0x80000 bytes (voices, mix "
              "commands)"),
        // Screen swapping and timing: how far the graphics card and the screen are, which only drawing code reads.
        noise(0x800cb0a0, 0x800cb0a4, -1, "the main loop's count of frames queued to draw (0x80040C80)"),
        noise(0x800e2150, 0x800e2850, -1,
              "the performance meter's times (osGetTime), the scheduler's task and its end list (func_8007BDA0_7C9A0 "
              "to func_8007C254_7CE54)"),
        noise(0x800f8418, 0x800f841c, -1, "the screen buffer shown last"),
        noise(0x800f8c44, 0x800f8c48, -1, "the count of screen swaps"),
        noise(0x800fd848, 0x800fd84c, -1, "the count of frames shown"),
        noise(0x800fdc68, 0x800fdc70, -1,
              "currFrameBuffer and the VI count (the logic's reader, func_80049FB0, counts game frames: "
              "patches/frame_facts.c)"),
        // What each window draws by its own shape (the HUD moved past 4:3 by the window's width: the engine's hud.cpp).
        noise(0x800c9b70, 0x800c9b74, -1,
              "the frame's clear colour (func_8002CA48_2D648, read only as the display list's fill colour at "
              "0x80029698): a wide window clears to the grass in Mecha-Marathon and Driver's Ed (patches/widescreen.c)"),
        noise(0x800ed650, 0x800ed654, -1,
              "D_800ED650, where the sprites' list starts in the frame's display list (SprExec, 0x80081680): as far "
              "as this window's shape had drawn; the logic only asks whether it is 0, SprLayerHook draws through it"),
        noise(0x800ed660, 0x800ed680, -1,
              "SprDispCheck's quad corners (0x800844F8), in this window's pixels with the HUD's move, which only "
              "DispCheck reads (patches/widescreen.c) to draw the sprite or not"),
        noise(0x800fdbcc, 0x800fdbd0, -1,
              "D_800FDBCC_FE7CC, the frame's display list's write place: as far as this window's shape has drawn"),
    };
}

// Game memory as the game sees it (RDRAM's words are the host's byte order, so a halfword or byte is the word's).
struct Mem {
    const uint8_t* rdram;
    bool in(uint32_t addr, uint32_t size) const { return addr >= KSEG0 && addr < RDRAM_END && RDRAM_END - addr >= size; }
    uint32_t w(uint32_t addr) const {
        uint32_t v;
        std::memcpy(&v, rdram + (addr - KSEG0), 4);
        return v;
    }
    uint16_t h(uint32_t addr) const {
        uint16_t v;
        std::memcpy(&v, rdram + ((addr ^ 2) - KSEG0), 2);
        return v;
    }
    uint8_t b(uint32_t addr) const { return rdram[(addr ^ 3) - KSEG0]; }
};

void add(std::vector<Range>& dynamic, uint32_t addr, uint32_t size) {
    uint32_t start = (addr - KSEG0) & ~3u;
    uint32_t end = ((addr - KSEG0) + size + 3) & ~3u;
    if (addr < KSEG0 || addr >= RDRAM_END || end > RDRAM_END - KSEG0 || end <= start) {
        return;
    }
    dynamic.push_back(Range{start, end});
}

uint32_t frame_mask;

// A board's background tile on its way fills its slot's packed bytes (the loader thread, from the ROM) and then its
// pixels (the decompressing thread) at real-time moments, so a while one PC has them and another not yet; they end the
// same everywhere, and the game only takes the tile at the drain, which waits for every tile sent
// (patches/background.c). So while a slot's tile is on its way (its packed bytes still held, on the game's heap) both
// are left out. The game's 50 slots (D_800DF9D8_E05D8, 0x14 bytes each: the pixels at 0x4, 0x1800 bytes; the packed
// bytes at 0x8 and their size at 0xC), read only while the loader runs (noise mask bit 0); the slots past the game's
// are patch memory, outside what is compared.
void tiles_on_their_way(const Mem& m, std::vector<Range>& dynamic) {
    constexpr uint32_t SLOTS = 0x800DF9D8, COUNT = 50;
    if (!(frame_mask & 1u)) {
        return;
    }
    for (uint32_t i = 0; i < COUNT; i++) {
        uint32_t e = SLOTS + i * 0x14;
        uint32_t pixels = m.w(e + 0x4), packed = m.w(e + 0x8), size = m.w(e + 0xC);
        if (packed == 0 || size > 0x10000 || !m.in(packed, size)) {
            continue;
        }
        add(dynamic, packed, size);
        if (m.in(pixels, 0x1800)) {
            add(dynamic, pixels, 0x1800);
        }
    }
}

// What the logic writes each frame for the graphics card alone, never read back: the drawing lists and the matrices
// and vertices they point at. func_8002F960_30560 makes D_800FDBCA (a byte, 3 at boot) of each, their addresses in
// three tables, and func_8002FB6C_3076C starts a frame's in the one D_800FDBE0 names; an overlay may resize them
// (func_8007935C_79F5C), so the sizes are read here each frame. The widescreen patches fill them by the window's shape.
// A frame's list us.toml's hook on func_8002F960_30560 moved to the upper 4 MB (0x80400000 + n * 0x80000) has that
// hook's 0x10000 commands, not the game's count: a wide window's list runs past the count, the HUD drawn to its edges.
// Not the depth sort's lists (0x800FDC48's, 0x800F8C58): the logic reads those back.
constexpr uint32_t MOVED_LISTS = 0x80400000u, MOVED_LIST_SIZE = 0x80000u, MOVED_LIST_FRAMES = 6;

void drawing(const Mem& m, std::vector<Range>& dynamic) {
    uint32_t count = m.b(0x800FDBCA);
    uint32_t list_size = 8u * m.h(0x8010116E);     // drawing lists: commands of 8 bytes
    uint32_t matrix_size = 0x40u * m.h(0x800F60A0);  // Mtx, 0x40 bytes
    uint32_t vertex_size = 0x10u * m.h(0x800FDBC8);  // Vtx, 0x10 bytes
    for (uint32_t i = 0; i < count && i < 8; i++) {
        for (auto [table, game_size] : {std::pair{0x800FD810u, list_size}, std::pair{0x800F93D8u, matrix_size},
                                        std::pair{0x80102728u, vertex_size}}) {
            uint32_t at = m.w(table + 4 * i);
            uint32_t size = game_size;
            if (table == 0x800FD810u && at >= MOVED_LISTS && at < MOVED_LISTS + MOVED_LIST_FRAMES * MOVED_LIST_SIZE &&
                (at - MOVED_LISTS) % MOVED_LIST_SIZE == 0) {
                size = MOVED_LIST_SIZE;
            }
            if (size != 0 && m.in(at, size)) {
                add(dynamic, at, size);
            }
        }
    }
}

// The cameras' viewports, one per frame in flight (Camera + 0x58, four Vp of 0x10 bytes; patches/widescreen.c's
// Camera), which func_800204C0_210C0 writes each frame from the camera's own scale and place for the graphics card
// alone: the window's shape moves them. In Shell Shocked (overlay 0x22) a wide window centres each quarter's on the
// piece the engine widens (x 80 and 240 where 4:3 has 92 and 228), and wb8's 4:3 and wide PCs parted there every
// frame, three repairs in a row. The camera array (D_800C9B80_CA780) is a heap block of 0x2B8 bytes a camera, counted
// from its header (free_blocks' format): 0x10 bytes before it, the size with the header at 0, 0xA5 at 4, in use at 5.
void viewports(const Mem& m, std::vector<Range>& dynamic) {
    constexpr uint32_t CAMERA_SIZE = 0x2B8, VIEWPORTS = 0x58, VIEWPORTS_SIZE = 0x40, MOST = 16;
    uint32_t cameras = m.w(0x800C9B80);
    if (!m.in(cameras - 0x10, 0x10) || m.b(cameras - 0x10 + 4) != 0xA5 || m.b(cameras - 0x10 + 5) == 0) {
        return;
    }
    uint32_t size = m.w(cameras - 0x10);
    for (uint32_t i = 0; i < MOST && 0x10 + (i + 1) * CAMERA_SIZE <= size; i++) {
        add(dynamic, cameras + i * CAMERA_SIZE + VIEWPORTS, VIEWPORTS_SIZE);
    }
}

// The heaps' free blocks (the perm heap's at 0x800DEFD0, the temp heap's at 0x800DEFE0: a ring of 0x10-byte headers,
// the size with the header at 0, 0xA5 at 4, in use at 5, the next at 0xC): leftovers of what was there, some of it
// written as real time passed (a process's dead stack, below where it slept), or by the window's shape (a sprite's
// matrices). A new owner writes a block before use; anything read unwritten would show once the block is in use again,
// where it is compared.
void free_blocks(const Mem& m, std::vector<Range>& dynamic) {
    for (uint32_t heap_at : {0x800DEFD0u, 0x800DEFE0u}) {
        uint32_t first = m.w(heap_at);
        uint32_t node = first;
        for (uint32_t steps = 0; steps < 65536 && m.in(node, 0x10); steps++) {
            uint32_t size = m.w(node);
            if (m.b(node + 4) != 0xA5 || size < 0x10 || !m.in(node, size)) {
                break;  // not a block's header: this heap's walk ends
            }
            if (m.b(node + 5) == 0 && size > 0x10) {
                add(dynamic, node + 0x10, size - 0x10);
            }
            node = m.w(node + 0xC);
            if (node == first || node == 0) {
                break;
            }
        }
    }
}

bool in_match() {
    netplay::Session* s = mp_netplay::session();
    return s != nullptr && s->error().empty();
}

// The overlay playing: D_800FA63C_FB23C, the word (an s32: patches/survey.c) omOvlGotoEx last set (the menus,
// the boards, a minigame's instructions, the minigames).
constexpr uint32_t OMOVL = 0x800FA63C;

// The overlay log, for tests (np_test.py's runs, whose copies have MPNET_LOG): each change of the overlay playing, as
// "<frame> <overlay>" lines in MPNET_LOG/overlays.txt, so a run's pads can be timed by it and its report can say what
// the match went through.
void log_overlay(const uint8_t* rdram) {
    static FILE* file = nullptr;
    static bool opened = false;
    static uint32_t last = ~0u;
    netplay::Session* s = mp_netplay::session();
    if (s == nullptr) {
        return;
    }
    if (!opened) {
        opened = true;
        const char* dir = std::getenv("MPNET_LOG");
        if (dir != nullptr && *dir != '\0') {
            file = std::fopen((std::string(dir) + "/overlays.txt").c_str(), "w");
        }
    }
    if (file == nullptr) {
        return;
    }
    uint32_t overlay = Mem{rdram}.w(OMOVL);
    if (overlay != last) {
        last = overlay;
        std::fprintf(file, "%u 0x%02x\n", s->frame_number(), overlay);
        std::fflush(file);
    }
}

// For tests: np_test.py's emulated pads never press Start (a pause menu would end a run's play), and a minigame's
// instructions begin it only on Start: with the other buttons they practise it, or go back, and a run's board never
// went past its first minigame. MP2_NP_TEST_START lists overlays ("0x70", or several, "0x5f,0x70") on whose screens
// every port taps Start: once the overlay has played 30 frames, for 4 frames in every 60, and nothing else. One listed
// with +A ("0x46+A") taps A too, half a second after each Start: the duel's screens to pick an enemy and a bet. The tap
// replaces the readings the engine agreed on (patches/netplay.c), not this PC's own: those play an input delay later.
// The overlay is the game's, the same on every copy the same frame, so every copy replaces alike. Unset, nothing.
// test_start_buttons's word: set while a listed overlay runs, when patches/netplay.c replaces every port's agreed
// readings (buttons and stick) with the test's buttons alone.
constexpr uint32_t TEST_ALONE = 0x80000000u;

uint32_t test_start_buttons(const uint8_t* rdram) {
    struct Listed {
        uint32_t overlay;
        bool a;
    };
    static std::vector<Listed> overlays;
    static bool read = false;
    static uint32_t last = ~0u, played = 0;
    if (!read) {
        read = true;
        if (const char* list = std::getenv("MP2_NP_TEST_START")) {
            for (const char* p = list; *p != '\0';) {
                char* end = nullptr;
                unsigned long v = std::strtoul(p, &end, 0);
                if (end == p) {
                    break;
                }
                bool a = end[0] == '+' && end[1] == 'A';
                overlays.push_back({uint32_t(v), a});
                end += a ? 2 : 0;
                p = (*end == ',') ? end + 1 : end;
            }
        }
    }
    if (overlays.empty() || !in_match()) {
        return 0;
    }
    uint32_t overlay = Mem{rdram}.w(OMOVL);
    played = (overlay == last) ? played + 1 : 0;
    last = overlay;
    auto listed = std::find_if(overlays.begin(), overlays.end(), [&](const Listed& l) { return l.overlay == overlay; });
    if (listed == overlays.end()) {
        return 0;
    }
    uint32_t buttons = 0;
    if (played >= 30 && played % 60 < 4) {
        buttons = 0x1000u;  // START
    } else if (listed->a && played >= 60 && played % 60 >= 30 && played % 60 < 34) {
        buttons = 0x8000u;  // A
    }
    return TEST_ALONE | buttons;
}

}  // namespace

void marioparty2::init_netplay() {
    mp_netplay::Hooks& h = mp_netplay::hooks();
    h.noise = noise_list();
    // patches.ld's .patch_state (patches.h, PATCH_STATE): the sound effects' stand-ins and the frame's facts
    // (patches/frame_facts.c), the flush's frame count and the tile loader's noise mask (patches/netplay.c).
    h.patch_state = 0x200;
    h.dynamic_noise = [](const uint8_t* rdram, std::vector<Range>& dynamic, uint32_t& noise_mask) {
        Mem m{rdram};
        noise_mask = frame_mask;
        tiles_on_their_way(m, dynamic);
        drawing(m, dynamic);
        viewports(m, dynamic);
        free_blocks(m, dynamic);
    };
    h.options = []() {
        std::vector<mp_netplay::Option> out;
        for (const char* key : {"board_movement", "map_scrolling", "character_detail"}) {
            out.push_back(mp_netplay::setting_option(key));
        }
        // 2D Backgrounds: Zoom to Fill zooms a scene's camera and moves its sprites (patches/widescreen.c's
        // scene_zoom, patches/background.c's zoom_to_fill), which stay in the game's memory.
        out.push_back(mp_netplay::setting_option("bg_zoom_2d"));
        // Message Box Text: Hide During Animation hides a box's text by writing its sprites' attributes
        // (patches/window_text.c), which stay in the game's memory.
        out.push_back(mp_netplay::setting_option("window_text"));
        return out;
    };
}

// void mp2_netplay_noise_mask(u32 mask): this frame's noise mask, from patches/netplay.c's func_80016F54_17B54, once a
// frame just before the flush (which is why the overlay log is kept here).
extern "C" void mp2_netplay_noise_mask(uint8_t* rdram, recomp_context* ctx) {
    log_overlay(rdram);
    frame_mask = uint32_t(ctx->r4);
}

// u32 mp2_netplay_facts_age(void): how many frames back the facts mp_netplay_flush just gave were taken (the engine's
// mp_netplay::facts_age, the same on every PC; 0 out of a match). Not this PC's input delay: each PC reports with its
// own, and counting back by it, PCs whose delays differed answered "did this sound start after the facts?" apart.
extern "C" void mp2_netplay_facts_age(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = mp_netplay::facts_age();
}

// u32 mp2_netplay_test_buttons(void): buttons for patches/netplay.c to give every port's agreed readings this frame,
// in the low half, and TEST_ALONE when they replace them (test_start_buttons); 0 outside a test.
extern "C" void mp2_netplay_test_buttons(uint8_t* rdram, recomp_context* ctx) {
    // Sign-extended, as a MIPS register holds a 32-bit word: the patch tests bit 31 as a sign.
    ctx->r2 = gpr(int32_t(test_start_buttons(rdram)));
}

#else  // __EMSCRIPTEN__: no online play.

// The engine's (src/netplay/engine_native.h, not in the web build), which its src/fast_forward.cpp asks: never a match.
namespace mp_netplay {
bool match_on_now() {
    return false;
}
}  // namespace mp_netplay

// src/match_settings.h, whose own is the netplay's: no match, so the player's own.
uint32_t mp_match_setting(const std::string&, uint32_t own) {
    return own;
}

uint32_t mp_match_number() {
    return 0;
}

void marioparty2::init_netplay() {}

extern "C" void mp_netplay_flush(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = 0;
}

// A player's return (the engine's src/netplay/engine_native.cpp), for patches/match_party.c: no match, so no party to go
// on with.
extern "C" void mp_netplay_turn_saved(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    (void)ctx;
}

extern "C" void mp_netplay_go_on(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = 0;
}

extern "C" void mp2_netplay_noise_mask(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    (void)ctx;
}

extern "C" void mp2_netplay_facts_age(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = 0;
}

extern "C" void mp2_netplay_test_buttons(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = 0;
}

// Online play's screen (the engine's src/netplay/room_natives.cpp), for patches/online.c: Online is not on the sign.
extern "C" void mp_online_on(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = 0;
}
extern "C" void mp_online_show(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = 0;
}
extern "C" void mp_online_showing(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = 0;
}
extern "C" void mp_online_sound(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = 0;
}

// The engine's native (src/netplay/engine_native.cpp, not in the web build): the window's shape, with no match.
extern "C" void mp_play_aspect_ratio(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->f0.fl = mp_display_list::play_aspect();
}

#endif

// float mp2_play_widening(void): how many times wider than 4:3 the game plays, for us.toml's hooks whose result stays
// in the game's memory (Shy Guy Says' Lakitu's x). In a match the shape every copy agreed at connect, so copies with
// windows of different shapes keep the same game; out of one, the window's own, as mp_picture_widening. The patches
// read the same through the engine's native mp_play_aspect_ratio (the engine's docs/netplay.md, Window shapes in a
// match).
extern "C" float mp2_play_widening() {
    float aspect = mp_display_list::play_aspect();
    return aspect > 4.0f / 3.0f ? aspect / (4.0f / 3.0f) : 1.0f;
}

// u32 mp2_sound_random(void): the sound thread's random number, for patches/frame_facts.c's func_800A4890_A5490: the
// game's step (x = (4x + 2) * (4x + 3) / 4) on a seed of the sound thread's own, kept here rather than in the game's
// memory, where it would differ between copies by how fast each played sound. Only the sound thread calls it.
extern "C" void mp2_sound_random(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    static uint32_t seed = 0x2A;
    uint32_t x = seed * 4;
    seed = ((x + 2) * (x + 3)) >> 2;
    ctx->r2 = gpr(int32_t(seed));
}

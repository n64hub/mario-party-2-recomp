// Online play: the game's half of the engine's netplay (lib/mario-party-engine/src/netplay/engine_native.h says how a
// game hooks in; src/game/netplay.cpp is this game's C++ half: the noise list, the dynamic noise, the settings).
//
// The main loop (func_800409E0_415E0) flushes the controllers once at boot and then once a game frame, two screen
// refreshes, just after us.toml's hook has taken the frame's facts (patches/frame_facts.c): func_80016F54_17B54 folds
// the controller readings that came in since the last frame into what the game reads. Here it hands this PC's readings
// and facts to the engine (mp_netplay_flush), which agrees on them with the other PCs and gives back every PC's: the
// controllers by game port, and the facts joined. The game then folds those, exactly two readings a frame, so every PC
// sees the same controllers on the same frame. With online play off the engine gives nothing back and the flush is the
// game's. The engine connects on the first flush, the one at boot, before the game has read its save (the boot
// overlays read it), so a match plays every copy on the host's save.
//
// The controller thread (func_80016A44_17644) puts one reading of the four ports into the ring D_800D8040_D8C40[8][4]
// every screen refresh, while fewer than 8 wait. The flush runs func_80016BD0_177D0 once for each reading waiting (it
// takes the oldest out and gives how many waited before), usually 2 but as many as came in, and folds them: "just
// pressed" (D_8010163C_10223C) and auto-repeat presses (D_800FD410_FE010) OR'd, the sticks (D_800F870C_F930C,
// D_800FDC94_FE894) added up (D_800FC9BE_FD5BE, D_800FD468_FE068), each reading's stick in an 8-reading history
// (D_800FA700_FB300, D_80101310_101F10) and the count in D_80101500_102100. func_80016BD0_177D0 does the rest.
//
// Ported from drwienerful's online play for these games (GPL-3.0, by drwienerful: his Mario Party 3 mod's
// mods/netplay/src/mod.c, take_local_readings, put_agreed_readings, FlushController and noise_mask, and its Mario
// Party 2 twin, mods/netplay_mp2), through this game's siblings' patches/netplay.c (mario-party-3-recomp's and
// mario-party-recomp's). The flush rewritten here is rewritten from its disassembly, as there.

#include "patches.h"

// The engine's native (engine_native.h) and this game's (src/game/netplay.cpp), syms.ld.
u32 mp_netplay_flush(u32* io);
void mp2_netplay_noise_mask(u32 mask);
u32 mp2_netplay_facts_age(void);
u32 mp2_netplay_test_buttons(void);
// lib/mario-party-engine's patches/process.c: a process about to sleep zeroes its stack below its stack pointer.
extern u32 prc_zero_dead_stack;
// patches/frame_facts.c.
u32 frame_facts_here(void);
void frame_facts_agreed(u32 agreed, u32 age);
void frame_facts_alone(void);
// patches/match_party.c.
void match_party_frame(void);

// The game's: take the oldest reading waiting into what the game reads, giving how many waited before.
s16 func_80016BD0_177D0(void);
extern OSContPad D_800D8040_D8C40[];   // the ring: 8 readings of 4 ports
extern s16 D_800D8180_D8D80;           // readings waiting
extern s16 D_800D8182_D8D82;           // the oldest's place
extern OSMesgQueue D_800D81A0_D8DA0;   // the ring's lock
extern u16 D_8010163C_10223C[4];       // just pressed
extern u16 D_800FD410_FE010[4];        // pressed again by auto-repeat
extern s8 D_800F870C_F930C[4];         // a reading's stick x
extern s8 D_800FDC94_FE894[4];         // a reading's stick y
extern s16 D_800FC9BE_FD5BE[4];        // the frame's stick x, its readings' added up
extern s16 D_800FD468_FE068[4];        // the frame's stick y
extern u8 D_800FA700_FB300[4 * 8];     // the frame's readings' stick x, 8 for each port
extern u8 D_80101310_101F10[4 * 8];    // and y
extern s16 D_80101500_102100;          // how many readings the frame folded
extern s16 gNumOfControllers;

#define PORTS 4
#define RING 8
// Readings a frame online: the game's usual two (a game frame is two screen refreshes).
#define READS 2
// mp_netplay_flush's io: the facts, then READS readings for each port, then each port's error byte.
#define IO_FACTS 0
#define IO_READ(p, r) (1 + (p) * READS + (r))
#define IO_ERR(p) (1 + PORTS * READS + (p))
#define IO_WORDS (1 + PORTS * READS + PORTS)
// A port's error with no controller in it.
#define NO_CONTROLLER 8
#define NEVER 0xFFFFFFFFu

// The flush's calls, from boot: the same on every PC in step.
PATCH_STATE static u32 frame;
// Whether this frame plays in a match: the engine gave every PC's readings back.
PATCH_STATE static u32 in_match;
// This PC's latest reading of each port and its error, used again on a frame no reading came in.
static u32 last_read[PORTS];
static u32 last_err[PORTS] = { NO_CONTROLLER, NO_CONTROLLER, NO_CONTROLLER, NO_CONTROLLER };

// A reading as one word: buttons << 16 | stick x << 8 | stick y.
static u32 pack(const OSContPad* pad) {
    return ((u32)pad->button << 16) | ((u32)(u8)pad->stick_x << 8) | (u8)pad->stick_y;
}

// This PC's waiting readings in io, left in the ring (offline the game takes them as ever): its last READS (the last
// one again, or last frame's, when fewer came in), with the buttons of any older ones OR'd into the first, so a quick
// press isn't lost. Gives how many there were, for take_local_readings. The controller thread only adds readings
// while fewer than RING wait (func_80016A44_17644), so those stay where they are until taken.
static s32 look_at_local_readings(u32* io) {
    u32 got[RING][PORTS];
    s32 n, k, p, start;

    osRecvMesg(&D_800D81A0_D8DA0, NULL, OS_MESG_BLOCK);
    n = D_800D8180_D8D80;
    if (n > RING) {
        n = RING;
    }
    for (k = 0; k < n; k++) {
        OSContPad* pads = &D_800D8040_D8C40[((D_800D8182_D8D82 + k) & (RING - 1)) * PORTS];
        for (p = 0; p < PORTS; p++) {
            got[k][p] = pack(&pads[p]);
            if (k == n - 1) {
                last_err[p] = pads[p].errno;
            }
        }
    }
    osSendMesg(&D_800D81A0_D8DA0, NULL, OS_MESG_BLOCK);

    start = n - READS;
    for (p = 0; p < PORTS; p++) {
        for (k = 0; k < READS; k++) {
            if (start + k >= 0) {
                last_read[p] = got[start + k][p];
            }
            io[IO_READ(p, k)] = last_read[p];
        }
        for (k = 0; k < start; k++) {
            io[IO_READ(p, 0)] |= got[k][p] & 0xFFFF0000u;
        }
        io[IO_ERR(p)] = last_err[p];
    }
    return n;
}

// Online: takes the `taken` readings look_at_local_readings gave out of the ring, and puts the agreed readings in
// front of whatever came in since, so the next READS func_80016BD0_177D0 calls take them.
static void take_local_readings(s32 taken, const u32* io) {
    s32 k, p, slot;

    osRecvMesg(&D_800D81A0_D8DA0, NULL, OS_MESG_BLOCK);
    D_800D8182_D8D82 = (D_800D8182_D8D82 + taken) & (RING - 1);
    D_800D8180_D8D80 -= taken;
    if (D_800D8180_D8D80 > RING - READS) {
        // Too many came in while waiting for the other PCs: the oldest go (they are only this PC's).
        s32 drop = D_800D8180_D8D80 - (RING - READS);
        D_800D8182_D8D82 = (D_800D8182_D8D82 + drop) & (RING - 1);
        D_800D8180_D8D80 -= drop;
    }
    slot = (D_800D8182_D8D82 - READS) & (RING - 1);
    D_800D8182_D8D82 = slot;
    D_800D8180_D8D80 += READS;
    for (k = 0; k < READS; k++) {
        OSContPad* pads = &D_800D8040_D8C40[((slot + k) & (RING - 1)) * PORTS];
        for (p = 0; p < PORTS; p++) {
            u32 r = io[IO_READ(p, k)];
            pads[p].button = (u16)(r >> 16);
            pads[p].stick_x = (s8)(r >> 8);
            pads[p].stick_y = (s8)r;
            pads[p].errno = (u8)io[IO_ERR(p)];
        }
    }
    osSendMesg(&D_800D81A0_D8DA0, NULL, OS_MESG_BLOCK);
}

// Online: the match's count of controllers, the ports a player plays (the agreed errors), counted as the boot counts
// them (func_80016840_17440). The game keeps the boot's count in gNumOfControllers, which the party's setup, some
// minigames (Toad Bandstand, Honeycomb Havoc, Handcar Havoc, Bumper Balls, Bombs Away) and the menus read: PCs that
// booted with different counts would part from the first frame, and one that booted with one controller would offer
// one player in a match of four. Set every agreed frame, so it follows the match (a player who leaves, a seat taken).
static s16 match_controllers(const u32* io) {
    s16 count = 0;
    s32 p;

    for (p = 0; p < PORTS; p++) {
        if ((io[IO_ERR(p)] & NO_CONTROLLER) == 0) {
            count++;
        }
    }
    return count;
}

// ---- Move to the Music's beat ----
// Move to the Music (overlay 0x11) counts its beat in game frames, 15 a beat (0x8010D798), and each frame reads a
// byte of its song's channel from the sound player (func_80011738_12338, the channel's state at +8). When the byte
// changes, a beat of the song has come, and the minigame nudges its count onto it over the next 14 frames
// (func_80103424_1568B4_MoveToTheMusic, keeping the byte at 0x8010D720). The song plays on the sound thread, in real
// time, so one PC heard the beat a frame or two before another and their counts, Toad's moves and the players' timing
// with them, parted. In a match us.toml's hook, after the read, gives the minigame back the byte it keeps, so it
// counts in frames alone, as it does between beats, the same on every PC; out of a match it hears the song.
void netplay_music_beat(s32* read) {
    if (in_match) {
        *read = *(s16*)0x8010D720;
    }
}

// ---- The board background's tile loader ----
// A board unpacks its background's tiles on two threads of its own (patches/background.c), which fill a tile's slot
// at real-time moments: the dynamic noise leaves a tile on its way out (src/game/netplay.cpp) while the loader runs.
// The noise mask says when (bit 0): from its start until it is stopped, and 60 frames past its last drain or its stop
// (the game can stop drawing the background a while, an event scene over the board, while the threads still finish
// tiles). The game's code starts, drains and stops it, so the mask is the same on every PC.
PATCH_STATE static u32 loader_alive;
PATCH_STATE static u32 loader_seen = NEVER;

void netplay_loader_started(void) {
    loader_alive = 1;
    loader_seen = frame;
}

void netplay_loader_drained(void) {
    loader_seen = frame;
}

void netplay_loader_stopped(void) {
    loader_alive = 0;
    loader_seen = frame;
}

static u32 noise_mask(void) {
    return (loader_alive || (loader_seen != NEVER && frame - loader_seen <= 60)) ? 1u : 0u;
}

// @recomp This PC's readings and facts to the engine, and every PC's back, online; then the game's folding of them.
RECOMP_PATCH s16 func_80016F54_17B54(void) {
    u32 io[IO_WORDS];
    u16 pressed[PORTS], repeat[PORTS];
    s32 most = RING;
    s32 taken;
    s16 n = 0;
    s32 p, k;
    u32 test;

    taken = look_at_local_readings(io);
    io[IO_FACTS] = frame_facts_here();
    mp2_netplay_noise_mask(noise_mask());
    in_match = (mp_netplay_flush(io) != 0);
    if (in_match) {
        prc_zero_dead_stack = 1;
        // A test's Start on a minigame's instructions (src/game/netplay.cpp, test_start_buttons): every port's agreed
        // readings replaced, alone (bit 31) so the emulated pads' other buttons don't start a practice. The agreed
        // ones, not this PC's: those play an input delay later. The screen is the game's, the same on every PC this
        // frame, so every PC replaces the same readings.
        test = mp2_netplay_test_buttons();
        if (test & 0x80000000u) {
            for (p = 0; p < PORTS; p++) {
                for (k = 0; k < READS; k++) {
                    io[IO_READ(p, k)] = (test & 0xFFFFu) << 16;
                }
            }
        }
        frame_facts_agreed(io[IO_FACTS], mp2_netplay_facts_age());
        take_local_readings(taken, io);
        gNumOfControllers = match_controllers(io);
        match_party_frame();
        most = READS;
    } else {
        frame_facts_alone();
    }
    frame++;

    // The game's from here, but online it stops after READS readings (newer ones wait in the ring for the next frame,
    // where they are this PC's).
    if (func_80016BD0_177D0() > 0) {
        for (p = 0; p < PORTS; p++) {
            pressed[p] = D_8010163C_10223C[p];
            repeat[p] = D_800FD410_FE010[p];
            D_800FC9BE_FD5BE[p] = D_800F870C_F930C[p];
            D_800FD468_FE068[p] = D_800FDC94_FE894[p];
            D_800FA700_FB300[p * 8 + n] = (u8)D_800F870C_F930C[p];
            D_80101310_101F10[p * 8 + n] = (u8)D_800FDC94_FE894[p];
        }
        n++;
        while (n < most && func_80016BD0_177D0() != 0) {
            for (p = 0; p < PORTS; p++) {
                pressed[p] |= D_8010163C_10223C[p];
                repeat[p] |= D_800FD410_FE010[p];
                D_800FC9BE_FD5BE[p] += D_800F870C_F930C[p];
                D_800FD468_FE068[p] += D_800FDC94_FE894[p];
                D_800FA700_FB300[p * 8 + n] = (u8)D_800F870C_F930C[p];
                D_80101310_101F10[p * 8 + n] = (u8)D_800FDC94_FE894[p];
            }
            n++;
        }
        for (p = 0; p < PORTS; p++) {
            D_8010163C_10223C[p] = pressed[p];
            D_800FD410_FE010[p] = repeat[p];
        }
    }
    D_80101500_102100 = n;
    return n;
}

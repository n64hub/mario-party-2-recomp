// What the game reads from real time, read once a game frame instead. The game asks the sound thread, the CPU's clock
// and the screen's refresh count things whose answers depend on how fast this PC ran, not on the game: whether the
// sound has stopped, whether a song or a sound effect is still playing, which voice a new sound effect got, a random
// seed, and how long ago a cursor sound played. So one run could part from another, and two PCs playing together part
// from each other, a frame early or late. Here those answers come from game frames:
//
// - frame_facts_take, which us.toml's hook in the main loop (func_800409E0_415E0) calls as each game frame starts,
//   before the pads are read and the processes run, counts the frames (frame_now) and takes this frame's facts
//   (facts_here): whether the sound players are busy, which of the song players 0-3 are playing and which sound
//   effects' voices are. The game is given those, not what the sound thread says when it asks later in the frame.
//   Online play puts in place of them every PC's, joined (frame_facts_agreed). (Mario Party 3 takes them in
//   its profiler's frame start; Mario Party 2's runs at every screen refresh, a game frame being two or more of them.)
// - A screen change waits for the sound (func_8000E930_F530), a song's end (func_80011018_11C18) and "is this sound
//   effect playing?" (func_80015388_15F88) answer from the facts.
// - A song's volume (func_80011308_11F08) answers with what the game asked for, not what the sound thread has set yet.
// - A new sound effect's voice (func_80014B14_15714, func_8007975C_7A35C) is a stand-in number the game keeps, chosen
//   from the facts by the game's own rule, and the functions that take a voice number translate it back to the one the
//   sound thread gave.
// - The random helper overlay 4E seeds itself with from the frame count instead of the CPU's clock, and the three
//   copies of the cursor sound's timer count game frames instead of screen refreshes.
// - The sound thread rolls its random numbers from a seed of its own, not from the game's.
// - play_aspect_ratio: the picture's shape the game plays by, the match's in online play.
//
// Everything a player sees and hears stays as it was: the answers are the same ones a frame earlier at most.
//
// Ported from drwienerful's online play for these games (GPL-3.0, by drwienerful: his Mario Party 3 mod's
// mods/netplay/src/mod.c and its Mario Party 2 twin, mods/netplay_mp2), through this game's sibling
// mario-party-3-recomp's patches/frame_facts.c. His Mario Party 2 mod sampled the sound wait and the songs; the voices'
// stand-ins are his Mario Party 3 ones, which Mario Party 2's sound effect functions take as they are: they are
// Mario Party 3's instruction for instruction but for their addresses, the song players' busy byte (+0x11, Mario Party
// 3's +0x19) and the flag the effects' manager holds while it stops voices (a byte at +0x33, Mario Party 3's halfword
// at +0x34). The functions rewritten here are rewritten from their disassembly.

#include "patches.h"

// The frame this one is, counted from boot, and the frame the facts are from: this one, or with online play's delay
// an earlier one every PC has reported.
// Game state (PATCH_STATE): the same on every copy in a match.
PATCH_STATE static u32 frame_now;
PATCH_STATE static u32 facts_from;
PATCH_STATE static u32 facts;
// This PC's own facts, read as the frame starts. Not game state: in a match the engine fingerprints the frame before the
// PCs' facts are joined, so they stay out of `facts` until then (frame_facts_agreed); out of one they are the facts.
static u32 facts_mine;
static u32 agreeing;

#define FACT_SOUND_BUSY 1u
#define SONG_PLAYERS 4
#define FACT_SONG(h) (2u << (h))
#define VOICES 24
#define FACT_VOICE(v) (1u << (5 + (v)))
#define NEVER 0xFFFFFFFFu

static u32 facts_here(void);

// From us.toml's hook in the main loop, as each game frame starts.
void frame_facts_take(void) {
    frame_now++;
    facts_mine = facts_here();
    if (!agreeing) {
        facts = facts_mine;
        facts_from = frame_now;
    }
}

// Online play (patches/netplay.c's pad flush, right after frame_facts_take): this PC's facts for the engine, and
// every PC's joined, which replace them, from the frame they all have: busy or playing on one
// PC is busy or playing on all. The age is the engine's (mp_netplay::facts_age): the frames back the oldest report
// was taken, the same on every PC.
u32 frame_facts_here(void) {
    return facts_mine;
}

void frame_facts_agreed(u32 agreed, u32 age) {
    agreeing = 1;
    facts = agreed;
    facts_from = (frame_now > age) ? frame_now - age : 0;
}

// Online play: no match this frame (none, or it just ended), so the facts are this PC's again.
void frame_facts_alone(void) {
    if (agreeing) {
        agreeing = 0;
        facts = facts_mine;
        facts_from = frame_now;
    }
}

// The engine's src/netplay/engine_native.cpp: the window shape the game plays by, the one every copy in a match agreed
// (the widest window in the room), the window's own out of one (its docs/netplay.md, Window shapes in a match).
f32 mp_play_aspect_ratio(void);

// The picture's shape the game plays by: what the patches that change the game's memory by the window's shape read
// (a board's camera, background.c's map_past_4x3, widescreen.c's places that stay in the game's memory), where those
// that only draw read the window's own (mp_aspect_ratio). In a match it is the match's, so that players with windows
// of different shapes keep the same game, each window still drawn to its own shape. (drwienerful's online play kept
// every PC at 16:9's.)
f32 play_aspect_ratio(void) {
    return mp_play_aspect_ratio();
}

// The sound players. func_800100FC_10CFC's has the song players and a busy byte; func_80014AFC_156FC's is the sound
// effects' manager: +0x8 its voices (0xFC bytes each: +0x4 their state, 0 free, 1 ending, 2 and up playing; +0xE the
// sound's number; +0x10 its latest start's number, counted over all sounds), +0x14 how many, +0x18 a busy word and
// +0x33 a flag it holds while it stops voices.
extern u8* func_800100FC_10CFC(void);
extern u8* func_80014AFC_156FC(void);
extern void func_80014A60_15660(void);
extern void func_80010070_10C70(void);
extern s32 func_8000E9DC_F5DC(void);
extern void func_80016190_16D90(s32);
extern void func_80010108_10D08(void);
extern void func_80014B08_15708(void);
extern void func_80014768_15368(s32 voice, s32 code, s32 value);
extern s32 func_80014B30_15730(s32 id, void* options);
extern s16 D_800CD530_CE130; // how many voices the game uses

#define VOICE(m, i) (*(u8**)((m) + 0x8) + (i) * 0xFC)
#define VOICE_STATE(m, i) (*(s32*)(VOICE(m, i) + 0x4))
#define VOICE_START(m, i) (*(u32*)(VOICE(m, i) + 0x10))

static u32 sound_busy_here(void) {
    u8* a = func_800100FC_10CFC();
    u8* b = func_80014AFC_156FC();
    return (a != NULL && *(s8*)(a + 0x11) != 0) || (b != NULL && *(s32*)(b + 0x18) != 0);
}

// Song player h's state: 0 stopped, other values playing or paused.
static u32 song_state_here(s32 h) {
    u8* a = func_800100FC_10CFC();
    if (a == NULL) {
        return 0;
    }
    return *(u32*)(*(u8**)a + h * 0x34 + 0x20);
}

// ---- Screen changes wait for the sound ----
// omMain asks this once a frame through a screen change, and waits while it says 1: while either sound player is busy,
// which the sound thread clears when it gets to it. Otherwise it shuts both down and says 0. Here "busy" is the
// frame's fact; the rest is the game's.
// @recomp
RECOMP_PATCH s32 func_8000E930_F530(void) {
    u8* a;
    u8* b;

    if (facts & FACT_SOUND_BUSY) {
        return 1;
    }
    a = func_800100FC_10CFC();
    b = func_80014AFC_156FC();
    if (b != NULL) {
        func_80014A60_15660();
    }
    if (a != NULL) {
        func_80010070_10C70();
    }
    func_80016190_16D90(func_8000E9DC_F5DC());
    if (a != NULL) {
        func_80010108_10D08();
    }
    if (b != NULL) {
        func_80014B08_15708();
    }
    return 0;
}

// ---- Has the song stopped? ----
// Song player h's state, which the sound thread sets to 0 when the song ends. The game's per-frame music check
// (func_80079920_7A520) marks the music stopped when it reads 0, which minigames wait on, so a song's end came a frame
// early or late. Here a player playing at the frame's start counts as playing this whole frame. One stopped then is
// stopped, unless the game started a song in it since (func_80010E74_11A74 sets its state on the game's thread): then
// it plays. (A song that starts and ends inside online play's delay is the one case left that the facts don't see.)
// @recomp
RECOMP_PATCH u32 func_80011018_11C18(s32 h) {
    u32 local = song_state_here(h);
    if (h >= 0 && h < SONG_PLAYERS && (facts & FACT_SONG(h))) {
        return local != 0 ? local : 1;
    }
    return local;
}

// ---- How loud is the song? ----
// Song player h's volume. The game sets it on its own thread: as it starts a song with a volume of its own
// (func_80010E74_11A74) and with func_8001122C_11E2C. A song started without one is set to full by the sound thread,
// when it gets to it, and until then the volume is whatever that memory held. The game asks in four places, a board as
// it opens among them, and fades a song in that is below full, so that fade could run on one PC and not on another.
// Mario Party 3 was seen to part so as a match went on after its host's return. Here the answer is the volume the game
// asked for, full for a song it started without one.
#define FULL_VOLUME 0x7F
#define SONG_HAS_VOLUME 4u // in a song's options (+0x0): start at the volume at +0xC
PATCH_STATE static s8 song_volume[SONG_PLAYERS] = { FULL_VOLUME, FULL_VOLUME, FULL_VOLUME, FULL_VOLUME };

// From us.toml's hook in func_80010E74_11A74, once it has started a song on player h.
void frame_facts_song_started(s32 h, u32* options) {
    if (h >= 0 && h < SONG_PLAYERS) {
        song_volume[h] = (options != NULL && (options[0] & SONG_HAS_VOLUME)) ? (s8)options[3] : FULL_VOLUME;
    }
}

// From us.toml's hook at func_8001122C_11E2C's start: player h's, every player's with h < 0.
void frame_facts_song_volume(s32 h, s32 volume) {
    s32 i;
    for (i = 0; i < SONG_PLAYERS; i++) {
        if (h < 0 || h == i) {
            song_volume[i] = (s8)volume;
        }
    }
}

// @recomp
RECOMP_PATCH s32 func_80011308_11F08(s32 h) {
    if (func_800100FC_10CFC() == NULL) {
        return 0;
    }
    return (h >= 0 && h < SONG_PLAYERS) ? song_volume[h] : FULL_VOLUME;
}

// ---- The random helper ----
// A Park-Miller step in overlay 4E: seed 0 asks for a new seed, which it made from rand8, the CPU's clock (osGetCount)
// and a constant. Here the frame count stands in for the clock, spread over the word. (Mario Party 3 has five copies;
// Mario Party 2 this one.)
// @recomp
RECOMP_PATCH u32 func_80109840_331200_name_4E(u32 seed) {
    u32 hi, lo;
    if (seed == 0) {
        u32 r = rand8() & 0xFF;
        seed = r ^ (frame_now * 0x9E3779B9u) ^ 0xD826BC89u;
    }
    hi = seed / 127773u;
    lo = seed - hi * 127773u;
    return lo * 16807u - hi * 2836u;
}

// ---- The game's random number ----
// func_800A4890_A5490 steps the random seed D_800CDE70_CEA70, which the game thread's rolls (dice, minigames, the
// boards) and the sound thread (func_800161D4_16DD4's voice ticks, func_800148C4_154C4: a sound effect's random pitch
// and volume) both step. The sound thread ticks with the sound, not with the game, so how many times it stepped the
// seed by a game frame depended on how fast this PC played sound, and the game's next roll with it. Here the sound
// thread steps a seed of its own, kept out of the game's memory (mp2_sound_random, src/game/netplay.cpp): the game's
// seed is the game's alone. The sound's rolls stay as random.
extern OSThread D_800D7920_D8520; // the sound thread (func_800160FC_16CFC starts it)
extern u32 D_800CDE70_CEA70;
extern u32 mp2_sound_random(void);
// @recomp
RECOMP_PATCH u32 func_800A4890_A5490(void) {
    u32 x;
    if (osGetThreadId(NULL) == osGetThreadId(&D_800D7920_D8520)) {
        return mp2_sound_random();
    }
    x = D_800CDE70_CEA70 * 4;
    D_800CDE70_CEA70 = ((x + 2) * (x + 3)) >> 2;
    return D_800CDE70_CEA70;
}

// ---- The cursor sound ----
// Three copies of one function (the main segment's, overlay 53's and overlay 4E's) play cursor sound 0x324 unless it
// played in the last 4 screen refreshes, which they count with D_800FDC6C_FE86C. Here the count is game frames x 2 (a
// game frame is 2 refreshes), in the same word.
extern void func_8007959C_7A19C(s32 id);
extern u32 D_800CBDC4_CC9C4;
extern u32 D_80105C70_360580_name_53;
extern u32 D_8010D7A0_335160_name_4E;

static void cursor_sound(u32* last) {
    u32 now = frame_now * 2;
    if (now < *last + 4) {
        return;
    }
    func_8007959C_7A19C(0x324);
    *last = now;
}

// @recomp
RECOMP_PATCH void func_80049FB0_4ABB0(void) { cursor_sound(&D_800CBDC4_CC9C4); }
// @recomp
RECOMP_PATCH void func_80102E84_35D794_name_53(void) { cursor_sound(&D_80105C70_360580_name_53); }
// @recomp
RECOMP_PATCH void func_80109988_331348_name_4E(void) { cursor_sound(&D_8010D7A0_335160_name_4E); }

// ---- Sound effects' voices ----
// Starting a sound effect (func_80014B30_15730, through func_80014B14_15714 or func_8007975C_7A35C, its only callers)
// gives the number of the voice it got, which the game keeps to change or stop it, and indexes its own tables by (the
// fades func_8007BB74_7C774 runs each frame while func_80015388_15F88 says it plays). Which voice is free depends on
// which sounds the sound thread has already ended. Here the game gets a stand-in number from 0 to D_800CD530_CE130-1,
// chosen as the game chooses the voice (voice_choose) but by what is in use by the facts: playing at the frame's start,
// or started since. The real voice is kept with it, and each function that takes a voice number gives the real one to
// the sound thread. A stand-in whose sound has ended, or never got a voice, is passed over; -1 still means every voice.
// These are all the game's functions that take one. (Bowser Slots asks func_800153CC_15FCC, which finds a sound's real
// voice, only whether its loop has stopped, and hands the answer to none of these; nothing calls func_80079884_7A484,
// which stops a sound by its number.)
//
// The choice is the game's own because the game counts on it. Each sound may only have some of the voices, so a number
// kept after its sound has ended is safe as long as no sound that shares its voices starts. When a new sound got the
// lowest number not in use, it could get one the game still kept for an ended sound and went on setting: Mario Party
// 3's Motor Rooter set the winner's line to its motors' volume that way, and the line was faint or not heard.
//
// A sound started again while it plays starts again in the same voice: the console gave the game that voice's number
// once more, and here the same stand-in, or a new one if the sound may have more voices. The older stand-ins still
// reach the voice, as the console's numbers did, but are no longer in use: only the latest start on a voice counts in
// the facts. Were they all in use, sounds started over and over would fill every stand-in, and the next taken in turn
// would be one the game still keeps. Quicksand Cache keeps the stand-in of its sand's loop from its first frame to its
// last, and fades it out as "Finish" shows: the sounds of play had filled the stand-ins by then and the sand's was
// handed to one of them, so the sand played on at its full volume, and when the one it went to was the "Finish" call,
// the call faded away instead. (Mario Party 3's Game Guy's Roulette lost its shell's spin the same way.)
static s16 real_of[VOICES] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
                               -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
static u32 start_of[VOICES]; // the voice's start (VOICE_START) the stand-in was given for
// The real voices and their starts are this PC's (the sound thread gave them); the stand-ins' sounds, the frames they
// started in and the next taken are game state (PATCH_STATE).
PATCH_STATE static s16 sound_of[VOICES];
PATCH_STATE static u32 started[VOICES] = { NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER,
                               NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER, NEVER };
// With no stand-in to choose, the next is taken in turn.
PATCH_STATE static s32 next_taken;

static s32 voice_count(void) {
    s32 n = D_800CD530_CE130;
    return n < 0 ? 0 : n > VOICES ? VOICES : n;
}

#define NO_VOICE (-2)
// A stand-in's real voice; -1 (every voice) stays -1, and NO_VOICE is one with nothing playing.
static s32 real_voice(s32 v) {
    u8* m = func_80014AFC_156FC();
    s32 r;
    if (v < 0) {
        return -1;
    }
    if (v >= VOICES || m == NULL || (r = real_of[v]) < 0 || r >= *(s32*)(m + 0x14)) {
        return NO_VOICE;
    }
    if (VOICE_STATE(m, r) == 0 || *(s16*)(VOICE(m, r) + 0xE) != sound_of[v]) {
        return NO_VOICE; // ended, or the voice has gone to another sound
    }
    return r;
}

static u32 facts_here(void) {
    u32 f = sound_busy_here() ? FACT_SOUND_BUSY : 0;
    u8* m = func_80014AFC_156FC();
    s32 i, n = voice_count();
    for (i = 0; i < SONG_PLAYERS; i++) {
        if (song_state_here(i) != 0) {
            f |= FACT_SONG(i);
        }
    }
    for (i = 0; i < n; i++) {
        s32 r = real_voice(i);
        if (r >= 0 && VOICE_START(m, r) == start_of[i]) { // a stand-in for its voice's latest start
            f |= FACT_VOICE(i);
        }
    }
    return f;
}

// Playing at the facts' frame, or started since or the frame before (a sound the sound thread is slow to take shows in
// the facts a frame late).
static s32 voice_in_use(s32 v) {
    return (facts & FACT_VOICE(v)) || (started[v] != NEVER && facts_from <= started[v] + 1);
}

// Sound id's entry in the sound effects' table, NULL for none: +0x1 its rank, +0x9 how many voices on each player's are
// from the last player's (the low four bits), +0xA the voices it may have, a bit each. The table is the ROM's.
static u8* sound_entry(s32 id) {
    u8* m = func_80014AFC_156FC();
    return m == NULL || id < 0 || id >= *(s16*)(m + 0x28) ? NULL : (*(u8***)(m + 0xC))[id];
}

// The stand-in for sound id, started for player (from 1, 0 for none), as func_80014D34_15934 chooses a voice: of those
// the sound may have, the lowest not in use, else the one of another sound no higher in rank that started first, else
// the one of the same sound that started first. When the game would find none, any stand-in not in use, else the next
// in turn: the facts can be a frame late, and the sound may have got a voice after all.
static s32 voice_choose(s32 id, s32 player, s32 n) {
    u8* sound = sound_entry(id);
    u32 may = 0;
    s32 v, other = -1, same = -1;

    if (sound != NULL) {
        may = *(u16*)(sound + 0xA);
        if (player != 0) {
            may <<= ((player - 1) * (sound[0x9] & 0xF)) & 31;
        }
    }
    for (v = 0; v < n; v++) {
        if (!(may & (1u << v))) {
            continue;
        }
        if (!voice_in_use(v)) {
            return v;
        }
        if (sound_of[v] == id) {
            if (same < 0 || started[v] < started[same]) {
                same = v;
            }
        } else {
            u8* playing = sound_entry(sound_of[v]);
            if ((playing == NULL || sound[0x1] >= playing[0x1]) && (other < 0 || started[v] < started[other])) {
                other = v;
            }
        }
    }
    if (other >= 0) {
        return other;
    }
    if (same >= 0) {
        return same;
    }
    for (v = 0; v < n; v++) {
        if (!voice_in_use(v)) {
            return v;
        }
    }
    v = next_taken;
    next_taken = (next_taken + 1) % n;
    return v;
}

static s32 voice_new(s32 real, s32 id, s32 player) {
    u8* m = func_80014AFC_156FC();
    s32 v, n = voice_count();

    if (n == 0) {
        return real;
    }
    v = voice_choose(id, player, n);
    // A sound that got no voice as it was already playing in this one leaves the stand-in to the one that plays.
    if (real >= 0 || sound_of[v] != id) {
        real_of[v] = real;
        start_of[v] = real >= 0 && m != NULL ? VOICE_START(m, real) : 0;
    }
    sound_of[v] = id;
    started[v] = frame_now;
    return v;
}

// The game's functions that start a sound or send the sound thread a message keep the real voice in their stack frames,
// and leave it there. The next function on that stack may never write the word, and a process asleep in it then holds a
// value that is this PC's own: online play's check read two PCs in step as apart until the function returned (Space
// Land, a sound played right before a space's event). So in a match (the engine's prc_zero_dead_stack, on when
// patches/netplay.c is in one) the stack those calls use is set to 0 as the patch is done with them, and no deeper than
// they went, a process's stack being small: 0xE0 bytes for func_80014B30_15730, 0x28 for func_80014768_15368. Neither
// may be inlined: their own frame is the stack they clear.
extern u32 prc_zero_dead_stack;

#define CLEAR_STACK_BELOW(name, size)                 \
    static __attribute__((noinline)) void name(void) { \
        volatile u32 below[(size) / 4];               \
        u32 i;                                        \
        for (i = 0; i < (size) / 4; i++) {            \
            below[i] = 0;                             \
        }                                             \
    }
CLEAR_STACK_BELOW(clear_below_start, 0xE0)
CLEAR_STACK_BELOW(clear_below_message, 0x28)

static s32 voice_start(s32 id, void* options, s32 player) {
    s32 v = voice_new(func_80014B30_15730(id, options), id, player);
    if (prc_zero_dead_stack) {
        clear_below_start();
    }
    return v;
}

// On every way out of a function that may send a message: the voice may have ended on one PC and not yet on another, and
// only one of them then sends it.
static void message_done(void) {
    if (prc_zero_dead_stack) {
        clear_below_message();
    }
}

// @recomp The stand-in for the voice it got.
RECOMP_PATCH s32 func_80014B14_15714(s32 id) {
    return voice_start(id, NULL, 0);
}

// @recomp The stand-in for the voice it got. The options: flags, a word, and the player (Mario Party 3's
// UnkAudStruct).
RECOMP_PATCH s32 func_8007975C_7A35C(s16 id, s16 player) {
    struct {
        u32 flags;
        s32 unk4;
        s32 player;
    } options;
    options.flags = 0x200;
    options.player = player + 1;
    return voice_start(id, &options, options.player);
}

// @recomp Whether the stand-in plays, from the facts. The game's gave the real voice's state; its callers only test it
// against 0.
RECOMP_PATCH s32 func_80015388_15F88(s32 v) {
    if (v < 0 || v >= voice_count()) {
        return 0;
    }
    return voice_in_use(v) ? 2 : 0;
}

// The four setters: a voice's byte or halfword, and a message to the sound thread; -1 sets every voice's.
static void voice_set(s32 v, s32 value, s32 offset, s32 size, s32 code_one, s32 code_all) {
    u8* m = func_80014AFC_156FC();
    s32 r = real_voice(v), i;
    if (m == NULL || r == NO_VOICE) {
        message_done();
        return;
    }
    if (r < 0) {
        for (i = 0; i < *(s32*)(m + 0x14); i++) {
            if (size == 2) {
                *(s16*)(VOICE(m, i) + offset) = value;
            } else {
                *(VOICE(m, i) + offset) = value;
            }
        }
        func_80014768_15368(0, code_all, value);
        message_done();
        return;
    }
    if (size == 2) {
        *(s16*)(VOICE(m, r) + offset) = value;
    } else {
        *(VOICE(m, r) + offset) = value;
    }
    func_80014768_15368(r, code_one, value);
    message_done();
}

// @recomp Through the stand-in (the volume).
RECOMP_PATCH void func_800155B8_161B8(s32 v, s32 value) { voice_set(v, value, 0x1A, 1, 2, 4); }
// @recomp Through the stand-in (the pitch).
RECOMP_PATCH void func_80015664_16264(s32 v, s32 value) { voice_set(v, value, 0x18, 2, 5, 6); }
// @recomp Through the stand-in.
RECOMP_PATCH void func_80015710_16310(s32 v, s32 value) { voice_set(v, value, 0x1B, 1, 7, 8); }
// @recomp Through the stand-in.
RECOMP_PATCH void func_800157BC_163BC(s32 v, s32 value) { voice_set(v, value, 0x1C, 1, 9, 10); }

// @recomp Through the stand-in, which a stopped sound no longer holds. Ends the real voice (-1 every voice) as the
// game's did.
RECOMP_PATCH void func_80015868_16468(s32 v) {
    u8* m = func_80014AFC_156FC();
    s32 r = real_voice(v), i;
    // On every PC, whether or not its real voice has already ended: started is game state.
    if (v >= 0 && v < VOICES) {
        started[v] = NEVER;
    }
    if (m == NULL || r == NO_VOICE) {
        message_done();
        return;
    }
    *(u8*)(m + 0x33) = 1;
    if (r < 0) {
        func_80014768_15368(0, 0xC, 0);
        for (i = 0; i < *(s32*)(m + 0x14); i++) {
            if (VOICE_STATE(m, i) >= 2) {
                VOICE_STATE(m, i) = 1;
            }
        }
    } else if (VOICE_STATE(m, r) >= 2) {
        func_80014768_15368(r, 0xB, 0);
        VOICE_STATE(m, r) = 1;
    }
    *(u8*)(m + 0x33) = 0;
    message_done();
}

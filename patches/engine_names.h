#ifndef ENGINE_NAMES_H
#define ENGINE_NAMES_H

// Mario Party 2's names for what lib/mario-party-engine's patches use (its README lists them).

#include "process.h"
#include "game/malloc.h"

// The decomp declares these in src/game/process.c itself.
extern s16 processcnt;
extern Process* processtop;
extern Process* processcur;

#define EXEC_PROCESS_DEFAULT 0
#define EXEC_PROCESS_SLEEPING 1
#define EXEC_PROCESS_WATCH 2
#define EXEC_PROCESS_DEAD 3

void HuUnlinkPrc(Process** root, Process* process);

#define PRC_SYS_INIT HuPrcInit
#define PRC_CHILD_WAIT HuPrcChildWatch
#define PRC_END HuPrcEnd
#define PRC_UNLINK HuUnlinkPrc
#define PRC_HEAP_FREE HuMemMemoryFreePerm
#define PRC_TOP processtop
#define PRC_CURRENT processcur
#define PRC_COUNT processcnt

// The controllers' setup and what it uses (src/169B0.c, all of it asm in the decomp).
extern s16 D_800D819C_D8D9C;
extern OSMesgQueue D_800D81A0_D8DA0;
extern OSMesg D_800D81B8_D8DB8;
extern s16 gNumOfControllers;
s32 func_80016840_17440(u16* channel);
s16 func_800169AC_175AC(s16 ch, s32 flags);
void func_80016BBC_177BC(s8 x, s8 y);
void func_80017244_17E44(void);

#define PAD_INIT func_800169AC_175AC
#define PAD_INIT_SI func_80016840_17440
#define PAD_REQUEST func_8007EE0C_7FA0C
#define PAD_REQUEST_T unkfunc_8007EE0C
#define PAD_AUTO_READ func_80017244_17E44
#define PAD_AUTO_READING D_800D819C_D8D9C
#define PAD_STICK_LIMIT func_80016BBC_177BC
#define PAD_LOCK D_800D81A0_D8DA0
#define PAD_LOCK_MESG D_800D81B8_D8DB8
#define PAD_CONTROLLERS gNumOfControllers

// The message boxes (src/58080.c's window code, asm) for patches/window_text.c's: 14 slots of 0x27C bytes at
// D_800F920C_F9E0C, a box's slot free at -1 in +0x5E (its sprite group, +0x6C, left there when it ends), the array there
// while the window system is (D_800CD850_CE450, cleared as it frees the array). Its text is member 1 of the group. A
// sprite is D_800FA1B0_FADB0[group]'s member at +0xC, its attributes at +0x5C (+0x24 their copy that the draw reads),
// its height scale at +0x54; SprAttrReset and SprAttrSet show and hide one (patches/window_text.c's, which take the
// attributes' full word, as the game's do).
extern u8* D_800F920C_F9E0C;
extern u8* D_800FA1B0_FADB0[];
extern u8 D_800CD850_CE450;
void SprAttrReset(s16 group, s16 member, s32 attr);
void SprAttrSet(s16 group, s16 member, s32 attr);

#define WINDOW_TEXT_BOX(i) (D_800F920C_F9E0C + (i) * 0x27C)
#define WINDOW_TEXT_SPRITE(g, m) (*(u8**)(D_800FA1B0_FADB0[g] + 0xC + (m) * 4))
#define WINDOW_TEXT_WINDOWS 14
#define WINDOW_TEXT_READY (D_800CD850_CE450 != 0 && D_800F920C_F9E0C != NULL)
#define WINDOW_TEXT_LIVE(i) (*(s16*)(WINDOW_TEXT_BOX(i) + 0x5E) != -1)
#define WINDOW_TEXT_GROUP(i) (*(s16*)(WINDOW_TEXT_BOX(i) + 0x6C))
#define WINDOW_TEXT_FIRST 1
#define WINDOW_TEXT_LAST 1
#define WINDOW_TEXT_ATTR(g, m) (*(s32*)(WINDOW_TEXT_SPRITE(g, m) + 0x5C))
#define WINDOW_TEXT_HEIGHT(g, m) (*(f32*)(WINDOW_TEXT_SPRITE(g, m) + 0x54))
#define WINDOW_TEXT_SHOW(g, m) SprAttrReset(g, m, 0x8000)
#define WINDOW_TEXT_HIDE(g, m) SprAttrSet(g, m, 0x8000)

// The sound's end at a scene change, for patches/sound_end.c: the game's sound thread, the queue its tasks are answered
// on, its synthesizer (libaudio's ALGlobals) and what closes it, and what puts the sound on and off the scheduler's
// list for retraces, with the scheduler at 0x64 in the sound's setup.
extern OSThread D_800D7920_D8520;
extern OSMesgQueue D_800D7B08_D8708;
extern u8 D_800D7B40_D8740[];
void func_8009EAEC_9F6EC(void* synth);
void func_80016734_17334(void* scheduler, s32 off);

#define SOUND_END func_80016190_16D90
#define SOUND_THREAD D_800D7920_D8520
#define SOUND_DONE D_800D7B08_D8708
#define SOUND_SYNTH D_800D7B40_D8740
#define SOUND_SYNTH_CLOSE func_8009EAEC_9F6EC
#define SOUND_RETRACES func_80016734_17334
#define SOUND_SCHEDULER 0x64

#endif

#ifndef __PATCHES_H__
#define __PATCHES_H__

// What every patch includes: the sections N64Recomp reads a patch's role from, the natives (syms.ld) and the decomp's
// headers.

#define RECOMP_EXPORT __attribute__((section(".recomp_export")))
#define RECOMP_PATCH __attribute__((section(".recomp_patch")))
#define RECOMP_FORCE_PATCH __attribute__((section(".recomp_force_patch")))
// Game state a patch keeps, which every copy in an online match must share: put first in the patches' memory
// (patches.ld's .patch_state, at 0x80801000), where online play's checker looks and a repair mends it
// (src/game/netplay.cpp, patch_state). A static that is this PC's own (what it draws, what its sound thread said) stays
// out.
#define PATCH_STATE __attribute__((section(".patch_state")))
#define RECOMP_DECLARE_EVENT(func)                                                          \
    _Pragma("GCC diagnostic push") _Pragma("GCC diagnostic ignored \"-Wunused-parameter\"") \
        __attribute__((noinline, weak, used, section(".recomp_event"))) void func {         \
    }                                                                                       \
    _Pragma("GCC diagnostic pop")

// libultra functions the runtime reimplements are called by their _recomp names (syms.ld).
#define osRecvMesg osRecvMesg_recomp
#define osEPiStartDma osEPiStartDma_recomp
#define osSendMesg osSendMesg_recomp
#define osJamMesg osJamMesg_recomp
#define osCreateMesgQueue osCreateMesgQueue_recomp
#define osCreateThread osCreateThread_recomp
#define osStartThread osStartThread_recomp
#define osGetThreadId osGetThreadId_recomp
#define osDestroyThread osDestroyThread_recomp

// libultra's gu functions the decomp leaves unnamed, by the names lib/mario-party-engine's patches call them.
#define guMtxF2L func_800A4010_A4C10
#define guMtxL2F func_800A40A8_A4CA8
#define guOrtho func_800A43C0_A4FC0

#include "common.h"

// The game's natives (src/game/recomp_api.cpp; process.c declares the scheduler's).
void recomp_load_overlays(u32 rom, void* ram, u32 size);

#endif

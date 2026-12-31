// Online play: a match that a player returns to goes on from the start of its party's latest turn (the engine's
// docs/netplay.md, A player's return). Every PC's game boots again; here the party is handed to the engine at the
// start of each turn, and a boot in such a match goes straight to its board with it.
//
// The party is what the game writes to its save for one (func_8007E180_7ED80: D_800F8C60, gPlayers and GwSystem as
// they are), and is taken up as the mode select takes up a saved one. It is not in the save itself: what the players
// chose about saving stays as it was.

#include "patches.h"

// The engine's natives (engine_native.h), syms.ld.
void mp_netplay_turn_saved(const void* party, u32 size);
u32 mp_netplay_go_on(void* party, u32 size);

#define COMMON_SIZE 0xC4
extern u8 D_800F8C60[COMMON_SIZE];
extern u8 D_800F8CD8[];  // the flags, inside it

#define CONTINUED 0x41  // the flag of a party taken up from a save
#define CONTINUE 0      // the flag that asks the board's start for it

#define OVL_BOARD_START 0x3D
#define OVL_LOGOS 0x57
#define OVL_MODE_SELECT 0x5B
#define OVL_TITLE 0x62

typedef struct {
    u8 common[COMMON_SIZE];
    GW_PLAYER players[4];
    GW_SYSTEM system;
} Party;

// The same on every PC: a party is with the engine.
PATCH_STATE static u32 party_kept;

// Every game frame (patches/netplay.c): a match back in the menus has no party to go on with.
void match_party_frame(void) {
    s32 overlay = D_800FA63C_FB23C;

    if (party_kept && (overlay == OVL_MODE_SELECT || overlay == OVL_TITLE || overlay == OVL_LOGOS)) {
        mp_netplay_turn_saved(NULL, 0);
        party_kept = 0;
    }
}

// @recomp The board clears this flag once a turn, before its first player moves and after the game's own save
// (func_800650F0_65CF0), and the board's start does for a new party. It is still set on the turn a party was taken up
// in: the engine has that one already when the party came from it, not when it came from a save.
RECOMP_PATCH void _ClearFlag(s32 flag) {
    if (flag == CONTINUED && D_800FA63C_FB23C != OVL_BOARD_START && (_CheckFlag(CONTINUED) == 0 || !party_kept)) {
        Party party;

        bcopy(D_800F8C60, party.common, sizeof party.common);
        bcopy(gPlayers, party.players, sizeof party.players);
        bcopy(&GwSystem, &party.system, sizeof party.system);
        mp_netplay_turn_saved(&party, sizeof party);
        party_kept = 1;
    }
    D_800F8CD8[flag / 8] &= ~(1 << flag % 8);
}

extern s8 D_80102708_103308;
extern s32 D_80102D50_36DEF0_BootLogos;
void func_80020070_20C70(s32);
void func_80102830_36D9D0_BootLogos(void);

// @recomp The logos, at boot: a match that goes on goes to its board, as the mode select does with a saved party
// (func_80107748_3843F8_name_5B), and leaves the title and the mode select to come back to.
RECOMP_PATCH void func_8010290C_36DAAC_BootLogos(void) {
    Party party;

    if (mp_netplay_go_on(&party, sizeof party) != 0) {
        func_80020070_20C70(1);
        omInitObjMan(16, 4);
        D_80102708_103308 = 1;
        bcopy(party.common, D_800F8C60, sizeof party.common);
        bcopy(party.players, gPlayers, sizeof party.players);
        bcopy(&party.system, &GwSystem, sizeof party.system);
        _SetFlag(CONTINUE);
        party_kept = 1;

        omovlhis[0].overlayID = OVL_TITLE;
        omovlhis[0].event = 0;
        omovlhis[0].stat = 0x192;
        omovlhis[1].overlayID = OVL_MODE_SELECT;
        omovlhis[1].event = 0;
        omovlhis[1].stat = 0x1014;
        omovlhisidx = 1;
        omOvlCallEx(OVL_BOARD_START, 0, 0x14);
        return;
    }
    D_80102D50_36DEF0_BootLogos = 0;
    func_80102830_36D9D0_BootLogos();
}

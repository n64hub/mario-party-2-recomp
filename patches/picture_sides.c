#include "picture_sides.h"

// The minigames whose room is one 320x240 picture behind the 3D, a CI8 sprite, and that go on past 4:3's sides in a
// wide window with more of the same room: Lights Out (lights_out_walls.c), Archer-ival (archer_ival_sides.c), Bumper
// Balloon Cars and Magnet Carta (room_sides.c), and, zoomed with its scene, Dizzy Dancing (dizzy_dancing_sides.c).
// Without it the picture's first and last columns, carried out there (lib/mario-party-engine's
// recomp_hud_front_pictures, widescreen.c's front_pictures), are flat bands of one colour a row.
//
// It's drawn over those as SprDisp ends the picture (us.toml's hooks on it), so everything the game draws after it,
// the 3D and what stands in front of that, is in front of it. At 4:3 all of it is outside the window.

#define CI8_COLOURS 256
#define PROJECTION_SCALE 480.0f

s32 widescreen_current_overlay(void);
void guOrtho(Mtx* m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);

static const struct {
    s32 overlay;
    Gfx* (*make)(u8* texels, u16* palette);
} rooms[] = {
    { 0x09, arena_sides },
    { 0x15, lights_out_sides },
    { 0x17, archer_ival_sides },
    { 0x20, vault_sides },
    { 0x36, dizzy_dancing_sides },
};

static Mtx projection;
static Mtx identity;
static Vp viewport = { { { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 }, { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 } } };
static u8* room = NULL;
static Gfx* (*make_sides)(u8* texels, u16* palette);
// The picture the sides were made from: its minigame, texels, palette and a sum of its sides' columns; and their list.
static u32 made_from[4];
static Gfx* sides = NULL;

Gfx* picture_sides_begin(Gfx* list, f32 zoom) {
    f32 across = SCREEN_W / 2 / zoom;
    f32 down = SCREEN_H / 2 / zoom;

    guOrtho(&projection, SCREEN_W / 2 - across, SCREEN_W / 2 + across, SCREEN_H / 2 + down, SCREEN_H / 2 - down, -1, 1,
            PROJECTION_SCALE);
    // The clip space's own box, so no change.
    guOrtho(&identity, -1, 1, -1, 1, 1, -1, 1.0f);

    gEXEnable(list++);
    gEXPushScissor(list++);
    gEXSetScissor(list++, G_SC_NON_INTERLACE, G_EX_ORIGIN_LEFT, G_EX_ORIGIN_RIGHT, 0, 0, 0, SCREEN_H);
    gEXPushViewport(list++);
    gSPViewport(list++, &viewport);
    gEXPushProjectionMatrix(list++);
    gEXMatrixGroup(list++, G_EX_ID_IGNORE, G_EX_INTERPOLATE_SIMPLE, G_EX_PUSH, G_MTX_PROJECTION, G_EX_COMPONENT_SKIP,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_ORDER_LINEAR, G_EX_EDIT_NONE, G_EX_ASPECT_ADJUST,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP);
    gSPMatrix(list++, &projection, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
    gEXMatrixGroupNoInterpolate(list++, G_EX_PUSH, G_MTX_MODELVIEW, G_EX_EDIT_NONE);
    gSPMatrix(list++, &identity, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_PUSH);
    gEXPushGeometryMode(list++);
    gSPClearGeometryMode(list++, G_ZBUFFER | G_CULL_BOTH | G_LIGHTING | G_FOG | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR);
    gSPSetGeometryMode(list++, G_SHADE | G_SHADING_SMOOTH);
    gSPTexture(list++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPPipeSync(list++);
    gEXPushOtherMode(list++);
    gEXPushCombineMode(list++);
    gDPSetCycleType(list++, G_CYC_1CYCLE);
    gDPSetTexturePersp(list++, G_TP_PERSP);
    gDPSetTextureLUT(list++, G_TT_NONE);
    gDPSetTextureFilter(list++, G_TF_BILERP);
    gDPSetAlphaCompare(list++, G_AC_NONE);
    gDPSetRenderMode(list++, G_RM_OPA_SURF, G_RM_OPA_SURF2);
    gDPSetCombineMode(list++, G_CC_MODULATERGB, G_CC_MODULATERGB);
    return list;
}

Gfx* picture_sides_end(Gfx* list) {
    gDPPipeSync(list++);
    gEXPopCombineMode(list++);
    gEXPopOtherMode(list++);
    gEXPopGeometryMode(list++);
    gSPPopMatrix(list++, G_MTX_MODELVIEW);
    gEXPopMatrixGroup(list++, G_MTX_MODELVIEW);
    gEXPopMatrixGroup(list++, G_MTX_PROJECTION);
    gEXPopProjectionMatrix(list++);
    gEXPopViewport(list++);
    gEXPopScissor(list++);
    gSPEndDisplayList(list++);
    return list;
}

// SprDisp(gfx, sprite)'s start: a sprite's data at 0x84 (its frames, 12 bytes each, at +0, its palette at +0xC, its
// bits a texel at +0x18), the frame shown an s16 at 0x90: its texels, then its width and height, u16s.
void picture_sides_sprite(Gfx** gfx, u8* sprite) {
    s32 overlay = widescreen_current_overlay();
    u8* data;
    u8* frame;
    u32 i;

    (void)gfx;
    room = NULL;
    make_sides = NULL;
    for (i = 0; i < sizeof(rooms) / sizeof(rooms[0]); i++) {
        if (rooms[i].overlay == overlay) {
            make_sides = rooms[i].make;
        }
    }
    if (make_sides == NULL) {
        return;
    }
    data = *(u8**)(sprite + 0x84);
    if ((data == NULL) || (*(u8**)data == NULL)) {
        return;
    }
    frame = *(u8**)data + *(s16*)(sprite + 0x90) * 12;
    if ((*(u16*)(frame + 4) == SCREEN_W) && (*(u16*)(frame + 6) == SCREEN_H) && (*(u16*)(data + 0x18) == 8) &&
        (*(u8**)frame != NULL) && (*(u16**)(data + 0xC) != NULL)) {
        room = data;
    }
}

// Its end, the picture drawn.
void picture_sides_sprite_drawn(Gfx** gfx) {
    u32 overlay = widescreen_current_overlay();
    u8* texels;
    u16* palette;
    u32 sum = 0x811C9DC5;
    s32 x;
    s32 y;

    if (room == NULL) {
        return;
    }
    texels = **(u8***)room;
    palette = *(u16**)(room + 0xC);
    room = NULL;

    for (y = 0; y < SCREEN_H; y++) {
        for (x = 0; x < EDGE_COLUMNS; x++) {
            sum = (sum ^ palette[texels[y * SCREEN_W + x]]) * 0x01000193;
            sum = (sum ^ palette[texels[y * SCREEN_W + SCREEN_W - 1 - x]]) * 0x01000193;
        }
    }
    if ((sides == NULL) || (made_from[0] != overlay) || (made_from[1] != (u32)texels) ||
        (made_from[2] != (u32)palette) || (made_from[3] != sum)) {
        sides = make_sides(texels, palette);
        made_from[0] = overlay;
        made_from[1] = (u32)texels;
        made_from[2] = (u32)palette;
        made_from[3] = sum;
    }

    gSPDisplayList((*gfx)++, sides);
    // The sides' textures filled the texture memory the picture's palette was loaded into.
    gDPLoadTLUT_pal256((*gfx)++, palette);
}

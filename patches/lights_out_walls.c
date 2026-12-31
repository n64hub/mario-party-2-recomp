#include "patches.h"
#include "rt64_extended_gbi.h"

// Lights Out's (overlay 0x15) room past 4:3's sides (n64hub/mario-party-trinity-recomp#1000).
//
// The room is one 320x240 picture behind the 3D, a CI8 sprite: riveted yellow panels lit by three green lamps, a
// platform, and a dark blue floor. A wide window shows more than it holds, and its first and last columns carried out
// there (lib/mario-party-engine's recomp_hud_front_pictures) were flat bands of one colour a row. Here more of the
// same wall is drawn over those: panels in the picture's own colours at its side, row by row, so its two seams, the
// wall's foot and the floor's fade to black go straight on, with an upright seam every PANEL pixels as the
// middle's panels have, rivets beside it and the wall's grain, and no lamp. It darkens outward, as the lamps' light
// falls off, to nearly black.
//
// It's drawn as SprDisp ends the picture (us.toml's hooks on it), so everything the game draws after it, the 3D (a
// hammer swung past 4:3's side) and the dark, is in front of it. At 4:3 all of it is outside the window.

#define LIGHTS_OUT 0x15
#define SCREEN_W 320
#define SCREEN_H 240
#define CI8_COLOURS 256

// A panel's width, and how far past the picture's side the first upright seam is.
#define PANEL 64
#define FIRST_SEAM 36
// The rows the picture's upper seam slopes over at its sides (straight on from its outermost column alone), how many
// columns the other rows' colours are the average of, and the row the wall ends at.
#define SEAM_TOP 28
#define SEAM_BOTTOM 36
#define EDGE_COLUMNS 4
#define WALL_ROWS 141
// A rivet's distance from its seam.
#define RIVET 7

// The panels are RGBA32, 1024 texels of which fill the texture memory: 16 rows a load, 14 of them drawn, the others
// there for the filter.
#define LOAD_ROWS 16
#define STRIP_ROWS 14
#define STRIPS ((SCREEN_H + STRIP_ROWS - 1) / STRIP_ROWS)
#define COMMANDS 1024
#define PROJECTION_SCALE 480.0f

s32 widescreen_current_overlay(void);
void guOrtho(Mtx* m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);

// How much of the wall's light is left (of 255) this far past the picture's side. 53 is a 16:9 window's side, 107 a
// 21:9's and 267 a 32:9's.
static const struct {
    s16 out;
    u8 light;
} falloff[] = {
    { 0, 255 }, { 20, 219 }, { 53, 107 }, { 107, 51 }, { 200, 26 }, { 400, 15 }, { 640, 15 },
};
#define STEPS ((s32)(sizeof(falloff) / sizeof(falloff[0])))

static const u8 rivet_rows[] = { 6, 25, 43, 86, 104, 133 };

static u32 panels[2][SCREEN_H][PANEL] __attribute__((aligned(64)));
static Vtx vertices[2][STRIPS][STEPS * 2];
static Gfx walls[COMMANDS] __attribute__((aligned(8)));
static Mtx projection;
static Mtx identity;
static Vp viewport = { { { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 }, { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 } } };
static u8* room = NULL;
// The picture the panels were made from: its texels, palette and a sum of its sides' columns.
static u32 made_from[3];

static u32 grain(u32 x, u32 y) {
    u32 h = (x * 73856093) ^ (y * 19349663);

    h ^= h >> 13;
    h *= 1274126177;
    return (h >> 16) & 7;
}

// How bright the panel is at x (of PANEL, FIRST_SEAM its seam) and y, in 256ths of the picture's side there.
static s32 relief(s32 x, s32 y) {
    s32 r = x - FIRST_SEAM;
    s32 light = 238 + (s32)grain(x, y) * 5;
    s32 i;

    if (r < -PANEL / 2) {
        r += PANEL;
    }
    switch (r) {
        case -1:
            light = light * 218 / 256;
            break;
        case 0:
            light = light * 128 / 256;
            break;
        case 1:
            light = light * 179 / 256;
            break;
        case 2:
            light = light * 287 / 256;
            break;
    }
    for (i = 0; i < (s32)sizeof(rivet_rows); i++) {
        s32 dx = ((r < 0) ? -r : r) - RIVET;
        s32 dy = y - rivet_rows[i];

        if ((dx >= -1) && (dx <= 1) && (dy >= -1) && (dy <= 1)) {
            // Lit from above on its side towards the lamps, which is the smaller x on either side of the room.
            s32 lit = ((r < 0) ? -dx : dx) + dy;

            light = light * ((lit < 0) ? 358 : ((lit > 0) ? 154 : 282)) / 256;
        }
    }
    return light;
}

// One side's panels, x outward from the picture's side.
static void make_panels(s32 side, u8* texels, u16* palette) {
    s32 x;
    s32 y;
    s32 i;
    s32 c;

    for (y = 0; y < SCREEN_H; y++) {
        s32 columns = ((y >= SEAM_TOP) && (y <= SEAM_BOTTOM)) ? 1 : EDGE_COLUMNS;
        s32 sum[3] = { 0, 0, 0 };

        for (i = 0; i < columns; i++) {
            u32 colour = palette[texels[y * SCREEN_W + (side ? (SCREEN_W - 1 - i) : i)]];

            for (c = 0; c < 3; c++) {
                s32 v = (colour >> (11 - 5 * c)) & 0x1F;

                sum[c] += (v << 3) | (v >> 2);
            }
        }
        // The upper seam's two darkest pixels at the picture's left are purple, a line of it over a whole wall: brown,
        // as at its right.
        if ((columns == 1) && (sum[2] > sum[0] / 3)) {
            sum[2] = sum[0] / 3;
        }
        for (x = 0; x < PANEL; x++) {
            s32 light = (y < WALL_ROWS) ? relief(x, y) : 256;
            u32 texel = 0xFF;

            for (c = 0; c < 3; c++) {
                s32 v = (sum[c] * light) / (columns * 256);

                texel |= (u32)((v > 255) ? 255 : v) << (24 - 8 * c);
            }
            panels[side][y][x] = texel;
        }
    }
}

static void make_walls(void) {
    Gfx* list = walls;
    s32 side;
    s32 strip;
    s32 i;

    guOrtho(&projection, 0, SCREEN_W, SCREEN_H, 0, -1, 1, PROJECTION_SCALE);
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

    for (side = 0; side < 2; side++) {
        for (strip = 0; strip < STRIPS; strip++) {
            Vtx* v = vertices[side][strip];
            s32 top = strip * STRIP_ROWS;
            s32 bottom = (top + STRIP_ROWS > SCREEN_H) ? SCREEN_H : top + STRIP_ROWS;
            s32 first = (top == 0) ? 0 : top - 1;
            s32 last = (first + LOAD_ROWS > SCREEN_H) ? SCREEN_H - 1 : first + LOAD_ROWS - 1;

            for (i = 0; i < STEPS; i++) {
                s32 out = falloff[i].out;
                s32 j;

                for (j = 0; j < 2; j++) {
                    Vtx* p = &v[i * 2 + j];

                    p->v.ob[0] = side ? (SCREEN_W + out) : -out;
                    p->v.ob[1] = j ? bottom : top;
                    p->v.ob[2] = 0;
                    p->v.flag = 0;
                    p->v.tc[0] = out << 5;
                    p->v.tc[1] = ((j ? bottom : top) - first) << 5;
                    p->v.cn[0] = p->v.cn[1] = p->v.cn[2] = falloff[i].light;
                    p->v.cn[3] = 0xFF;
                }
            }
            gDPPipeSync(list++);
            gDPLoadTextureBlock(list++, panels[side][first], G_IM_FMT_RGBA, G_IM_SIZ_32b, PANEL, last - first + 1, 0,
                                G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMIRROR | G_TX_CLAMP, 6, G_TX_NOMASK, G_TX_NOLOD,
                                G_TX_NOLOD);
            gSPVertex(list++, v, STEPS * 2, 0);
            for (i = 0; i < STEPS - 1; i++) {
                s32 a = i * 2;

                gSP2Triangles(list++, a, a + 1, a + 3, 0, a, a + 3, a + 2, 0);
            }
        }
    }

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
}

// SprDisp(gfx, sprite)'s start: a sprite's data at 0x84 (its frames, 12 bytes each, at +0, its palette at +0xC, its
// bits a texel at +0x18), the frame shown an s16 at 0x90: its texels, then its width and height, u16s.
void lights_out_sprite(Gfx** gfx, u8* sprite) {
    u8* data;
    u8* frame;

    (void)gfx;
    room = NULL;
    if (widescreen_current_overlay() != LIGHTS_OUT) {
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
void lights_out_sprite_drawn(Gfx** gfx) {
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
    if ((made_from[0] != (u32)texels) || (made_from[1] != (u32)palette) || (made_from[2] != sum)) {
        make_panels(0, texels, palette);
        make_panels(1, texels, palette);
        make_walls();
        made_from[0] = (u32)texels;
        made_from[1] = (u32)palette;
        made_from[2] = sum;
    }

    gSPDisplayList((*gfx)++, walls);
    // The panels filled the texture memory the picture's palette was loaded into.
    gDPLoadTLUT_pal256((*gfx)++, palette);
}

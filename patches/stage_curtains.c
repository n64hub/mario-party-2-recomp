// The dark blue stage curtains at a wide window's sides in Hammer Slammer (overlay 0x04). Its picture is made for 4:3:
// the tower's light is at the screen's top and the seesaw and the player at its bottom, so nothing of it can be cut to
// fill a wider window, and its painted space ends at the screen's sides. It is drawn at 4:3 whole (widescreen.c's
// curtain_scenes), and the window's sides past it are two curtains pulled back, the same as at the sides of Mario Party
// 3's Winner's Wheel (its patches/game_guy_curtains.c): a darker one hanging straight behind, its inner edge over the
// picture's side by a few pixels (so no seam shows between them), and a brighter one in front, gathered at a tie and
// flaring out under it.
//
// Their cloth is the game's own, a stage's curtain and its gold trim (CURTAIN_FILE's textures CLOTH_BMP, 32x32 texels,
// and TRIM_BMP, 32x16, 16 colours each), read from the player's ROM as the minigame starts. The cloth is one fold,
// nearly as dark where it is light as where it is dark, so its light and dark are drawn apart to fold_dark and
// fold_light: red in the file, here the midnight blue of the picture's space, and the trim's gold dimmed to go with it,
// so the eye stays on the tower (red and bright, they stood out of the picture: Mario Party Trinity #1145). They cast a
// soft shadow on the picture along their inner edge, and grow darker out to the window's sides. A pleat is one texture
// wide, every other one mirrored, and a wider window shows more pleats, never wider ones: they hang out to FAR pixels
// past 4:3 on each side, a 48:9 window's. The front curtain's hem is the trim, its points down, cut out around them so
// the curtain behind, which hangs on past the screen's bottom, shows there.
//
// us.toml's hook at the start of SprLayerHook draws them. The game draws a frame's 3D first, with the items in their
// frames over it, then calls that function for the sprites in front (the countdown, FINISH), then the text windows and
// the wipe: the curtains are over the stage and under everything else. A scissor from the window's left edge to its
// right is theirs alone. Nothing of them is the game's state: their mesh and their display lists are made once, the
// same for every window, and the file is read and let go of whatever the window's shape, so the game's heap is the
// same on every PC (online play).

#include "patches.h"
#include "rt64_extended_gbi.h"
#include "../lib/mario-party-engine/patches/camera_view.h"

f32 mp_aspect_ratio(void);
s32 recomp_bg_zoom_2d(void);
void guOrtho(Mtx* m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);
void guMtxF2L(float mf[4][4], Mtx* m);
void* DataRead(s32 id);
void HuMemMemoryFreePerm(void* data);

#define SCREEN_W 320
#define SCREEN_H 240
// A window no wider than this is 4:3's, with no sides to fill.
#define NARROWEST (4.0f / 3.0f + 0.01f)

#define CURTAIN_FILE 0xE0000
#define CLOTH_BMP 16
#define TRIM_BMP 17
#define CLOTH 32 // texels across, and down with the trim under the cloth
#define TRIM 16  // the trim's rows
#define TRIM_BRIGHT 180 // how bright the trim's own colours are drawn, out of 255
#define COLORS 16

// The mesh's vertices are in sixteenths of a pixel.
#define UNIT 16
// How far past 4:3's side the straight curtain hangs.
#define FAR 480.0f
#define BACK_PLEATS 24
#define FRONT_PLEATS 4
// The rows of vertices, a pleat's two sides of which fill the RSP's 32: every 16 pixels down to the hem's top, and the
// screen's bottom.
#define ROWS 15
#define HEM_TOP 208
// The texture's rows from its top to the end of its trim's points, at the screen's bottom.
#define HEM_ROWS 29
// Where the front curtain is tied.
#define TIE 152.0f
#define SIDES 2
#define COLUMNS ((BACK_PLEATS + 1) + (FRONT_PLEATS + 1))
// A side's shadow on the picture: how many pixels in from the curtains' inner edge it reaches, and how dark it is at the
// edge, out of 255. And the dark over the curtains: where it starts and is darkest, in pixels past 4:3's side, and how
// dark that is.
#define SHADOW 20.0f
#define SHADOW_ALPHA 150
#define DARK_FROM 4.0f
#define DARK_TO 90.0f
#define DARK_ALPHA 90
#define SHADE_COLUMNS 3
// The commands of a side's pleats, its shadow's and its dark's (a load of vertices and fourteen quads each, two
// triangles a command), and those around them.
#define COMMANDS (SIDES * (BACK_PLEATS + FRONT_PLEATS + (SHADE_COLUMNS - 1) * 2) * ROWS + 112)

static s32 hung; // whether the scene playing has the curtains, and the sides are theirs and not black
static s32 sewn; // whether the mesh and the lists are made
static u16 cloth[CLOTH * CLOTH] __attribute__((aligned(8)));
static Vtx mesh[SIDES][COLUMNS][ROWS];
static Vtx shadow[SIDES][SHADE_COLUMNS][ROWS];
static Vtx dark[SIDES][SHADE_COLUMNS][ROWS];
static Gfx draw[COMMANDS];
static Gfx restore[16];
static Mtx projection;
static Mtx units;
static Vp viewport = { { { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 }, { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 } } };

static u32 be32(const u8* p) {
    return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3];
}

static s32 be16(const u8* p) {
    return (p[0] << 8) | p[1];
}

// A model file's chunk of a kind with an id: its tag and its size, 4 bytes each, then its id first in its bytes. They
// start at 0xC, each on an even byte, and STRG is the last.
static const u8* chunk(const u8* data, u32 tag, s32 id) {
    u32 i = 0xC;

    while ((i < 0x100000) && (be32(data + i) != 0x53545247)) {
        if ((be32(data + i) == tag) && (be16(data + i + 8) == id)) {
            return data + i + 8;
        }
        i += 8 + be32(data + i + 4);
        i += i & 1;
    }
    return NULL;
}

// A texture of the file and its palette: a BMP1 chunk is the texture's id, its format, its width, its height, its
// palette's id and its pixels from byte 17, two to a byte; a PAL1 chunk the palette's id, its count and its colours, 4
// bytes each. FALSE where it isn't there at that size.
static s32 texture(const u8* data, s32 id, s32 height, const u8** bmp, const u8** pal) {
    *bmp = chunk(data, 0x424D5031, id);
    *pal = (*bmp != NULL) ? chunk(data, 0x50414C31, be16(*bmp + 9)) : NULL;
    return (*pal != NULL) && (be16(*pal + 2) <= COLORS) && (be16(*bmp + 5) == CLOTH) && (be16(*bmp + 7) == height);
}

// The colour of a texture's texel i, 4 bytes.
static const u8* texel(const u8* bmp, const u8* pal, s32 i) {
    s32 index = (i & 1) ? (bmp[17 + i / 2] & 0xF) : (bmp[17 + i / 2] >> 4);

    return pal + 4 + ((index < be16(pal + 2)) ? index : 0) * 4;
}

// The cloth's colours where its fold is darkest and lightest.
static const u8 fold_dark[3] = { 10, 14, 44 };
static const u8 fold_light[3] = { 46, 64, 150 };

static s32 fold(s32 channel, f32 lit) {
    return fold_dark[channel] + (s32)((f32)(fold_light[channel] - fold_dark[channel]) * lit);
}

// The curtains' texture from the game's file, its colours 16-bit: the cloth's first row, its light and dark drawn apart,
// down to the trim, which is upside down.
static void read_cloth(void) {
    u8* data = DataRead(CURTAIN_FILE);
    const u8* bmp;
    const u8* pal;
    s32 x;
    s32 y;

    if (data == NULL) {
        return;
    }
    if (texture(data, CLOTH_BMP, CLOTH, &bmp, &pal)) {
        s32 darkest = 255;
        s32 lightest = 0;

        for (x = 0; x < CLOTH; x++) {
            s32 red = texel(bmp, pal, x)[0];

            darkest = (red < darkest) ? red : darkest;
            lightest = (red > lightest) ? red : lightest;
        }
        for (x = 0; x < CLOTH; x++) {
            f32 lit = (lightest > darkest) ? ((f32)(texel(bmp, pal, x)[0] - darkest) / (f32)(lightest - darkest)) : 1.0f;

            for (y = 0; y < CLOTH - TRIM; y++) {
                cloth[y * CLOTH + x] = GPACK_RGBA5551(fold(0, lit), fold(1, lit), fold(2, lit), 1);
            }
        }
    }
    if (texture(data, TRIM_BMP, TRIM, &bmp, &pal)) {
        for (y = 0; y < TRIM; y++) {
            for (x = 0; x < CLOTH; x++) {
                const u8* c = texel(bmp, pal, (TRIM - 1 - y) * CLOTH + x);
                s32 red = c[0] * TRIM_BRIGHT / 255;
                s32 green = c[1] * TRIM_BRIGHT / 255;
                s32 blue = c[2] * TRIM_BRIGHT / 255;

                cloth[(CLOTH - TRIM + y) * CLOTH + x] = GPACK_RGBA5551(red, green, blue, c[3] >> 7);
            }
        }
    }
    HuMemMemoryFreePerm(data);
}

static f32 eased(f32 from, f32 to, f32 t) {
    return from + (to - from) * t * t * (3.0f - 2.0f * t);
}

// A curtain's inner edge at a line, in pixels out from 4:3's side, and how wide the pleats are there together.
static void back_shape(f32 y, f32* edge, f32* width) {
    f32 t = y / (SCREEN_H / 2);

    // Furthest over the picture at the top and bottom, out to 1.5 pixels over it at the middle line.
    t = (t < 1.0f) ? t : (2.0f - t);
    *edge = eased(-6.5f, -1.5f, t);
    *width = FAR;
}

static void front_shape(f32 y, f32* edge, f32* width) {
    f32 t;

    if (y < TIE) {
        t = y / TIE;
        t = t * (0.7f + 0.3f * t); // the cloth falls out slowly at first
        *edge = eased(-8.0f, 26.0f, t);
        *width = eased(64.0f, 26.0f, t);
    } else {
        t = (y - TIE) / (SCREEN_H - TIE);
        *edge = eased(26.0f, 12.0f, t);
        *width = eased(26.0f, 44.0f, t);
    }
}

// How light a curtain is at its column, out of 255: dark at its inner edge, so that it stands off what is behind it, and
// the back one dark under the front one.
static const u8 back_light[] = { 77, 128, 155, 158 };
static const u8 front_light[] = { 140, 242, 236, 230, 153 };

static void sew_curtain(s32 side, Vtx (*columns)[ROWS], s32 pleats, void (*shape)(f32, f32*, f32*), const u8* light,
                        s32 lights) {
    s32 column;
    s32 row;

    for (row = 0; row < ROWS; row++) {
        s32 y = (row < ROWS - 1) ? (row * 16) : SCREEN_H;
        f32 edge;
        f32 width;
        f32 tied = ((f32)y - TIE) / 24.0f;

        shape((f32)y, &edge, &width);
        // The front curtain is darker where it is tied.
        tied = (tied < 0.0f) ? (1.0f + tied) : (1.0f - tied);
        tied = ((pleats == FRONT_PLEATS) && (tied > 0.0f)) ? (1.0f - 0.2f * tied) : 1.0f;
        for (column = 0; column <= pleats; column++) {
            Vtx* v = &columns[column][row];
            f32 out = edge + width * (f32)column / (f32)pleats;
            s32 lit = (s32)((f32)light[(column < lights) ? column : (lights - 1)] * tied);

            v->v.ob[0] = (s16)((side == 0) ? (-out * UNIT) : ((SCREEN_W + out) * UNIT));
            v->v.ob[1] = y * UNIT;
            v->v.ob[2] = 0;
            v->v.flag = 0;
            // Thirty-seconds of a texel, the texture's perspective on (a board's map is drawn with it off, at 64 a
            // texel). A texel and a half in from the texture's sides, past its outline, which is black.
            v->v.tc[0] = (column & 1) ? (CLOTH * 32 - 48) : 48;
            v->v.tc[1] = ((pleats == FRONT_PLEATS) && (y > HEM_TOP)) ? (HEM_ROWS * 32) : 0;
            v->v.cn[0] = v->v.cn[1] = v->v.cn[2] = lit;
            v->v.cn[3] = 255;
        }
    }
}

// A point of the shadow or the dark: black, as dark as its alpha.
static void shade_vertex(Vtx* v, s32 side, f32 out, s32 y, s32 alpha) {
    v->v.ob[0] = (s16)((side == 0) ? (-out * UNIT) : ((SCREEN_W + out) * UNIT));
    v->v.ob[1] = y * UNIT;
    v->v.ob[2] = 0;
    v->v.flag = 0;
    v->v.tc[0] = v->v.tc[1] = 0;
    v->v.cn[0] = v->v.cn[1] = v->v.cn[2] = 0;
    v->v.cn[3] = alpha;
}

// A side's shadow, from the curtains' inner edge in over the picture, quicker near the edge, and the dark over them.
static void sew_shades(s32 side) {
    static const u8 shadow_alpha[SHADE_COLUMNS] = { SHADOW_ALPHA, SHADOW_ALPHA * 3 / 10, 0 };
    static const u8 dark_alpha[SHADE_COLUMNS] = { 0, DARK_ALPHA, DARK_ALPHA };
    static const f32 dark_at[SHADE_COLUMNS] = { DARK_FROM, DARK_TO, FAR };
    s32 column;
    s32 row;

    for (row = 0; row < ROWS; row++) {
        s32 y = (row < ROWS - 1) ? (row * 16) : SCREEN_H;
        f32 edge;
        f32 front_edge;
        f32 width;

        back_shape((f32)y, &edge, &width);
        front_shape((f32)y, &front_edge, &width);
        edge = (front_edge < edge) ? front_edge : edge;
        for (column = 0; column < SHADE_COLUMNS; column++) {
            shade_vertex(&shadow[side][column][row], side,
                         edge - SHADOW * (f32)column / (f32)(SHADE_COLUMNS - 1), y, shadow_alpha[column]);
            shade_vertex(&dark[side][column][row], side, dark_at[column], y, dark_alpha[column]);
        }
    }
}

static Gfx* draw_curtain(Gfx* gfx, Vtx (*columns)[ROWS], s32 pleats) {
    s32 pleat;
    s32 row;

    for (pleat = 0; pleat < pleats; pleat++) {
        gSPVertex(gfx++, columns[pleat], ROWS * 2, 0);
        for (row = 0; row < ROWS - 1; row++) {
            gSP2Triangles(gfx++, row, row + ROWS, row + ROWS + 1, 0, row, row + ROWS + 1, row + 1, 0);
        }
    }
    return gfx;
}

static void sew(void) {
    f32 m[4][4];
    Gfx* gfx = draw;
    s32 side;
    s32 i;
    s32 j;

    for (side = 0; side < SIDES; side++) {
        sew_curtain(side, mesh[side], BACK_PLEATS, back_shape, back_light, sizeof(back_light));
        sew_curtain(side, mesh[side] + BACK_PLEATS + 1, FRONT_PLEATS, front_shape, front_light, sizeof(front_light));
        sew_shades(side);
    }
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            m[i][j] = (i == j) ? ((i < 2) ? (1.0f / UNIT) : 1.0f) : 0.0f;
        }
    }
    guMtxF2L(m, &units);
    // At this scale every entry is a whole number, so the projection is exact (the engine's board_back.c says why).
    guOrtho(&projection, 0, SCREEN_W, SCREEN_H, 0, -1, 1, 480.0f);

    gEXEnable(gfx++);
    gDPPipeSync(gfx++);
    gEXPushScissor(gfx++);
    gEXSetScissor(gfx++, G_SC_NON_INTERLACE, G_EX_ORIGIN_LEFT, G_EX_ORIGIN_RIGHT, 0, 0, 0, SCREEN_H);
    gEXPushViewport(gfx++);
    gSPViewport(gfx++, &viewport);
    gEXPushProjectionMatrix(gfx++);
    // A projection of no ID with its aspect the window's, as the engine's board_back.c draws a board's map.
    gEXMatrixGroup(gfx++, G_EX_ID_IGNORE, G_EX_INTERPOLATE_SIMPLE, G_EX_NOPUSH, G_MTX_PROJECTION, G_EX_COMPONENT_SKIP,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_ORDER_LINEAR, G_EX_EDIT_NONE, G_EX_ASPECT_ADJUST,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP);
    gSPMatrix(gfx++, &projection, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
    gEXMatrixGroupNoInterpolate(gfx++, G_EX_PUSH, G_MTX_MODELVIEW, G_EX_EDIT_NONE);
    gSPMatrix(gfx++, &units, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_PUSH);
    gEXPushGeometryMode(gfx++);
    gSPClearGeometryMode(gfx++, G_ZBUFFER | G_CULL_BOTH | G_LIGHTING | G_FOG | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR);
    gSPSetGeometryMode(gfx++, G_SHADE | G_SHADING_SMOOTH);
    gEXPushOtherMode(gfx++);
    gEXPushCombineMode(gfx++);
    gDPSetCycleType(gfx++, G_CYC_1CYCLE);
    gDPSetTexturePersp(gfx++, G_TP_PERSP);
    gDPSetTextureDetail(gfx++, G_TD_CLAMP);
    gDPSetTextureLOD(gfx++, G_TL_TILE);
    gDPSetTextureLUT(gfx++, G_TT_NONE);
    gDPSetTextureFilter(gfx++, G_TF_BILERP);
    gDPSetTextureConvert(gfx++, G_TC_FILT);
    gDPSetCombineKey(gfx++, G_CK_NONE);
    gDPSetAlphaCompare(gfx++, G_AC_NONE);
    gDPSetRenderMode(gfx++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineMode(gfx++, G_CC_SHADE, G_CC_SHADE);
    for (side = 0; side < SIDES; side++) {
        gfx = draw_curtain(gfx, shadow[side], SHADE_COLUMNS - 1);
    }
    gDPPipeSync(gfx++);
    gDPSetRenderMode(gfx++, G_RM_TEX_EDGE, G_RM_TEX_EDGE2);
    gDPSetCombineMode(gfx++, G_CC_MODULATERGBA, G_CC_MODULATERGBA);
    gSPTexture(gfx++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPLoadTextureBlock(gfx++, cloth, G_IM_FMT_RGBA, G_IM_SIZ_16b, CLOTH, CLOTH, 0, G_TX_NOMIRROR | G_TX_CLAMP,
                        G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    for (side = 0; side < SIDES; side++) {
        gfx = draw_curtain(gfx, mesh[side], BACK_PLEATS);
        gfx = draw_curtain(gfx, mesh[side] + BACK_PLEATS + 1, FRONT_PLEATS);
    }
    gDPPipeSync(gfx++);
    gDPSetRenderMode(gfx++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineMode(gfx++, G_CC_SHADE, G_CC_SHADE);
    for (side = 0; side < SIDES; side++) {
        gfx = draw_curtain(gfx, dark[side], SHADE_COLUMNS - 1);
    }
    gDPPipeSync(gfx++);
    gEXPopCombineMode(gfx++);
    gEXPopOtherMode(gfx++);
    gEXPopGeometryMode(gfx++);
    gSPPopMatrix(gfx++, G_MTX_MODELVIEW);
    gEXPopMatrixGroup(gfx++, G_MTX_MODELVIEW);
    // RT64's own group for a projection in place of the curtains' (the engine's board_back_end says why not a pop).
    gEXMatrixGroup(gfx++, G_EX_ID_AUTO, G_EX_INTERPOLATE_DECOMPOSE, G_EX_NOPUSH, G_MTX_PROJECTION, G_EX_COMPONENT_AUTO,
                   G_EX_COMPONENT_AUTO, G_EX_COMPONENT_AUTO, G_EX_COMPONENT_AUTO, G_EX_COMPONENT_AUTO,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_AUTO, G_EX_ORDER_AUTO, G_EX_EDIT_NONE, G_EX_ASPECT_AUTO,
                   G_EX_COMPONENT_SKIP, G_EX_COMPONENT_AUTO);
    gEXPopProjectionMatrix(gfx++);
    gEXPopViewport(gfx++);
    gSPEndDisplayList(gfx++);

    gfx = restore;
    gEXEnable(gfx++);
    gEXPopScissor(gfx++);
    gSPEndDisplayList(gfx++);
    sewn = TRUE;
}

// widescreen.c's: a scene starts, with the curtains at its sides or without.
void stage_curtains_hang(s32 curtains) {
    hung = curtains && recomp_bg_zoom_2d();
    if (curtains) {
        if (!sewn) {
            sew();
        }
        read_cloth();
    }
}

// us.toml's hook at the start of SprLayerHook, with the address of the display list's pointer it draws through.
void stage_curtains_draw(Gfx** gfx) {
    if (!hung || (mp_aspect_ratio() <= NARROWEST)) {
        return;
    }
    gSPDisplayList((*gfx)++, draw);
    // Under a sideways wipe, its triangle again after a viewport set, before the scissor goes back (the engine's
    // camera_view_span).
    camera_view_span(gfx);
    gSPDisplayList((*gfx)++, restore);
}

// The title screen's logo patch cut down to the logo. The title screen is one of the game's 2D background pictures
// (func_80050E00 loads one by its number) with the logo and the copyright line painted in: picture 0x3E. Its opening, a
// stage whose curtain rises on a picture the view then zooms into, and the wait for the logo after it, show another,
// 0x3F, the scene without them. The logo's entrance swaps in 0x3E with two patches over it: a sprite of the copyright
// line's area without it, which it fades out, and a patch over the logo's area, (28, 29) to (290, 111) of the game's
// 320x240: a 32-bit picture of that area without the logo (file 0xE001B, func_80105280_3D77A0_TitleScreenAndIntro's, at
// D_801110E0), drawn by func_80104778_3D6C98_TitleScreenAndIntro, whose pixels' alpha the logo's entrance takes from a
// 64x64 wipe as it grows (func_8010D684_3DFBA4_TitleScreenAndIntro, at D_80112144), uncovering the logo. The patch's
// scenery is softer than the picture's own, painted over, so as the patch was drawn at a high resolution, the scenery
// round the logo, and the stars above it, changed as the logo came, sharper where it was uncovered.
//
// Here, once the picture's tiles under the patch are in, each of the patch's pixels is compared with the picture's
// under it: the logo, and the white cloud it sits on, differ from the patch by far more than its painting does. The
// region of those connected to the patch's middle row, a pixel wider and with its holes filled, is the logo's; the
// rest of the patch (the scenery round the cloud, and stray pixels of it the painting changed) is made clear, so the
// picture shows there from the start, and kept clear as the wipe sets alpha there, so it uncovers only the logo's region.
// Inside that region the pixels that don't differ take the picture's own colours, so its edge doesn't show, and those
// that do, the scenery the logo will cover, the picture the title waited on (0x3F) as it showed them, kept as the game
// let it go: the patch's painting of them is softer, so the ship's flag by the logo blurred as the patch came.
//
// The title's pictures and the patch are drawn unfiltered (nearest), as the patch was before it was drawn at a high
// resolution: the game filters its pictures bilinearly, which at the console's 320x240 hardly shows, but stretched to a
// window's size it smooths the whole scene, and at the patch's edge it blends in what lies past it (a dotted line).

#include "patches.h"

#define PATCH_X 28
#define PATCH_Y 29
#define PATCH_WIDTH 262
#define PATCH_HEIGHT 82
// A pixel differs from the picture's where one of its colours is this far from it (of 255): the patch's painting
// is within it but at the cloud's faintest edge.
#define DIFFERS 24

#define CUT_DIFFERS 1
#define CUT_NEAR 2
#define CUT_LOGO 4
#define CUT_OUTSIDE 8

s32 board_back_pixel(f32 x, f32 y, u16* pixel);

// The overlay's own: the patch and its size.
#define PATCH (*(u8**)0x801110E0)
#define PATCH_W (*(s32*)0x80111D64)
#define PATCH_H (*(s32*)0x80111D68)

// The picture the title waits for its logo on, without it.
#define WAIT_PICTURE 0x3F
// And the one with it.
#define TITLE_PICTURE 0x3E

static u8 cut[PATCH_HEIGHT][PATCH_WIDTH];
// The patch the cut is for, NULL until it is made.
static u8* cut_patch;
// The wait's picture under the patch, as it was shown, kept as it goes: what the logo's region shows until it is
// uncovered. 1 once taken.
static u16 wait[PATCH_HEIGHT][PATCH_WIDTH];
static s32 wait_taken;
// The picture last loaded (func_80050B20_51720's), -1 before one is.
static s32 picture = -1;

// From us.toml's hook as func_80050B20_51720 loads a picture.
void title_picture_loading(s32 number) {
    picture = number;
}

// patches/background.c's: 1 while the picture is the title's, with its logo (0x3E) or without (the wait's).
s32 title_picture_crisp(void) {
    return (picture == TITLE_PICTURE) || (picture == WAIT_PICTURE);
}

// From us.toml's hook as func_80050E1C_51A1C lets the picture go: the wait's, under the patch, kept if it is that one.
void title_picture_leaving(void) {
    s32 x, y;

    if ((picture != WAIT_PICTURE) || wait_taken) {
        return;
    }
    for (y = 0; y < PATCH_HEIGHT; y++) {
        for (x = 0; x < PATCH_WIDTH; x++) {
            if (!board_back_pixel(PATCH_X + x + 0.5f, PATCH_Y + y + 0.5f, &wait[y][x])) {
                return;
            }
        }
    }
    wait_taken = 1;
}

static void set_rgb(u8* rgba, u16 pixel) {
    s32 c, value;

    for (c = 0; c < 3; c++) {
        value = (pixel >> (11 - c * 5)) & 0x1F;
        rgba[c] = (value << 3) | (value >> 2);
    }
}

static s32 cut_ready(void) {
    return (cut_patch != NULL) && (cut_patch == PATCH);
}

// One sweep each way: a pixel with `through` and without `mark` is marked where a neighbour is. 1 if any was.
static s32 spread(u8 through, u8 mark) {
    s32 changed = 0;
    s32 pass, n, x, y;

    for (pass = 0; pass < 2; pass++) {
        for (n = 0; n < PATCH_WIDTH * PATCH_HEIGHT; n++) {
            s32 at = (pass == 0) ? n : (PATCH_WIDTH * PATCH_HEIGHT - 1 - n);
            y = at / PATCH_WIDTH;
            x = at % PATCH_WIDTH;
            if (((cut[y][x] & through) == 0) || (cut[y][x] & mark)) {
                continue;
            }
            if (((x > 0) && (cut[y][x - 1] & mark)) || ((x < PATCH_WIDTH - 1) && (cut[y][x + 1] & mark)) ||
                ((y > 0) && (cut[y - 1][x] & mark)) || ((y < PATCH_HEIGHT - 1) && (cut[y + 1][x] & mark))) {
                cut[y][x] |= mark;
                changed = 1;
            }
        }
    }
    return changed;
}

static s32 differs(u8* rgba, u16 pixel) {
    s32 c, picture, d;

    for (c = 0; c < 3; c++) {
        picture = (pixel >> (11 - c * 5)) & 0x1F;
        picture = (picture << 3) | (picture >> 2);
        d = rgba[c] - picture;
        if ((d > DIFFERS) || (d < -DIFFERS)) {
            return 1;
        }
    }
    return 0;
}

// From us.toml's hooks as func_80104778_3D6C98_TitleScreenAndIntro draws the patch and as the wipe
// (func_8010D684_3DFBA4_TitleScreenAndIntro) has set its alpha: the cut made, once the picture's tiles are in, and the
// scenery's pixels kept clear.
void title_patch_cut(void) {
    u8* patch = PATCH;
    s32 x, y;
    u16 pixel;

    if ((patch == NULL) || (PATCH_W != PATCH_WIDTH) || (PATCH_H != PATCH_HEIGHT)) {
        return;
    }
    if (!cut_ready()) {
        for (y = 0; y < PATCH_HEIGHT; y++) {
            for (x = 0; x < PATCH_WIDTH; x++) {
                if (!board_back_pixel(PATCH_X + x + 0.5f, PATCH_Y + y + 0.5f, &pixel)) {
                    return;
                }
                cut[y][x] = differs(&patch[(y * PATCH_WIDTH + x) * 4], pixel) ? (CUT_DIFFERS | CUT_NEAR) : 0;
            }
        }
        // A pixel wider.
        for (y = 0; y < PATCH_HEIGHT; y++) {
            for (x = 0; x < PATCH_WIDTH; x++) {
                if (((x > 0) && (cut[y][x - 1] & CUT_DIFFERS)) ||
                    ((x < PATCH_WIDTH - 1) && (cut[y][x + 1] & CUT_DIFFERS)) ||
                    ((y > 0) && (cut[y - 1][x] & CUT_DIFFERS)) ||
                    ((y < PATCH_HEIGHT - 1) && (cut[y + 1][x] & CUT_DIFFERS))) {
                    cut[y][x] |= CUT_NEAR;
                }
            }
        }
        // The region connected to the middle row's.
        for (x = 0; x < PATCH_WIDTH; x++) {
            if (cut[PATCH_HEIGHT / 2][x] & CUT_NEAR) {
                cut[PATCH_HEIGHT / 2][x] |= CUT_LOGO;
            }
        }
        while (spread(CUT_NEAR, CUT_LOGO)) {
        }
        // And its holes: outside is what the patch's edges reach without crossing it.
        for (y = 0; y < PATCH_HEIGHT; y++) {
            for (x = 0; x < PATCH_WIDTH; x++) {
                if (!(cut[y][x] & CUT_LOGO)) {
                    cut[y][x] |= CUT_NEAR;
                    if ((x == 0) || (y == 0) || (x == PATCH_WIDTH - 1) || (y == PATCH_HEIGHT - 1)) {
                        cut[y][x] |= CUT_OUTSIDE;
                    }
                } else {
                    cut[y][x] &= ~CUT_NEAR;
                }
            }
        }
        while (spread(CUT_NEAR, CUT_OUTSIDE)) {
        }
        // The colours. Where the logo is, the wait's picture as it was shown, so the scenery the logo will cover stays
        // as sharp as it was until the logo uncovers; the patch's own painting of it, softer, only where the wait's
        // wasn't kept. Everywhere else the picture's own, the clear pixels too, as a high resolution's filtering
        // blends them into their neighbours: else the region's edge shows over the sky, and the patch's clear pixels'
        // colours (magenta, some) bleed in.
        for (y = 0; y < PATCH_HEIGHT; y++) {
            for (x = 0; x < PATCH_WIDTH; x++) {
                u8* rgba = &patch[(y * PATCH_WIDTH + x) * 4];
                if ((cut[y][x] & CUT_DIFFERS) && !(cut[y][x] & CUT_OUTSIDE)) {
                    if (wait_taken) {
                        set_rgb(rgba, wait[y][x]);
                    }
                } else if (board_back_pixel(PATCH_X + x + 0.5f, PATCH_Y + y + 0.5f, &pixel)) {
                    set_rgb(rgba, pixel);
                }
            }
        }
        cut_patch = patch;
    }
    for (y = 0; y < PATCH_HEIGHT; y++) {
        for (x = 0; x < PATCH_WIDTH; x++) {
            if (cut[y][x] & CUT_OUTSIDE) {
                patch[(y * PATCH_WIDTH + x) * 4 + 3] = 0;
            }
        }
    }
}

// From us.toml's hook as func_80105234_3D7754_TitleScreenAndIntro frees the patch: the next one, wherever it is, is cut
// anew.
void title_patch_forget(void) {
    cut_patch = NULL;
    wait_taken = 0;
}

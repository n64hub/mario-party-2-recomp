// The boards' duels (duel_sides_pieces.inc's) to a wide window's sides. A duel's picture is a map of the screen's size,
// 320x240, with the two duelists, the referee Goomba and the props in 3D on it, so a wide window had black beside it,
// and zoomed to the window's width it lost the top and bottom of the scene (mario-party-trinity-recomp#1026). Here the
// picture stays at the game's own size and place, and what it shows at its sides goes on past them, put together from
// pieces of the picture itself (duel_sides_paint.c): the sky, the horizon and the ground, or the room's next wall.
//
// background.c draws the map 320 pixels in on one three times as wide (duel_sides_shift), so that the engine's
// board_back.c takes the picture as a wide one. As each of the map's tiles is drawn it is copied here in the colours it
// is drawn in (duel_sides_tile: Background Colors' full ones, or the game's 16-bit ones), and once all are in, the sides
// are painted beside it, again only when a tile changed. They are drawn in the map's own list and scroll
// (duel_sides_draw), so they shake, fade and cut with it. None of it is the game's state: online, each window has as
// much of the sides as it shows.

#include "duel_sides.h"
#include "../lib/mario-party-engine/patches/board_back.h"

#define TILE_WIDTH 64
#define TILE_HEIGHT 48
#define MAP_COLUMNS (DUEL_MAP_W / TILE_WIDTH)
#define MAP_ROWS (DUEL_MAP_H / TILE_HEIGHT)
// The engine's picture of a tile in full colours: texels a line.
#define COLOR_LINE 68
// TMEM holds 15 lines of 65 texels of 32 bits: a tile is drawn in parts of 12 rows, each with the row past it.
#define PART_ROWS 12
#define PART_LINE_WORDS (((TILE_WIDTH + 1) * 2 + 7) >> 3)
// How far the map's shake moves it, and some more.
#define SHAKE 16

// How wide the window is, its width over its height (lib/mario-party-engine's src/aspect_ratio.cpp).
f32 mp_aspect_ratio(void);
s32 widescreen_current_overlay(void);

static u32 canvas[DUEL_MAP_H][DUEL_CANVAS_W] __attribute__((aligned(16)));
// What each of the map's tiles was painted from, 0 for not yet.
static u32 tile_keys[MAP_ROWS][MAP_COLUMNS];
static s32 canvas_overlay = -1;
static s32 changed;
// How far out the sides are painted.
static s32 painted;

// How many tiles' width of each side the window shows.
static s32 side_tiles(void) {
    f32 side = 120.0f * mp_aspect_ratio() - 160.0f;
    s32 tiles;

    if (side < 0.5f) {
        return 0;
    }
    tiles = ((s32)side + SHAKE + TILE_WIDTH) / TILE_WIDTH;
    return (tiles > DUEL_SIDE / TILE_WIDTH) ? (DUEL_SIDE / TILE_WIDTH) : tiles;
}

s32 duel_sides_shift(s32 map_width) {
    return ((map_width == DUEL_MAP_W) && (side_tiles() > 0) && duel_sides_overlay(widescreen_current_overlay()))
               ? DUEL_SIDE : 0;
}

// 5 bits of a 16-bit pixel as 8.
static u32 wide5(u32 value) {
    value &= 0x1F;
    return (value << 3) | (value >> 2);
}

void duel_sides_tile(s32 column, s32 row, const u16* pixels, const u32* picture) {
    const u32* words = (const u32*)pixels;
    u32 key = (picture != NULL) ? 2 : 1;
    s32 overlay = widescreen_current_overlay();
    s32 x, y;

    if ((pixels == NULL) || (column < 0) || (column >= MAP_COLUMNS) || (row < 0) || (row >= MAP_ROWS)) {
        return;
    }
    if (canvas_overlay != overlay) {
        canvas_overlay = overlay;
        for (y = 0; y < MAP_ROWS; y++) {
            for (x = 0; x < MAP_COLUMNS; x++) {
                tile_keys[y][x] = 0;
            }
        }
    }
    for (x = 0; x < TILE_WIDTH * TILE_HEIGHT / 2; x++) {
        key = (key ^ words[x]) * 0x9E3779B1u;
        key ^= key >> 15;
    }
    key |= 1;
    if (tile_keys[row][column] == key) {
        return;
    }
    tile_keys[row][column] = key;
    changed = TRUE;
    for (y = 0; y < TILE_HEIGHT; y++) {
        u32* to = &canvas[row * TILE_HEIGHT + y][DUEL_SIDE + column * TILE_WIDTH];

        for (x = 0; x < TILE_WIDTH; x++) {
            if (picture != NULL) {
                to[x] = picture[y * COLOR_LINE + x] | 0xFF;
            } else {
                u32 pixel = pixels[y * TILE_WIDTH + x];
                to[x] = (wide5(pixel >> 11) << 24) | (wide5(pixel >> 6) << 16) | (wide5(pixel >> 1) << 8) | 0xFF;
            }
        }
    }
}

// The canvas from (x, top), the map's places, `width` columns and the one past them and `rows` rows past the first, drawn
// at row `at` of the map over `height` rows: where that is more than were loaded, the last of them goes on.
static void draw_part(Gfx** gfx, s32 x, s32 width, s32 top, s32 rows, s32 at, s32 height) {
    s32 from = DUEL_SIDE + x;
    s32 last = (from + width < DUEL_CANVAS_W) ? width : (width - 1);

    gDPPipeSync((*gfx)++);
    gDPSetTile((*gfx)++, G_IM_FMT_RGBA, G_IM_SIZ_32b, PART_LINE_WORDS, 0, G_TX_LOADTILE, 0, G_TX_NOMIRROR | G_TX_CLAMP,
               G_TX_NOMASK, G_TX_NOLOD, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOLOD);
    gDPLoadSync((*gfx)++);
    gDPLoadTile((*gfx)++, G_TX_LOADTILE, from << G_TEXTURE_IMAGE_FRAC, top << G_TEXTURE_IMAGE_FRAC,
                (from + last) << G_TEXTURE_IMAGE_FRAC, (top + rows) << G_TEXTURE_IMAGE_FRAC);
    gDPPipeSync((*gfx)++);
    gDPSetTile((*gfx)++, G_IM_FMT_RGBA, G_IM_SIZ_32b, PART_LINE_WORDS, 0, G_TX_RENDERTILE, 0,
               G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK,
               G_TX_NOLOD);
    gDPSetTileSize((*gfx)++, G_TX_RENDERTILE, 0, 0, last << G_TEXTURE_IMAGE_FRAC, rows << G_TEXTURE_IMAGE_FRAC);
    board_back_quad(gfx, DUEL_SIDE + x, at, width, height, 0, 0);
}

static void draw_columns(Gfx** gfx, s32 x, s32 width) {
    s32 top;

    for (top = 0; top < DUEL_MAP_H; top += PART_ROWS) {
        draw_part(gfx, x, width, top, (top + PART_ROWS < DUEL_MAP_H) ? PART_ROWS : (PART_ROWS - 1), top, PART_ROWS);
    }
}

// The picture's first row above it and its last below: its shake (Psychic Safari's, as the relics drop) moves it a few
// rows down or up, which a television's edges hid.
static void draw_ends(Gfx** gfx, s32 tiles) {
    s32 i;

    for (i = -tiles; i < MAP_COLUMNS + tiles; i++) {
        draw_part(gfx, i * TILE_WIDTH, TILE_WIDTH, 0, 0, -SHAKE, SHAKE);
        draw_part(gfx, i * TILE_WIDTH, TILE_WIDTH, DUEL_MAP_H - 1, 0, DUEL_MAP_H, SHAKE);
    }
}

void duel_sides_draw(Gfx** gfx, s32 see_through) {
    s32 tiles = side_tiles();
    s32 x, y, i;
    // The map's last column has nothing to its right to be filtered with and is as wide as a whole pixel: drawn over
    // with the one past it, it goes over into the side as every other does. Not where it is see-through: over itself it
    // would stand out.
    s32 over = see_through ? 0 : 1;
    // Only as far out as the window shows, and the column past it (draw_columns): a wide side takes several times as long.
    s32 reach = (tiles * TILE_WIDTH + 1 < DUEL_SIDE) ? (tiles * TILE_WIDTH + 1) : DUEL_SIDE;

    for (y = 0; y < MAP_ROWS; y++) {
        for (x = 0; x < MAP_COLUMNS; x++) {
            if (tile_keys[y][x] == 0) {
                return;
            }
        }
    }
    if (changed || (painted < reach)) {
        changed = FALSE;
        painted = reach;
        duel_sides_paint(canvas_overlay, canvas, reach);
    }
    gDPSetTextureImage((*gfx)++, G_IM_FMT_RGBA, G_IM_SIZ_32b, DUEL_CANVAS_W, canvas);
    for (i = 0; i < tiles; i++) {
        draw_columns(gfx, -(i + 1) * TILE_WIDTH, TILE_WIDTH);
        draw_columns(gfx, DUEL_MAP_W - over + i * TILE_WIDTH, TILE_WIDTH);
    }
    draw_ends(gfx, tiles);
}

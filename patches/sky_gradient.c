#include "patches.h"

// Platform Peril's sky without its steps (n64hub/mario-party-trinity-recomp#1148; Mario Party 1's is
// mario-party-recomp's patches/sky_gradient.c). The sky is a sprite behind the 3D, a 160 x 120 picture (CI8, a palette
// of 29 RGBA16 colours) drawn at twice its size: nothing but a blue that lightens downward to the 92nd row and stays
// there. Its colours are a step of red, green or blue apart (of 32, 5 bits), each in a band of a few rows, and the rows
// where two bands meet have texels of both, mixed. The TV's blur hid that; at 4K a texel is 18 pixels, and each meeting
// is a ragged line across the sky, one band tinted to violet and the next to green.
//
// Where Background Colors is Full Color (lib/mario-party-engine's src/background_colors.cpp), the sprite is drawn from
// a copy with all 8 bits of each colour (RGBA32, in the patches' memory): each row one colour, the average of the
// picture's rows around it, the nearer the more (SKY_REACH rows either way). Every row is then within half a step of
// the average of the game's own there, and at most 1 of 255 from the next. At Original it is the game's own.
//
// Every column is the same, so the copy is SKY_COLUMNS wide and the sprite's x scale that much larger; and it has two
// rows for each of the picture's, its y scale half, so that a row is a pixel of the game's. 4 x 240 texels of 32 bits
// fit the texture memory at once, and SprDisp, which draws a sprite of any format, draws it as one rectangle where the
// game's own is several, one a load. It is given the copy by the sprite's own words, from its start to its end
// (us.toml's hooks on it), after the HUD's code has read the picture's size there, and they are put back before
// anything else reads them. A sprite that isn't such a picture is drawn as it is.
#define PLATFORM_PERIL 0x28

#define SKY_WIDTH 160
#define SKY_HEIGHT 120
#define SKY_COLUMNS 4
#define SKY_WIDER (SKY_WIDTH / SKY_COLUMNS)
#define SKY_ROWS (SKY_HEIGHT * 2)
#define SKY_REACH 8

// The furthest apart two texels of a row, or two rows' averages, may be in a channel (of 255): two steps of 5 bits.
#define SKY_STEPS 17

// A sprite's words: its picture's data, the frame (an s16), its x and y scales (floats).
#define SPRITE_DATA 0x84
#define SPRITE_FRAME 0x90
#define SPRITE_SCALE_X 0x18
#define SPRITE_SCALE_Y 0x1C
// And not 0 for one with a palette of its own in place of its picture's.
#define SPRITE_OWN_PALETTE 0x98

// The picture's data: the frames, the palette, the bits a texel.
#define DATA_WORDS 8
#define DATA_FRAMES 0
#define DATA_PALETTE 3
#define DATA_BITS 0x18

typedef struct SpriteFrame {
    void* texels;
    u16 width;
    u16 height;
    u16 centre_x;
    u16 centre_y;
} SpriteFrame;

s32 recomp_background_colors_full(void);
s32 widescreen_current_overlay(void);

static u32 sky_texture[SKY_ROWS * SKY_COLUMNS] __attribute__((aligned(64)));
// The picture sky_texture was made from, NULL for none, and whether it is one to blend.
static u8* sky_texels = NULL;
static u16* sky_palette = NULL;
static s32 sky_blends = FALSE;
// Each row's colour, all its texels' added up.
static s32 sky_sums[SKY_HEIGHT][3];

static u32 sky_data[DATA_WORDS] __attribute__((aligned(8)));
static SpriteFrame sky_frame;

// The sprite drawn from the copy, NULL for none, and its own words.
static u8* sky_sprite = NULL;
static u32* sky_sprite_data;
static f32 sky_sprite_scale_x;
static f32 sky_sprite_scale_y;

// As an overlay loads (OvlLoad): its pictures may be where the last one's were.
void sky_gradient_overlay(void) {
    sky_texels = NULL;
    sky_sprite = NULL;
}

// A channel of an RGBA16 colour (0 red, 1 green, 2 blue), of 255.
static s32 sky_channel(u16 colour, s32 channel) {
    s32 c = (colour >> (11 - channel * 5)) & 0x1F;

    return (c << 3) | (c >> 2);
}

// Makes sky_texture from the picture. FALSE for one that isn't a colour changing evenly downward: a texel that's
// see-through, or a row's texels or two rows further apart than SKY_STEPS.
static s32 sky_make(const u8* texels, const u16* palette) {
    s32 row;
    s32 channel;
    s32 i;

    for (row = 0; row < SKY_HEIGHT; row++) {
        const u8* line = texels + row * SKY_WIDTH;

        for (channel = 0; channel < 3; channel++) {
            s32 least = 255;
            s32 most = 0;
            s32 sum = 0;

            for (i = 0; i < SKY_WIDTH; i++) {
                u16 colour = palette[line[i]];
                s32 value = sky_channel(colour, channel);

                if (!(colour & 1)) {
                    return FALSE;
                }
                least = (value < least) ? value : least;
                most = (value > most) ? value : most;
                sum += value;
            }
            if (most - least > SKY_STEPS) {
                return FALSE;
            }
            if (row != 0) {
                s32 step = sum - sky_sums[row - 1][channel];

                if ((step > SKY_STEPS * SKY_WIDTH) || (step < -SKY_STEPS * SKY_WIDTH)) {
                    return FALSE;
                }
            }
            sky_sums[row][channel] = sum;
        }
    }

    for (row = 0; row < SKY_ROWS; row++) {
        // The row's middle among the picture's rows, in quarters of one.
        s32 middle = 2 * row - 1;
        u32 colour = 0;

        for (channel = 0; channel < 3; channel++) {
            s32 value = 0;
            s32 weights = 0;

            for (i = row / 2 - SKY_REACH - 1; i <= row / 2 + SKY_REACH + 1; i++) {
                s32 away = (4 * i > middle) ? 4 * i - middle : middle - 4 * i;
                s32 weight = 4 * SKY_REACH - away;
                // Past the picture's ends, its end rows.
                s32 from = (i < 0) ? 0 : ((i >= SKY_HEIGHT) ? SKY_HEIGHT - 1 : i);

                if (weight > 0) {
                    value += weight * sky_sums[from][channel];
                    weights += weight * SKY_WIDTH;
                }
            }
            colour = (colour << 8) | (u32)((value + weights / 2) / weights);
        }
        for (i = 0; i < SKY_COLUMNS; i++) {
            sky_texture[row * SKY_COLUMNS + i] = (colour << 8) | 0xFF;
        }
    }
    return TRUE;
}

// SprDisp(gfx, sprite)'s start.
void sky_gradient_sprite(u8* sprite) {
    u32* data;
    SpriteFrame* frame;
    s32 index;
    s32 i;

    sky_sprite = NULL;
    if (widescreen_current_overlay() != PLATFORM_PERIL) {
        return;
    }
    data = *(u32**)(sprite + SPRITE_DATA);
    if ((data == NULL) || (*(u16*)((u8*)data + DATA_BITS) != 8) || (*(u32*)(sprite + SPRITE_OWN_PALETTE) != 0)) {
        return;
    }
    index = *(s16*)(sprite + SPRITE_FRAME);
    frame = (SpriteFrame*)data[DATA_FRAMES] + index;
    if ((frame->width != SKY_WIDTH) || (frame->height != SKY_HEIGHT) || ((frame->centre_x % SKY_WIDER) != 0) ||
        !recomp_background_colors_full()) {
        return;
    }
    if ((sky_texels != frame->texels) || (sky_palette != (u16*)data[DATA_PALETTE])) {
        sky_texels = frame->texels;
        sky_palette = (u16*)data[DATA_PALETTE];
        sky_blends = sky_make(sky_texels, sky_palette);
    }
    if (!sky_blends) {
        return;
    }

    sky_frame.texels = sky_texture;
    sky_frame.width = SKY_COLUMNS;
    sky_frame.height = SKY_ROWS;
    sky_frame.centre_x = frame->centre_x / SKY_WIDER;
    sky_frame.centre_y = frame->centre_y * 2;
    for (i = 0; i < DATA_WORDS; i++) {
        sky_data[i] = data[i];
    }
    sky_data[DATA_FRAMES] = (u32)(&sky_frame - index);
    *(u16*)((u8*)sky_data + DATA_BITS) = 32;

    sky_sprite = sprite;
    sky_sprite_data = data;
    sky_sprite_scale_x = *(f32*)(sprite + SPRITE_SCALE_X);
    sky_sprite_scale_y = *(f32*)(sprite + SPRITE_SCALE_Y);
    *(u32**)(sprite + SPRITE_DATA) = sky_data;
    *(f32*)(sprite + SPRITE_SCALE_X) = sky_sprite_scale_x * SKY_WIDER;
    *(f32*)(sprite + SPRITE_SCALE_Y) = sky_sprite_scale_y / 2;
}

// Its end, every way out of it.
void sky_gradient_sprite_drawn(void) {
    if (sky_sprite != NULL) {
        *(u32**)(sky_sprite + SPRITE_DATA) = sky_sprite_data;
        *(f32*)(sky_sprite + SPRITE_SCALE_X) = sky_sprite_scale_x;
        *(f32*)(sky_sprite + SPRITE_SCALE_Y) = sky_sprite_scale_y;
        sky_sprite = NULL;
    }
}

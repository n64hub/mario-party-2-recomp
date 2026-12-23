#include "patches.h"
#include "../lib/mario-party-engine/patches/room_page.h"
#include "engine_names.h"
#include "online_art.h"

// Online in Mario Land (overlay 0x5B), Mario Party 2's own mode menu, where Toad's sign has the boards, Mini-Game Land,
// Option Lab and Rules Land on it: a cloud of its own hangs at the sign's right, and choosing it shows online play's
// pages (a room's code, its players, ready, its settings) in the game's own message windows. What the pages say and what
// a press does is the engine's (lib/mario-party-engine/patches/room_page.h), the same as in the recomp's own menu. All of
// it is there only while mp_room_on says so: with online play off, or in a match, the sign is the game's.
//
// The sign's spots are 0 to 9 in the game's tables, which end there, so Online is a spot 10 that no table is read with:
// - func_80109374, func_8010933C and func_8010938C, which tell the hand's process where to point, give it a table with
//   Online in it, and func_80103B54, which picks the spot the stick points at, knows it.
// - us.toml's hooks give Toad's box its words (online_words) and his thought its picture (online_thought), hang the cloud
//   with the sign and take it down with it (online_sign_make, _at, _end), and where Mario Land's loop does nothing for a
//   spot it doesn't know, once the sign has left, show the pages (online_pages). After them it brings the sign back, as
//   it does when a menu it opened is left.
//
// The pictures are our own (tools/online_art.py). The statics here are this PC's own: there is no match while they are
// used, so they are not PATCH_STATE.

#define ONLINE_SPOT 10
#define SPOTS 11
#define GAME_SPOTS 10

#define SPOT_AT ((Spot*)0x80114878)             // where each spot is on the screen, as the sign hangs still
#define HAND_SPOTS (*(Spot**)0x80113A14)        // the table the hand reads
#define HAND_X (*(s16*)0x80113A1C)
#define HAND_Y (*(s16*)0x80113A1E)
#define HAND_SPOT (*(s16*)0x80113A22)
#define CURSOR (*(s16*)0x801148A4)
#define PORT (*(s16*)0x80114862)                // player 1's controller
#define BOWSER_LAND (*(s16*)0x80114740)         // Bowser Land is open...
#define BOWSER_LAND_SEEN (*(s16*)0x80114870)    // ...and 0 on the visit that says so, when only it can be chosen

typedef struct {
    s16 x;
    s16 y;
} Spot;

extern u16 D_8010163C_10223C[4]; // buttons just pressed
extern u16 D_800FD410_FE010[4];  // pressed again by auto-repeat
extern s8 D_800F870C_F930C[4];   // stick x
extern s8 D_800FDC94_FE894[4];   // stick y
extern u8 D_800CD888_CE488[256]; // the message font's widths

void* DataRead(s32 id);
s32 SprAnimRead(void* file);
void SprAnimKill(s32 anim);
void HuMemMemoryFreePerm(void* data);
f32 func_800B1830_B2430(f32 x);       // square root
f32 func_800B83C0_B8FC0(f32 degrees); // sine
void func_8007959C_7A19C(s32 sound);

// The game's screen sprites.
s32 func_8001AAAC_1B6AC(s16 anim, s32 bank, s32 attribute);
void espPosSet(u16 sprite, s16 x, s16 y);
void espDispOn(u16 sprite);
void espDispOff(u16 sprite);
void func_8001A6BC_1B2BC(u16 sprite, u16 alpha);
void func_8001A788_1B388(u16 sprite, u16 priority);
void func_8001A91C_1B51C(u16 sprite, f32 x, f32 y); // scale
void func_8001A96C_1B56C(u16 sprite, u8 r, u8 g, u8 b);
void func_8001AC44_1B844(u16 sprite); // kill

void func_80082488_83088(s16 group, s16 member, u16 alpha);

// The game's message windows.
s16 func_800888A8_894A8(s16 x, s16 y, s16 w, s16 h, s32 unused, u16 flags);
void func_80089A7C_8A67C(s16 window, s16 priority);
void func_80089CAC_8A8AC(s16 window, s32 colour, s32 r, s32 g, u8 b);
u8* func_8008B3BC_8BFBC(s16 window);                                     // its text's picture, 4 bits a texel
void func_8008AD94_8B994(s16 window, s32 c, s32 colour, s16 x, s32 y);   // draws one character
void func_8008B62C_8C22C(s16 window);                                    // readies that picture for a frame's drawing
void func_8008CCA8_8D8A8(s16 window);                                    // closes it

// ---- our pictures ----

#define PICTURE_W 64
#define PICTURE_H 48

// The game's sprite file, with one 16-bit picture in it (SprAnimRead copies what it reads).
typedef struct {
    u32 pictures;
    u32 sequences;
    u32 texels;
    u32 palette;
    u16 picture_count;
    u16 sequence_count;
    u16 w;
    u16 h;
    u16 bits;
    u8 colours;
    u8 pad;
    struct {
        u32 unused;
        u16 w;
        u16 h;
        s16 middle_x;
        s16 middle_y;
    } picture;
} SpriteFile;

static s16 picture_read(const u16* texels) {
    static SpriteFile file;
    file.pictures = (u32)&file.picture - (u32)&file;
    file.sequences = file.palette = file.pictures;
    file.texels = (u32)texels - (u32)&file;
    file.picture_count = 1;
    file.sequence_count = 0;
    file.w = file.picture.w = PICTURE_W;
    file.h = file.picture.h = PICTURE_H;
    file.bits = 16;
    file.colours = 0;
    file.picture.middle_x = PICTURE_W / 2;
    file.picture.middle_y = PICTURE_H / 2;
    return SprAnimRead(&file);
}

// Toad's thought takes a file number, so Online's is one no file has.
#define THOUGHT_FILE 0x7FFF0001

RECOMP_PATCH s16 func_8001A2F8_1AEF8(s32 id) {
    void* file;
    s16 anim;

    if (id == THOUGHT_FILE) {
        return picture_read(online_thought_texels);
    }
    file = DataRead(id);
    anim = SprAnimRead(file);
    HuMemMemoryFreePerm(file);
    return anim;
}

// Where the hook reads the number from, in place of the game's table.
const s32* online_thought(void) {
    static const s32 file = THOUGHT_FILE;
    return &file;
}

// Toad's words, in the game's codes: 0x0B a new page, 0x05 green, 0x19 back to blue, 0x82 a comma, 0x85 a full stop.
const char* online_words(void) {
    return "\x0B\x05Online\x19\nPlay with friends on other\ncomputers\x82 over the internet\x85";
}

// ---- the sign ----

// The cloud, from where the sign's model is (its spots are 60 lower, less the 80 their table is off by).
#define CLOUD_X 94
#define CLOUD_Y 50
// The globe on it, from its middle.
#define GLOBE_Y 1
// The sign as it hangs still.
#define SIGN_X 193
#define SIGN_Y 38

static Spot spots[SPOTS];
static s32 cloud_up;
static s16 cloud_anim;
static s16 globe_anim;
static u16 cloud;
static u16 globe;
static s32 globe_lit;
static f32 pulse;
static s32 colour_at;

// The game's own spots, which the sign's process works out as it comes to rest, and Online's.
static void spots_take(void) {
    s32 i;

    for (i = 0; i < GAME_SPOTS; i++) {
        spots[i] = SPOT_AT[i];
    }
    spots[ONLINE_SPOT].x = SIGN_X + CLOUD_X;
    spots[ONLINE_SPOT].y = SIGN_Y + CLOUD_Y + GLOBE_Y;
}

RECOMP_PATCH void func_80109374_386024_name_5B(Spot* table) {
    if (table == SPOT_AT && mp_room_on()) {
        spots_take();
        table = spots;
    }
    HAND_SPOTS = table;
}

RECOMP_PATCH void func_8010933C_385FEC_name_5B(s16 spot) {
    Spot* at;

    if (HAND_SPOTS == spots) {
        spots_take();
    }
    at = &HAND_SPOTS[spot];
    HAND_X = at->x;
    HAND_Y = at->y;
    HAND_SPOT = spot;
}

RECOMP_PATCH void func_8010938C_38603C_name_5B(s16 spot) {
    if (HAND_SPOTS == spots) {
        spots_take();
    }
    HAND_SPOT = spot;
}

// The spot nearest the cursor's that lies the way the stick points, or -1. The game's, with Online.
RECOMP_PATCH s16 func_80103B54_380804_name_5B(s16 stick_x, s16 stick_y) {
    Spot to[SPOTS];
    f32 far[SPOTS];
    f32 x;
    f32 y;
    f32 length;
    f32 nearest;
    s32 count = mp_room_on() ? SPOTS : GAME_SPOTS;
    s32 found;
    s32 i;
    Spot at;

    spots_take();
    at = spots[CURSOR];
    for (i = 0; i < count; i++) {
        to[i].x = at.x - spots[i].x;
        to[i].y = at.y - spots[i].y;
        far[i] = i == CURSOR ? -1.0f : func_800B1830_B2430((f32)(to[i].x * to[i].x) + (f32)(to[i].y * to[i].y));
    }
    if (_CheckFlag(0x40) == 0) {
        far[9] = -1.0f;
    }
    if (BOWSER_LAND == 0) {
        far[5] = -1.0f;
    } else if (BOWSER_LAND_SEEN == 0) {
        for (i = 0; i < count; i++) {
            if (i < 5 || i == 8 || i == ONLINE_SPOT) {
                far[i] = -1.0f;
            }
        }
    }

    length = func_800B1830_B2430((f32)(stick_x * stick_x + stick_y * stick_y));
    x = stick_x / length;
    y = stick_y / length;
    nearest = 100000.0f;
    found = -1;
    for (i = 0; i < count; i++) {
        f32 off_x;
        f32 off_y;

        if (far[i] < 0.0f) {
            continue;
        }
        off_x = x - to[i].x / far[i];
        off_y = y - to[i].y / far[i];
        if (func_800B1830_B2430(off_x * off_x + off_y * off_y) > 0.5f) {
            continue;
        }
        if (far[i] < nearest) {
            nearest = far[i];
            found = i;
        }
    }
    return found;
}

// As the sign's process makes its other clouds.
void online_sign_make(void) {
    cloud_up = 0;
    if (!mp_room_on()) {
        return;
    }
    cloud_anim = picture_read(online_cloud_texels);
    globe_anim = picture_read(online_globe_texels);
    cloud = func_8001AAAC_1B6AC(cloud_anim, 0, 0);
    globe = func_8001AAAC_1B6AC(globe_anim, 0, 1);
    func_8001A788_1B388(cloud, 0x4E1F); // over the sign (0x4E20), under what lights its symbols
    func_8001A788_1B388(globe, 0x4A38);
    espPosSet(cloud, -200, -200);
    espDispOff(globe);
    globe_lit = 0;
    cloud_up = 1;
}

// As the process moves the sign, each frame it hangs there; `sign` is where the model is on the screen.
void online_sign_at(Vec* sign) {
    // the colours the game's own symbols go through under the hand
    static const u8 colours[][3] = {
        { 0, 255, 0 }, { 255, 0, 128 }, { 0, 255, 255 }, { 255, 255, 0 }, { 0, 0, 255 }, { 0, 255, 0 },
    };
    s16 x;
    s16 y;
    s32 from;
    s32 part;
    s32 c[3];
    s32 i;
    f32 size;

    if (!cloud_up) {
        return;
    }
    x = (s16)(s32)sign->x + CLOUD_X;
    y = (s16)(s32)sign->y + CLOUD_Y;
    espPosSet(cloud, x, y);
    espPosSet(globe, x, y);
    if (CURSOR != ONLINE_SPOT) {
        if (globe_lit) {
            espDispOff(globe);
            globe_lit = 0;
        }
        return;
    }
    if (!globe_lit) {
        espDispOn(globe);
        globe_lit = 1;
        pulse = 0.0f;
        colour_at = 0;
    }
    size = 1.0f + 0.2f * func_800B83C0_B8FC0(pulse);
    func_8001A91C_1B51C(globe, size, size);
    func_8001A6BC_1B2BC(globe, (u16)(s32)(255.0f * func_800B83C0_B8FC0(pulse * 2.0f)));
    from = colour_at / 20;
    part = colour_at % 20;
    for (i = 0; i < 3; i++) {
        c[i] = (colours[from][i] * (20 - part) + colours[from + 1][i] * part) / 20;
    }
    func_8001A96C_1B56C(globe, c[0], c[1], c[2]);
    colour_at = (colour_at + 1) % 100;
    pulse = pulse >= 90.0f ? 0.0f : pulse + 5.0f;
}

// As the process takes the sign's clouds down.
void online_sign_end(void) {
    if (!cloud_up) {
        return;
    }
    cloud_up = 0;
    func_8001AC44_1B844(cloud);
    func_8001AC44_1B844(globe);
    SprAnimKill(cloud_anim);
    SprAnimKill(globe_anim);
}

// ---- the pages ----

// A page is a window of the game's with only its text's picture shown, which the page's bubble is drawn into, under the
// text: Toad's own bubble in Mario Land, as large as the page. (The game draws Toad's from pictures of one size.)
#define PAGE_W 272 // a multiple of 16, as the text's picture is
#define PAD_X 12
#define PAD_Y 9
#define TEXT_W (PAGE_W - 2 * PAD_X)
#define ROW 12
#define INDENT 22
#define ROWS_MAX 16
#define LETTER_W 12
#define PAGE_PRIORITY 0x100
#define TOAD_TOP 156 // where Toad's cap begins: a page that fits over it leaves him in sight
#define BUBBLE_ALPHA 0xF4
#define BUBBLE_ROUND 14
#define BUBBLE_EDGE 5
#define FONT_DOWN 0xFF // a triangle

// The page's colours, by their place in the window's palette less one, as func_8008AD94 takes them.
enum { SHADOW, FILL, EDGE, INK, TITLE, HELP, PICKED, GREY, COLOURS };

static RoomPage page;
static s16 window;
static s32 window_rows;
static s32 window_top;
static s32 text_top;
static s16 pointer_anim;
static u16 pointer;
static s32 choice;
static s32 choice_id;
static s32 choices_row;
static s32 held;
static s32 held_for;

// The message font's code for an ASCII character; 0 for a space, and for one it lacks a near one.
static s32 font(s32 c) {
    static const u8 marks[][2] = {
        { '-', 0x3D }, { '+', 0x3C }, { '"', 0x5B }, { '\'', 0x5C }, { '(', 0x5D }, { ')', 0x5E }, { '/', 0x5F },
        { ':', 0x7B }, { '%', 0x7C }, { '&', 0x7E }, { ',', 0x82 }, { '.', 0x85 }, { '!', 0xC2 }, { '?', 0xC3 },
        { '*', 0x3E }, { '_', 0x3D }, { '~', 0x3D }, { '=', 0x3D }, { '[', 0x5D }, { ']', 0x5E }, { '{', 0x5D },
        { '}', 0x5E }, { '<', 0x5D }, { '>', 0x3F }, { '`', 0x5C }, { '|', 0x5F }, { '\\', 0x5F }, { ';', 0x7B },
        { '#', 0x3C }, { '$', 'S' }, { '@', 'a' }, { '^', 0x5C },
    };
    u32 i;

    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) {
        return c;
    }
    for (i = 0; i < sizeof(marks) / sizeof(marks[0]); i++) {
        if (marks[i][0] == c) {
            return marks[i][1];
        }
    }
    return 0;
}

static s32 letter_width(s32 c) {
    s32 f = font(c);
    return f == 0 ? 5 : D_800CD888_CE488[f] + 1;
}

static void draw(s32 f, s32 colour, s32 x, s32 y) {
    func_8008AD94_8B994(window, f, SHADOW, PAD_X + x + 1, y + 1);
    func_8008AD94_8B994(window, f, colour, PAD_X + x, y);
}

// How many of the text's letters go on a line `width` wide: up to the last space that fits, or as many as fit.
static s32 line_letters(const char* text, s32 width) {
    s32 x = 0;
    s32 space = 0;
    s32 i;

    for (i = 0; text[i] != 0; i++) {
        if (text[i] == ' ') {
            space = i;
        }
        x += letter_width(text[i]);
        if (x > width) {
            return space > 0 ? space : i > 0 ? i : 1;
        }
    }
    return i;
}

// The text over as many rows as it needs, up to `rows`; draws nothing for a colour below 0. How many it took.
static s32 paragraph(const char* text, s32 colour, s32 left, s32 row, s32 rows) {
    s32 taken = 0;

    while (*text != 0 && taken < rows) {
        s32 letters = line_letters(text, TEXT_W - left);
        s32 x = left;
        s32 i;

        for (i = 0; i < letters && colour >= 0; i++) {
            s32 f = font(text[i]);
            if (f != 0) {
                draw(f, colour, x, text_top + (row + taken) * ROW);
            }
            x += letter_width(text[i]);
        }
        text += letters;
        while (*text == ' ') {
            text++;
        }
        taken++;
    }
    return taken;
}

static s32 window_height(s32 rows) {
    return rows * ROW + 2 * PAD_Y;
}

// How far in a box with corners `round` texels round begins, `y` rows from its top or bottom.
static s32 corner(s32 round, s32 y) {
    s32 up = 2 * (round - y) - 1;
    s32 in = 0;

    if (y >= round) {
        return 0;
    }
    while ((2 * (round - in) - 1) * (2 * (round - in) - 1) + up * up > 4 * round * round) {
        in++;
    }
    return in;
}

// The bubble alone, over what the window showed. (Of its text's picture the window has three, one for each frame under
// way, and the first letter a frame draws copies the last one's over it, so that has to be done before this.)
static void draw_bubble(void) {
    u8* texels;
    s32 height = window_height(window_rows);
    s32 x;
    s32 y;

    func_8008B62C_8C22C(window);
    texels = func_8008B3BC_8BFBC(window);
    for (y = 0; y < height; y++) {
        s32 from_end = y < height - 1 - y ? y : height - 1 - y;
        s32 edge = corner(BUBBLE_ROUND, from_end);
        s32 fill = from_end < BUBBLE_EDGE
                       ? PAGE_W
                       : BUBBLE_EDGE + corner(BUBBLE_ROUND - BUBBLE_EDGE, from_end - BUBBLE_EDGE);

        for (x = 0; x < PAGE_W; x++) {
            s32 in = x < PAGE_W - 1 - x ? x : PAGE_W - 1 - x;
            s32 texel = in < edge ? 0 : in < fill ? EDGE + 1 : FILL + 1;

            if (x & 1) {
                texels[x >> 1] |= texel;
            } else {
                texels[x >> 1] = texel << 4;
            }
        }
        texels += PAGE_W / 2;
    }
}

static void window_open(s32 rows) {
    static const u8 colours[COLOURS][3] = {
        { 214, 200, 200 }, { 255, 240, 234 }, { 252, 166, 106 }, { 0, 0, 255 },
        { 0, 152, 0 },     { 0, 128, 160 },   { 232, 0, 112 },    { 160, 152, 160 },
    };
    s32 height = window_height(rows);
    s32 i;

    window_rows = rows;
    window_top = (height + 24 <= TOAD_TOP ? TOAD_TOP - height : 240 - height) / 2;
    window = func_800888A8_894A8((320 - PAGE_W) / 2, window_top, PAGE_W, height, 0, 4 | 8); // just there, no frame
    if (window < 0) {
        return;
    }
    func_80089A7C_8A67C(window, PAGE_PRIORITY);
    for (i = 0; i < COLOURS; i++) {
        func_80089CAC_8A8AC(window, i, colours[i][0], colours[i][1], colours[i][2]);
    }
    func_80082488_83088(*(s16*)(WINDOW_TEXT_BOX(window) + 0x6C), 1, BUBBLE_ALPHA);
}

static void window_close(void) {
    if (window >= 0) {
        func_8008CCA8_8D8A8(window);
        window = -1;
    }
}

// The entry's letters each as wide as any, so they stand still as one is turned; the one up and down turn is marked.
static void draw_entry(s32 row) {
    s32 count = 0;
    s32 left;
    s32 i;

    while (page.entry[count] != 0) {
        count++;
    }
    left = (TEXT_W - count * LETTER_W) / 2;
    if (left < 0) {
        left = 0;
    }
    for (i = 0; i < count; i++) {
        s32 f = font(page.entry[i]);
        s32 x = left + i * LETTER_W;
        if (i == page.entry_at) {
            draw(FONT_DOWN, PICKED, x, text_top + row * ROW - 2);
        }
        if (f != 0) {
            draw(f, i == page.entry_at ? PICKED : INK, x + (LETTER_W - D_800CD888_CE488[f]) / 2, text_top + (row + 1) * ROW);
        }
    }
}

#define ENTRY_ROWS 3
#define ENTRY_HELP "Up and Down: letter   A: next   B: erase   START: done"

static void draw_page(void) {
    s32 below = page.typing ? ENTRY_ROWS + 2 : page.choice_count;
    s32 room = ROWS_MAX - 2 - below; // for the lines: the title's row and an empty one taken off
    s32 rows = 0;
    s32 row;
    s32 i;

    for (i = 0; i < page.line_count && rows < room; i++) {
        rows += paragraph(page.lines[i], -1, 0, 0, room - rows);
    }
    rows += 1 + (rows > 0) + below;
    if (rows != window_rows || window < 0) {
        window_close();
        window_open(rows);
        if (window < 0) {
            return;
        }
    }
    draw_bubble();
    text_top = PAD_Y;

    paragraph(page.title, TITLE, 0, 0, 1);
    row = 1;
    for (i = 0; i < page.line_count && row - 1 < room; i++) {
        row += paragraph(page.lines[i], INK, 0, row, room - (row - 1));
    }
    if (row > 1) {
        text_top += ROW / 2; // half the empty row above the choices, half below them
    }
    if (page.typing) {
        draw_entry(row);
        paragraph(ENTRY_HELP, HELP, 0, row + ENTRY_ROWS, 2);
        return;
    }
    choices_row = row;
    for (i = 0; i < page.choice_count; i++) {
        s32 colour = !page.choices[i].can ? GREY : i == choice ? PICKED : INK;
        paragraph(page.choices[i].text, colour, INDENT, row + i, 1);
    }
}

static s32 choice_with(s32 id) {
    s32 i;

    for (i = 0; i < page.choice_count; i++) {
        if (page.choices[i].id == id) {
            return i;
        }
    }
    return -1;
}

// The page as it is now, the cursor kept on the choice it was on, or put where a new page wants it.
static void take_page(void) {
    u32 screen = page.screen;
    s32 i;

    mp_room_page(&page);
    i = choice_with(page.screen != screen ? page.at : choice_id);
    if (i >= 0) {
        choice = i;
    } else if (page.screen != screen) {
        choice = 0;
    }
    if (choice >= page.choice_count) {
        choice = page.choice_count > 0 ? page.choice_count - 1 : 0;
    }
    choice_id = page.choice_count > 0 ? page.choices[choice].id : -1;
}

#define BUTTON_A 0x8000
#define BUTTON_B 0x4000
#define BUTTON_START 0x1000
#define UP 0x800
#define DOWN 0x400
#define LEFT 0x200
#define RIGHT 0x100
#define STICK 0x28

// Player 1's presses this frame, the stick as the pad's arrows, both again while they are held.
static u32 presses(void) {
    u32 now = D_8010163C_10223C[PORT] | (D_800FD410_FE010[PORT] & (UP | DOWN | LEFT | RIGHT));
    s32 x = D_800F870C_F930C[PORT];
    s32 y = D_800FDC94_FE894[PORT];
    s32 stick = y > STICK ? UP : y < -STICK ? DOWN : x < -STICK ? LEFT : x > STICK ? RIGHT : 0;

    held_for = stick != 0 && stick == held ? held_for + 1 : 0;
    held = stick;
    if (stick != 0 && (held_for == 0 || (held_for >= 12 && held_for % 4 == 0))) {
        now |= stick;
    }
    return now;
}

#define SOUND_MOVE 1
#define SOUND_CHOOSE 0x32D

static void press(s32 what, s32 id, s32 by, s32 sound) {
    func_8007959C_7A19C(sound);
    mp_room_press(what, id, by);
}

// What the player pressed; 1 if the cursor moved.
static s32 take_presses(void) {
    u32 now = presses();
    s32 by = now & (UP | RIGHT) ? 1 : -1;

    if (page.typing) {
        if (now & BUTTON_START) {
            press(ROOM_ENTRY_DONE, 0, 0, SOUND_CHOOSE);
        } else if (now & (BUTTON_A | RIGHT)) {
            press(ROOM_ENTRY_NEXT, 0, 0, SOUND_CHOOSE);
        } else if (now & (BUTTON_B | LEFT)) {
            press(ROOM_ENTRY_ERASE, 0, 0, SOUND_MOVE);
        } else if (now & (UP | DOWN)) {
            press(ROOM_ENTRY_TURN, 0, by, SOUND_MOVE);
        }
        return 0;
    }
    if (now & BUTTON_B) {
        press(ROOM_BACK, 0, 0, SOUND_MOVE);
        return 0;
    }
    if (page.choice_count == 0) {
        return 0;
    }
    if (now & BUTTON_A) {
        if (page.choices[choice].can) {
            press(ROOM_CHOOSE, choice_id, 0, SOUND_CHOOSE);
        }
        return 0;
    }
    if ((now & (LEFT | RIGHT)) && page.choices[choice].turns) {
        press(ROOM_TURN, choice_id, by, SOUND_MOVE);
        return 0;
    }
    if ((now & (UP | DOWN)) && page.choice_count > 1) {
        choice = (choice + (now & UP ? page.choice_count - 1 : 1)) % page.choice_count;
        choice_id = page.choices[choice].id;
        func_8007959C_7A19C(SOUND_MOVE);
        return 1;
    }
    return 0;
}

// The pages, from Mario Land's own process once the sign has left, until the player goes back. A match that starts
// starts the game over from its boot, so they never return from one.
void online_pages(void) {
    s32 is;
    s32 changed = 1;

    window = -1;
    window_rows = 0;
    page.screen = 0xFFFFFFFF;
    choice = 0;
    choice_id = -1;
    held = held_for = 0;
    pointer_anim = func_8001A2F8_1AEF8(0x42); // the hand of the game's own choices
    pointer = func_8001AAAC_1B6AC(pointer_anim, 0, 1);
    func_8001A788_1B388(pointer, PAGE_PRIORITY - 0x20);
    espDispOff(pointer);

    mp_room_open();
    for (;;) {
        is = mp_room_update();
        if (is == ROOM_CLOSED) {
            break;
        }
        if (changed || page.version != mp_room_version()) {
            take_page();
            draw_page();
            changed = 0;
        }
        if (window >= 0 && !page.typing && page.choice_count > 0 && is == ROOM_OPEN) {
            espPosSet(pointer, (320 - PAGE_W) / 2 + PAD_X + 9, window_top + text_top + (choices_row + choice) * ROW + 6);
            espDispOn(pointer);
        } else {
            espDispOff(pointer);
        }
        if (is == ROOM_OPEN && take_presses()) {
            draw_page();
        }
        HuPrcVSleep();
    }
    window_close();
    func_8001AC44_1B844(pointer);
    SprAnimKill(pointer_anim);
}

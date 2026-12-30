#include "patches.h"
#include "engine_names.h"
#include "online_art.h"

// Online in Mario Land (overlay 0x5B), Mario Party 2's own mode menu, where Toad's sign has the boards, Mini-Game Land,
// Option Lab and Rules Land on it: a cloud of its own hangs at the sign's right, and choosing it opens online play's
// screen over Mario Land (the engine's src/netplay/room_overlay.h). All of it is there only while mp_online_on says so:
// with online play off, or in a match, the sign is the game's.
//
// The sign's spots are 0 to 9 in the game's tables, which end there, so Online is a spot 10 that no table is read with:
// - func_80109374, func_8010933C and func_8010938C, which tell the hand's process where to point, give it a table with
//   Online in it, and func_80103B54, which picks the spot the stick points at, knows it.
// - us.toml's hooks give Toad's box its words (online_words) and his thought its picture (online_thought), hang the cloud
//   with the sign and take it down with it (online_sign_make, _at, _end), and where Mario Land's loop does nothing for a
//   spot it doesn't know, once the sign has left, open the screen (online_pages). After them it brings the sign back, as
//   it does when a menu it opened is left.
//
// The pictures are our own (tools/online_art.py). The statics here are this PC's own: there is no match while they are
// used, so they are not PATCH_STATE.

// The engine's (lib/mario-party-engine/src/netplay/room_natives.cpp): online play's screen over the game.
u32 mp_online_on(void);       // there is online play, and this isn't a match
u32 mp_online_show(void);     // opens it; 0 when it can't
u32 mp_online_showing(void);  // until the player leaves it
s32 mp_online_sound(void);    // the next sound for the game to play: online_sounds' places, from 1, 0 for none

#define ONLINE_SPOT 10
#define SPOTS 11
#define GAME_SPOTS 10

#define SPOT_AT ((Spot*)0x80114878)             // where each spot is on the screen, as the sign hangs still
#define HAND_SPOTS (*(Spot**)0x80113A14)        // the table the hand reads
#define HAND_X (*(s16*)0x80113A1C)
#define HAND_Y (*(s16*)0x80113A1E)
#define HAND_SPOT (*(s16*)0x80113A22)
#define CURSOR (*(s16*)0x801148A4)
#define BOWSER_LAND (*(s16*)0x80114740)         // Bowser Land is open...
#define BOWSER_LAND_SEEN (*(s16*)0x80114870)    // ...and 0 on the visit that says so, when only it can be chosen

typedef struct {
    s16 x;
    s16 y;
} Spot;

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

// Toad's words, in the game's codes: 0x0B a new page, 0x05 green, 0x03 red, 0x19 back to blue, 0x82 a comma, 0x85 a full
// stop. "Experimental" goes once online play is well tested.
const char* online_words(void) {
    return "\x0B\x05Online  \x03" "Experimental\x19\nPlay with friends on other\ncomputers\x82 over the internet\x85";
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
    if (table == SPOT_AT && mp_online_on()) {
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
    s32 count = mp_online_on() ? SPOTS : GAME_SPOTS;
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
    if (!mp_online_on()) {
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

// ---- the screen ----

// Online play's screen, from Mario Land's own process once the sign has left, until the player goes back, with the
// game's own sounds. A match that starts starts the game over from its boot, so it never returns from one.
void online_pages(void) {
    static const u16 online_sounds[] = { 0x32D, 1, 1, 0x32D, 1 }; // opened, closed, moved, chosen, back
    s32 sound;

    if (!mp_online_show()) {
        return;
    }
    while (mp_online_showing()) {
        HuPrcVSleep();
        sound = mp_online_sound();
        if (sound != 0) {
            func_8007959C_7A19C(online_sounds[sound - 1]);
        }
    }
}

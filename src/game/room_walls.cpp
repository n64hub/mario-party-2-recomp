// Rooms whose model ends just past a 4:3 picture, built on at both sides for a wider window.
//
// Bowser's Big Blast (file 0x490000) and Destruction Duet (file 0x4B0006) play in a room that is one model. A wider
// view reaches past its open front: Bowser's side walls stop at z 39 (model units), a little past where his girders
// stand, and his floor at x +-1465; the cave's rock stops at its front rim. There is nothing but black beyond. Each
// room gets the faces that carry it on, in its own textures: Bowser's side walls come forward to the ends of their
// girders, turn outward there and run on, and the floor runs on in front of them; the cave's rock runs on outward from
// the rim, with its ground. Their vertex colours darken with the distance from the room, so a wide window's ends fade
// into shadow. They reach past a 32:9 picture's sides from every camera either minigame uses.
//
// The faces go into the model's file as the game reads it, before Hu3DModelCreate builds it, so they are the room's own:
// the game's pipeline transforms, textures and clips them with the rest. They join the object that holds the walls (its
// face list, FAC1, is a range per object: the later objects' ranges move up), with a vertex of their own per corner, as
// the file has it. A corner names a material (MAT1), and that names the corner's colour (COL1), so each colour they
// bring has a material of its own; the built model keeps a material's number in a byte, so a colour is brought once.
// The file grows, so the memory it is read into is made larger first (DataDecode asks for a size, and
// only these two files get more), and DataRead's return hands the file over to be rewritten (the hooks, us.toml).
//
// At 4:3 none of it is in view. It is added in every window and for every player of an online game alike, so the memory
// the game hands out is the same on each.

#include <cstdint>
#include <cstring>
#include <iterator>
#include <vector>

#include "recomp.h"

namespace {
    struct Corner {
        float x, y, z;    // model units (a file's vertex as stored)
        float r, g, b;    // the vertex colour, 0 to 255
        float s, t;       // in whole textures
    };
    struct Face {
        Corner corners[4]; // counter-clockwise seen from the front
        int count;
    };
    using Faces = std::vector<Face>;

    Corner shade(Corner c, float by) {
        c.r *= by;
        c.g *= by;
        c.b *= by;
        return c;
    }

    void quad(Faces& faces, const Corner& a, const Corner& b, const Corner& c, const Corner& d) {
        faces.push_back({ { a, b, c, d }, 4 });
    }

    void triangle(Faces& faces, const Corner& a, const Corner& b, const Corner& c) {
        faces.push_back({ { a, b, c, {} }, 3 });
    }

    // A column of corners at a distance from the room's middle, and how much light is left there.
    struct Column {
        float x;
        float light;
    };

    // Bowser's Big Blast: the right side. The left is the same with x turned, as the room's own walls are.
    void bowser_side(Faces& faces, bool) {
        constexpr float WALL_X = 1515.0f, WALL_TOP = 1091.0f, WALL_END = 39.0f, WALL_END_S = 1.5431f;
        constexpr float FLOOR_X = 1465.0f, FLOOR_Y = -1091.0f, FLOOR_FRONT = 1504.0f, FLOOR_BACK = -1425.0f;
        constexpr float FLOOR_S = 1.8827f;
        constexpr float FRONT = 413.0f; // where the girders end, and the wall turns outward
        constexpr Column COLUMNS[] = {
            { WALL_X, 1.0f }, { 1861, 0.72f }, { 2424, 0.45f }, { 3376, 0.25f }, { 4978, 0.14f }, { 7792, 0.08f },
        };

        // The room's own wall is grey at its front edge, darker at its foot.
        auto wall = [](float x, float y, float z, float s, float light) {
            const bool top = y > 0.0f;
            return shade({ x, y, z, top ? 119.0f : 77.0f, top ? 119.0f : 92.0f, top ? 119.0f : 89.0f, s,
                (WALL_TOP - y) * 0.0022918f }, light);
        };
        const float turn_s = WALL_END_S + (FRONT - WALL_END) * 0.000998f;
        quad(faces, wall(WALL_X, WALL_TOP, FRONT, turn_s, 1), wall(WALL_X, WALL_TOP, WALL_END, WALL_END_S, 1),
            wall(WALL_X, -1077, WALL_END, WALL_END_S, 1), wall(WALL_X, FLOOR_Y, FRONT, turn_s, 1));
        for (size_t i = 0; i + 1 < std::size(COLUMNS); i++) {
            const Column& a = COLUMNS[i];
            const Column& b = COLUMNS[i + 1];
            const float a_s = turn_s + (a.x - WALL_X) * 0.0023f;
            const float b_s = turn_s + (b.x - WALL_X) * 0.0023f;
            quad(faces, wall(a.x, WALL_TOP, FRONT, a_s, a.light), wall(a.x, FLOOR_Y, FRONT, a_s, a.light),
                wall(b.x, FLOOR_Y, FRONT, b_s, b.light), wall(b.x, WALL_TOP, FRONT, b_s, b.light));
        }

        // The room's own floor runs from light at the front to dark at the back along this edge.
        auto floor = [](float x, float z, float light) {
            const float back = (FLOOR_FRONT - z) / (FLOOR_FRONT - FLOOR_BACK);
            return shade({ x, FLOOR_Y, z, 221 - 144 * back, 221 - 129 * back, 221 - 132 * back, FLOOR_S + (x - FLOOR_X) * 0.0023056f,
                (FLOOR_FRONT - z) * 0.001658f }, light);
        };
        for (size_t i = 0; i + 1 < std::size(COLUMNS); i++) {
            const Column a = (i == 0) ? Column{ FLOOR_X, 1.0f } : COLUMNS[i];
            const Column& b = COLUMNS[i + 1];
            quad(faces, floor(a.x, FLOOR_FRONT, a.light), floor(b.x, FLOOR_FRONT, b.light),
                floor(b.x, WALL_END, b.light), floor(a.x, WALL_END, a.light));
        }
    }

    // Destruction Duet: the right side, or the left with x turned: its rock stands a little differently, so the cave
    // does not read as a mirror image.
    void cave_side(Faces& faces, bool left) {
        // The rim of the room's rock, as the file has it: the arch's top, its shoulder, the waist, the foot, and the
        // ground's front corner. The pictures run on across each edge (whole textures apart from the file's numbers).
        // The rim lies in a dark blue shadow, the left one's deeper than the right one's.
        struct Tone {
            float r, g, b;
        };
        constexpr Tone ARCH = { 46, 45, 104 };
        const Tone rim = left ? Tone{ 0, 0, 54 } : ARCH;
        const Corner TOP = { 0, 1600, 595, ARCH.r, ARCH.g, ARCH.b, 2.0f, -0.2767f };
        const Corner SHOULDER = { 1092, 1061, 595, rim.r, rim.g, rim.b, 0.0f, 0.0045f };
        const Corner WAIST = { 1002, 289, 244, rim.r, rim.g, rim.b, 1.8348f, 1.1920f };
        const Corner FOOT = { 1009, -130, -74, rim.r, rim.g, rim.b, 1.9955f, 2.0f };
        constexpr float GROUND_X = 1002, GROUND_Y = -124, GROUND_FRONT = 595;

        // The rock outward of it, four corners a column, uneven: the room's browns come up out of the shadow, and go back.
        struct Row {
            float dx, y, z;
            Tone tone;
        };
        struct RockColumn {
            Column at;
            Row rows[4];
        };
        constexpr Tone UMBER = { 116, 66, 39 }, RUST = { 154, 104, 72 }, EARTH = { 110, 75, 40 }, DUSK = { 84, 60, 84 };
        constexpr RockColumn COLUMNS[] = {
            { { 1403, 0.80f }, { { 0, 1763, 522, EARTH }, { -50, 1124, 410, UMBER }, { 37, 335, 186, RUST },
                { -25, -139, 87, DUSK } } },
            { { 1838, 0.52f }, { { 0, 1863, 410, UMBER }, { -50, 1018, 286, RUST }, { 37, 410, 236, UMBER },
                { -25, -139, 137, EARTH } } },
            { { 2546, 0.28f }, { { 0, 1863, 373, EARTH }, { -50, 1155, 323, UMBER }, { 37, 298, 186, RUST },
                { -25, -139, 112, UMBER } } },
            { { 3601, 0.14f }, { { 0, 1863, 373, UMBER }, { -50, 1068, 273, EARTH }, { 37, 373, 211, UMBER },
                { -25, -139, 112, UMBER } } },
            { { 5215, 0.07f }, { { 0, 1863, 373, UMBER }, { -50, 1068, 273, UMBER }, { 37, 373, 211, UMBER },
                { -25, -139, 112, UMBER } } },
        };
        auto rock = [&](const RockColumn& column, int row) {
            constexpr float LEFT_X[] = { -56, 75, -87, 0, 0 };
            constexpr float LEFT_Y[] = { 0, -68, 62, 0 };
            const Row& r = column.rows[row];
            const float x = column.at.x + r.dx + (left ? LEFT_X[&column - COLUMNS] : 0.0f);
            const float y = r.y + (left ? LEFT_Y[row] : 0.0f);
            const float out = x - SHOULDER.x;
            const float down = SHOULDER.y - y;
            return shade({ x, y, r.z, r.tone.r, r.tone.g, r.tone.b, out * -0.00185f + down * 0.00129f + (left ? 0.15f : 0.0f),
                out * 0.00129f + down * 0.00185f + (left ? 0.2f : 0.0f) }, column.at.light);
        };
        const RockColumn& first = COLUMNS[0];
        triangle(faces, TOP, SHOULDER, rock(first, 0));
        triangle(faces, SHOULDER, rock(first, 1), rock(first, 0));
        triangle(faces, SHOULDER, WAIST, rock(first, 1));
        triangle(faces, WAIST, rock(first, 2), rock(first, 1));
        triangle(faces, WAIST, FOOT, rock(first, 2));
        triangle(faces, FOOT, rock(first, 3), rock(first, 2));
        for (size_t i = 0; i + 1 < std::size(COLUMNS); i++) {
            for (int row = 0; row < 3; row++) {
                quad(faces, rock(COLUMNS[i], row), rock(COLUMNS[i], row + 1), rock(COLUMNS[i + 1], row + 1),
                    rock(COLUMNS[i + 1], row));
            }
        }

        // The ground: the room's own is pale blue at the front and nearly black at the back along this edge.
        auto ground = [&](float x, bool front, float light) {
            const float z = front ? GROUND_FRONT : FOOT.z;
            const Tone tone = front ? Tone{ 128, 127, 254 } : Tone{ 0, 0, 54 };
            return shade({ x, front ? GROUND_Y : FOOT.y, z, tone.r, tone.g, tone.b, 2.0f + (x - GROUND_X) * 0.001996f,
                2.0f - (GROUND_FRONT - z) * 0.0013146f }, light);
        };
        for (size_t i = 0; i < std::size(COLUMNS); i++) {
            const Column a = (i == 0) ? Column{ GROUND_X, 1.0f } : COLUMNS[i - 1].at;
            const Column& b = COLUMNS[i].at;
            quad(faces, ground(a.x, true, a.light), ground(b.x, true, b.light), ground(b.x, false, b.light),
                ground((i == 0) ? FOOT.x : a.x, false, a.light));
        }
    }

    // The room's right side and the left: x turned, and the corners in the other order so the face's front stays front.
    Faces both_sides(void (*side)(Faces&, bool)) {
        Faces faces, turned;
        side(faces, false);
        side(turned, true);
        for (const Face& face : turned) {
            Face left = face;
            for (int i = 0; i < face.count; i++) {
                left.corners[i] = face.corners[face.count - 1 - i];
                left.corners[i].x = -left.corners[i].x;
            }
            faces.push_back(left);
        }
        return faces;
    }

    struct Room {
        uint32_t size;      // the file's, unpacked
        uint16_t object;    // the object that holds the walls, by its name's number
        uint16_t faces;     // that object's faces: where they start and how many, as the file has them
        uint16_t count;
        void (*side)(Faces&, bool left);
    };
    constexpr Room ROOMS[] = {
        { 21014, 9, 28, 20, bowser_side }, // kbom-bmerge4
        { 10910, 2, 0, 58, cave_side },    // m178_tataite0-m178_04
    };

    constexpr uint32_t FORM = 0x464F524D; // "FORM"
    constexpr uint32_t OBJ1 = 0x4F424A31;
    constexpr uint32_t COL1 = 0x434F4C31;
    constexpr uint32_t MAT1 = 0x4D415431;
    constexpr uint32_t VTX1 = 0x56545831;
    constexpr uint32_t FAC1 = 0x46414331;
    constexpr size_t CHUNKS = 0x34;  // past the file's own header
    constexpr uint8_t QUAD = 0x35;
    constexpr uint8_t TRIANGLE = 0x16;
    constexpr size_t CORNER_BYTES = 12;
    constexpr size_t FACE_TAIL = 5;  // material, texture and the end mark
    constexpr size_t VERTEX_BYTES = 9;
    constexpr size_t COLOUR_BYTES = 4;
    constexpr size_t MATERIAL_BYTES = 12;
    constexpr uint32_t MATERIALS_MOST = 127;

    using Bytes = std::vector<uint8_t>;

    uint32_t read(const Bytes& b, size_t at, int bytes) {
        uint32_t value = 0;
        for (int i = 0; i < bytes; i++) {
            value = (value << 8) | b.at(at + i);
        }
        return value;
    }

    void write(Bytes& b, size_t at, int bytes, uint32_t value) {
        for (int i = bytes - 1; i >= 0; i--) {
            b.at(at + i) = (uint8_t)value;
            value >>= 8;
        }
    }

    void append(Bytes& b, int bytes, uint32_t value) {
        b.resize(b.size() + bytes);
        write(b, b.size() - bytes, bytes, value);
    }

    void append(Bytes& b, float value) {
        uint32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        append(b, 4, bits);
    }

    int32_t nearest(float value) {
        return (int32_t)(value + ((value < 0.0f) ? -0.5f : 0.5f));
    }

    // Where a chunk's name stands, or 0.
    size_t find_chunk(const Bytes& file, uint32_t name) {
        for (size_t at = CHUNKS; at + 8 <= file.size();) {
            if (read(file, at, 4) == name) {
                return at;
            }
            at += 8 + read(file, at + 4, 4);
            at += at & 1;
        }
        return 0;
    }

    // Puts bytes into a chunk, `at` bytes into its data, and counts the things they are (the chunk's first two bytes).
    // Every chunk starts on an even byte, so the filler after the chunk is made anew.
    void insert(Bytes& file, uint32_t name, size_t at, const Bytes& bytes, int things) {
        const size_t chunk = find_chunk(file, name);
        const size_t data = chunk + 8;
        const uint32_t size = read(file, chunk + 4, 4);
        if (size & 1) {
            file.erase(file.begin() + data + size);
        }
        file.insert(file.begin() + data + at, bytes.begin(), bytes.end());
        const uint32_t grown = size + (uint32_t)bytes.size();
        if (grown & 1) {
            file.insert(file.begin() + data + grown, 0);
        }
        write(file, chunk + 4, 4, grown);
        write(file, data, 2, read(file, data, 2) + things);
    }

    size_t face_bytes(int corners) {
        return 1 + corners * CORNER_BYTES + FACE_TAIL;
    }

    // Gives the object its faces and moves up the ranges of those after it. False if the file is not the one this is for.
    bool grow_object(Bytes& file, const Room& room, int added) {
        size_t at = find_chunk(file, OBJ1);
        if (at == 0) {
            return false;
        }
        const int count = read(file, at + 8, 2);
        at += 12;
        bool found = false;
        for (int i = 0; i < count; i++) {
            if (read(file, at + 2, 1) == 0x3A) { // a mesh: its name, and the range of its faces
                const uint32_t start = read(file, at + 6, 2);
                const uint32_t faces = read(file, at + 8, 2);
                if (read(file, at + 3, 2) == room.object) {
                    if ((start != room.faces) || (faces != room.count)) {
                        return false;
                    }
                    write(file, at + 8, 2, faces + added);
                    found = true;
                }
                else if (start >= (uint32_t)(room.faces + room.count)) {
                    write(file, at + 6, 2, start + added);
                }
            }
            at += 2 + read(file, at, 2);
        }
        return found;
    }

    // A corner's colour among those brought, added if it is new.
    uint32_t colour_number(std::vector<uint32_t>& brought, const Corner& c) {
        const uint32_t rgba = ((uint32_t)nearest(c.r) << 24) | ((uint32_t)nearest(c.g) << 16) |
            ((uint32_t)nearest(c.b) << 8) | 0xFF;
        for (size_t i = 0; i < brought.size(); i++) {
            if (brought[i] == rgba) {
                return (uint32_t)i;
            }
        }
        brought.push_back(rgba);
        return (uint32_t)brought.size() - 1;
    }

    bool build_on(Bytes& file, const Room& room) {
        const Faces faces = both_sides(room.side);
        const size_t colours = find_chunk(file, COL1);
        const size_t materials = find_chunk(file, MAT1);
        const size_t vertices = find_chunk(file, VTX1);
        const size_t list = find_chunk(file, FAC1);
        if ((colours == 0) || (materials == 0) || (vertices == 0) || (list == 0) ||
            !grow_object(file, room, (int)faces.size())) {
            return false;
        }
        const uint32_t first_colour = read(file, colours + 8, 2);
        const uint32_t first_material = read(file, materials + 8, 2);
        const uint32_t first_vertex = read(file, vertices + 8, 2);

        // Past the object's last face, whose material and texture the new ones take.
        size_t at = 8;
        for (int i = 0; i < room.faces + room.count; i++) {
            at += face_bytes((read(file, list + 8 + at, 1) == QUAD) ? 4 : 3);
        }
        const uint32_t look = read(file, list + 8 + at - FACE_TAIL, 4);
        const uint32_t end = read(file, list + 8 + at - 1, 1);

        Bytes new_faces, new_vertices, new_colours, new_materials;
        std::vector<uint32_t> brought; // the colours, each once
        int corners = 0;
        for (const Face& face : faces) {
            append(new_faces, 1, (face.count == 4) ? QUAD : TRIANGLE);
            for (int i = 0; i < face.count; i++, corners++) {
                const Corner& c = face.corners[i];
                append(new_faces, 2, first_vertex + corners);
                append(new_faces, 2, first_material + colour_number(brought, c));
                append(new_faces, c.s);
                append(new_faces, c.t);
                append(new_vertices, 2, (uint32_t)nearest(c.x));
                append(new_vertices, 2, (uint32_t)nearest(c.y));
                append(new_vertices, 2, (uint32_t)nearest(c.z));
                append(new_vertices, 3, 0x00007F); // its normal: toward the viewer
            }
            append(new_faces, 4, look);
            append(new_faces, 1, end);
        }
        for (size_t i = 0; i < brought.size(); i++) {
            append(new_colours, 4, brought[i]);
            // As the room's own: a kind, its colour, and the same three numbers in each.
            append(new_materials, 2, 4);
            append(new_materials, 2, first_colour + (uint32_t)i);
            append(new_materials, 2, 4);
            append(new_materials, 50.0f);
            append(new_materials, 2, 3);
        }
        if (first_material + brought.size() > MATERIALS_MOST) {
            return false;
        }
        insert(file, FAC1, at, new_faces, (int)faces.size());
        insert(file, VTX1, 8 + first_vertex * VERTEX_BYTES, new_vertices, corners);
        insert(file, COL1, 2 + first_colour * COLOUR_BYTES, new_colours, (int)brought.size());
        insert(file, MAT1, 2 + first_material * MATERIAL_BYTES, new_materials, (int)brought.size());
        write(file, 4, 4, (uint32_t)file.size() - 8);
        return true;
    }

    const Room* room_of(uint32_t size) {
        for (const Room& room : ROOMS) {
            if (room.size == size) {
                return &room;
            }
        }
        return nullptr;
    }

    // The most the file grows by: a colour and a material for every corner, and the four chunks' fillers.
    uint32_t added_bytes(const Room& room) {
        size_t bytes = 4;
        for (const Face& face : both_sides(room.side)) {
            bytes += face_bytes(face.count) + face.count * (VERTEX_BYTES + COLOUR_BYTES + MATERIAL_BYTES);
        }
        return (uint32_t)((bytes + 1) & ~(size_t)1);
    }
}

// DataDecode's request for a file's memory: its size and one (the game makes that even after this).
extern "C" int32_t mp2_room_walls_size(int32_t size) {
    const Room* room = room_of((uint32_t)size - 1);
    return (room != nullptr) ? size + (int32_t)added_bytes(*room) : size;
}

// What DataRead decoded (0 if nothing): a room's file is built on where it lies.
extern "C" void mp2_room_walls_read(uint8_t* rdram, gpr data) {
    if ((data == 0) || ((uint32_t)MEM_W(0, data) != FORM)) {
        return;
    }
    const uint32_t size = (uint32_t)MEM_W(4, data) + 8;
    const Room* room = room_of(size);
    if (room == nullptr) {
        return;
    }
    Bytes file(size);
    for (uint32_t i = 0; i < size; i++) {
        file[i] = MEM_BU(i, data);
    }
    if (!build_on(file, *room) || (file.size() > size + added_bytes(*room))) {
        return;
    }
    for (uint32_t i = 0; i < file.size(); i++) {
        MEM_B(i, data) = (int8_t)file[i];
    }
}

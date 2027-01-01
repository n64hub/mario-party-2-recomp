// Psychic Safari (0x48).
static const Piece psychic_safari[] = {
    FLAT(62, 0, 150, 100, -258, 0, -130, 2, 20, 6, 24),
    FLAT(62, 0, 150, 100, 428, 0, 130, 2, 20, 6, 24),
    FLAT(200, 0, 119, 104, -119, 0, 0, 1, 20, 6, 24),
    FLAT(1, 0, 119, 104, 320, 0, 0, 1, 20, 6, 24),
    FLAT(68, 92, 80, 42, -80, 92, -70, 5, 10, 5, 12),
    FLAT(68, 92, 80, 42, 320, 94, 70, 5, 10, 5, 12),
    FLAT(101, 129, 54, 30, -54, 129, -44, 8, 12, 3, 20),
    FLAT(101, 129, 54, 30, 320, 131, 44, 8, 12, 3, 20),
    FLAT(190, 152, 129, 88, -129, 152, -115, 3, 14, 6, 60),
    FLAT(1, 152, 129, 88, 320, 152, 115, 3, 14, 6, 60),
    FLAT(293, 100, 22, 33, 320, 103, 0, 1, 8, 2, 0),
};

// Rock, Paper, Mario (0x4A). Each side's cut bay of the wall has its other half in the bay cut at the other side.
static const Piece rock_paper_mario[] = {
    // The floor.
    FLAT(0, 143, 40, 62, -40, 143, -32, 9, 8, 0, 40),
    FLAT(280, 143, 40, 62, 320, 143, 32, 9, 8, 0, 40),
    FLAT(0, 200, 20, 40, -20, 200, -15, 20, 5, 5, 20),
    FLAT(300, 200, 20, 40, 320, 200, 15, 20, 5, 5, 20),
    // Above the ring, and the ring with the braces under it: the bay's other half and its post, then the next bay's.
    { 260, 0, 37, 52, -37, 0, 1, 0, 40, 0, 48, 2, 0, 4 },
    { 260, 46, 37, 98, -37, 0, 1, 34, 114, 43, 102, 2, 1, 4 },
    { 0, 0, 43, 52, -78, 0, 1, 0, 30, 0, 40, 2, 0, 0 },
    { 0, 46, 43, 98, -78, 0, 1, 24, 126, 34, 114, 2, 1, 0 },
    { 23, 0, 37, 52, 320, 0, 1, 0, 48, 0, 40, 2, 0, 4 },
    { 23, 46, 37, 98, 320, 0, 1, 43, 102, 34, 114, 2, 1, 4 },
    { 277, 0, 43, 52, 355, 0, 1, 0, 40, 0, 30, 2, 0, 0 },
    { 277, 46, 43, 98, 355, 0, 1, 34, 114, 24, 126, 2, 1, 0 },
};

// Quick Draw Corks (0x3F): sky without its clouds, the ridge between two cacti, and sand.
static const Piece desert_duel[] = {
    FLAT(111, 0, 106, 76, -106, 0, -86, 4, 20, 8, 40),
    FLAT(111, 0, 106, 76, 320, 0, 86, 4, 20, 8, 40),
    FLAT(0, 70, 19, 46, -19, 70, -15, 22, 4, 7, 10),
    FLAT(304, 70, 16, 46, 320, 70, 12, 28, 4, 7, 8),
    FLAT(160, 144, 159, 96, -159, 144, -140, 3, 16, 5, 24),
    FLAT(1, 144, 159, 96, 320, 144, 140, 3, 16, 5, 24),
    FLAT(113, 110, 91, 39, -91, 112, -77, 5, 14, 3, 20),
    FLAT(114, 110, 91, 39, 320, 112, 77, 5, 14, 3, 20),
};

// Saber Swipes (0x42): sky beside the cloud, and the sea with a post of the dock; the dock itself is its planks.
static const Piece pirate_duel[] = {
    FLAT(128, 0, 190, 72, -190, 0, -170, 2, 20, 8, 20),
    FLAT(128, 0, 190, 72, 320, 0, 170, 2, 20, 8, 20),
    FLAT(301, 64, 18, 48, -18, 64, -14, 23, 4, 7, 8),
    FLAT(301, 64, 18, 48, 320, 64, 14, 23, 4, 7, 8),
    FLAT(0, 112, 53, 39, -53, 112, -53, 7, 0, 0, 16),
    FLAT(256, 112, 64, 39, 320, 112, 64, 5, 0, 0, 20),
};

// Mushroom Brew (0x44): the picture cuts both outer pillars in half, so each one's other half is the other's, and whole
// ones stand on past them; the floor is the strip before the ring.
static const Piece mushroom_brew[] = {
    FLAT(150, 221, 150, 19, -150, 173, -140, 3, 10, 4, 24),
    FLAT(90, 221, 150, 19, -150, 188, -140, 3, 10, 4, 24),
    FLAT(30, 221, 150, 19, -150, 204, -140, 3, 10, 4, 24),
    FLAT(0, 221, 150, 19, -150, 221, -140, 3, 10, 4, 24),
    FLAT(20, 221, 150, 19, 320, 173, 140, 3, 10, 4, 24),
    FLAT(80, 221, 150, 19, 320, 188, 140, 3, 10, 4, 24),
    FLAT(140, 221, 150, 19, 320, 204, 140, 3, 10, 4, 24),
    FLAT(170, 221, 150, 19, 320, 221, 140, 3, 10, 4, 24),
    FLAT(295, 0, 25, 175, -25, 0, 0, 1, 0, 3, 16),
    FLAT(0, 0, 24, 175, 320, 0, 0, 1, 0, 3, 16),
    FLAT(-25, 0, 49, 175, -74, 0, -49, 6, 0, 3, 0),
    FLAT(295, 0, 49, 175, 344, 0, 49, 6, 0, 3, 0),
};

// Time Bomb (0x46): the stars left of the brown planet, and the deck. The blue planet's rim is cut by the right edge
// just before it meets the deck: it goes on down to the deck, its glow beside it, from the same rim a little higher up.
static const Piece time_bomb[] = {
    FLAT(0, 0, 77, 150, -77, 0, -67, 5, 10, 0, 24),
    FLAT(0, 0, 77, 150, 320, 0, 67, 5, 10, 0, 0),
    FLAT(0, 0, 77, 100, 320, 0, 67, 1, 10, 16, 40),
    FLAT(301, 62, 19, 60, 320, 84, 0, 1, 12, 16, 0),
    { 301, 95, 19, 10, 320, 0, 1, 116, 26, 116, 26, 12, 12, 0 },
    { 301, 100, 19, 4, 320, 0, 1, 129, 21, 129, 21, 12, 0, 0 },
    FLAT(301, 62, 8, 60, 320, 84, 0, 1, 0, 16, 5),
    { 301, 95, 8, 10, 320, 0, 1, 116, 26, 116, 26, 0, 12, 2 },
    { 301, 100, 8, 4, 320, 0, 1, 129, 21, 129, 21, 0, 0, 2 },
    FLAT(120, 150, 140, 90, -140, 150, -130, 3, 10, 0, 16),
    FLAT(59, 150, 140, 90, 320, 150, 130, 3, 10, 0, 16),
};

#define DUEL_PLANKS(overlay, pieces, dark, dark_at, top, level, left, right) \
    { overlay, pieces, sizeof(pieces) / sizeof(pieces[0]), dark, dark_at, { top, level, left, right } }
#define DUEL(overlay, pieces, dark, dark_at) DUEL_PLANKS(overlay, pieces, dark, dark_at, 0, 0, 0, 0)
static const DuelSides duels[] = {
    DUEL(0x3F, desert_duel, 256, 0),
    DUEL_PLANKS(0x42, pirate_duel, 256, 0, 151, 99, 184, 192),
    DUEL(0x44, mushroom_brew, 130, 110),
    DUEL(0x46, time_bomb, 256, 0),
    DUEL(0x48, psychic_safari, 256, 0),
    DUEL(0x4A, rock_paper_mario, 0, 110),
};

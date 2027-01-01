#include "royale/ArenaKit.h"

#include "core/Config.h"
#include "world/Collision.h"

#include <algorithm>
#include <climits>
#include <cstdlib>

namespace ac::royale {
namespace {

Arena GoldenColosseum() {
    Builder b(176, 72);
    const int floor = b.h - 2;
    // Stands: wide steps with a gallery running underneath.
    for (int i = 0; i < 9; ++i) b.Fill(1, floor - 4 * (i + 1), 46 - i * 5, 4);
    b.Clear(1, floor - 4, 46, 4);
    b.Clear(1, floor - 14, 24, 5);
    b.Clear(9, floor - 9, 4, 5); b.Plat(8, floor - 4, 6); b.Plat(9, floor - 8, 4);
    b.Clear(25, floor - 14, 6, 2);
    // Columns and balconies over the sand.
    for (int x : {54, 66, 78}) {
        b.Fill(x, floor - 12, 2, 9);
        b.Plat(x - 4, floor - 4, 10);
        b.Plat(x - 4, floor - 8, 10);
        b.Plat(x - 5, floor - 13, 12);
    }
    b.Plat(48, floor - 21, 14); b.Plat(66, floor - 25, 12); b.Plat(50, floor - 29, 14);
    b.Plat(64, floor - 33, 14); b.Plat(46, floor - 37, 18);
    for (int i = 0; i < 4; ++i) b.Plat(60 + i * 2, floor - 17 - i * 4, 6);
    b.Pad(50, floor - 1); b.Pad(73, floor - 1);
    // Emperor's box.
    b.Fill(80, floor - 40, 8, 2); b.Plat(74, floor - 36, 8);
    b.Fill(4, floor - 48, 14, 2); b.Plat(18, floor - 44, 10); b.Plat(30, floor - 41, 15); b.Plat(6, floor - 40, 10);
    b.Mirror();
    b.Plat(80, floor - 4, 16); b.Plat(82, floor - 8, 12); b.Plat(80, floor - 17, 16); b.Plat(82, floor - 13, 12);
    b.Plat(80, floor - 21, 16); b.Pad(88, floor - 1);
    return Grow(b, 104, 44, 0, Place::Rome, 401, "Coliseo Dorado", "Gradas, galerías y arena abierta", Theme::Colosseum, 60);
}

Arena NeonCity() {
    Builder b(196, 84);
    const int floor = b.h - 2;
    struct T { int x, w, h; };
    for (T t : {T{8,18,32}, T{34,16,48}, T{58,22,24}, T{88,20,60}, T{116,18,36}, T{142,16,52}, T{166,20,28}})
        b.Building(t.x, floor - t.h, t.w, t.h);
    // Walkways between towers, offset so that every gap offers several heights.
    for (int i = 0; i < 7; ++i) {
        const int x[] = {26, 50, 80, 108, 134, 158, 186};
        const int gap[] = {8, 8, 8, 8, 8, 8, 8};
        for (int k = 0; k < 13; ++k) if ((k + i) % 3) b.Plat(x[i] + (k % 2 ? 0 : 3), floor - 4 - k * 4, gap[i] - 3);
        b.Pad(x[i] + 3, floor - 1);
    }
    b.Plat(60, floor - 28, 18); b.Plat(56, floor - 32, 8); b.Plat(70, floor - 36, 12); b.Plat(58, floor - 40, 10); b.Plat(72, floor - 44, 12);
    b.Plat(12, floor - 36, 10); b.Plat(18, floor - 40, 12); b.Plat(118, floor - 40, 12); b.Plat(126, floor - 44, 12);
    b.Plat(168, floor - 32, 14); b.Plat(160, floor - 36, 10); b.Plat(172, floor - 40, 10);
    b.Pad(68, floor - 25); b.Pad(176, floor - 29); b.Pad(16, floor - 33);
    return Grow(b, 96, 44, 0, Place::City, 402, "Ciudad Neón", "Torres unidas por pasarelas", Theme::Neon, 30);
}

Arena JungleTemple() {
    Builder b(180, 84);
    const int floor = b.h - 2;
    // Stepped pyramid with chambers inside.
    for (int i = 0; i < 11; ++i) b.Fill(56 + i * 3, floor - 4 * (i + 1), 34 - i * 3 + 1, 4);
    b.Clear(62, floor - 4, 28, 4);
    b.Clear(68, floor - 12, 22, 5); b.Clear(76, floor - 24, 14, 6);
    b.Clear(56, floor - 4, 8, 4);
    b.Clear(82, floor - 40, 8, 38);
    for (int y = floor - 4; y > floor - 44; y -= 4) b.Plat(82, y, 8);
    b.Clear(60, floor - 12, 10, 4); b.Clear(70, floor - 22, 8, 4);
    // Giant trees: a trunk with branches at both sides.
    for (int x : {10, 28, 45}) {
        const int top = x == 28 ? 44 : 34;
        b.Fill(x, floor - top, 3, top - 4);
        for (int y = 4, side = 0; y <= top; y += 4, ++side) {
            b.Plat(side % 2 ? x + 3 : x - 7, floor - y, 7);
            if (y % 8 == 0) b.Plat(side % 2 ? x - 5 : x + 3, floor - y, 5);
        }
        b.Plat(x - 6, floor - top - 1, 15);
    }
    b.Plat(17, floor - 30, 9); b.Plat(35, floor - 26, 8); b.Plat(36, floor - 40, 9);
    b.Plat(52, floor - 37, 9); b.Plat(63, floor - 41, 8); b.Plat(56, floor - 46, 10); b.Plat(70, floor - 48, 12);
    b.Plat(44, floor - 50, 12); b.Plat(30, floor - 53, 11);
    b.Pad(20, floor - 1); b.Pad(38, floor - 1); b.Pad(58, floor - 1);
    b.Mirror();
    b.Fill(84, floor - 45, 12, 1, '='); b.Pad(90, floor - 1);
    return Grow(b, 104, 40, 0, Place::Jungle, 403, "Templo de la Selva", "Pirámide entre árboles gigantes", Theme::Jungle, 20);
}

Arena VolcanoForge() {
    Builder b(188, 76);
    const int floor = b.h - 2;
    // Rock shelves above lava lakes.
    b.Fill(1, floor - 6, 26, 6); b.Fill(1, floor - 14, 12, 8); b.Clear(3, floor - 10, 11, 4); b.Plat(10, floor - 10, 6);
    b.Fill(27, floor - 1, 24, 1, '~');
    b.Fill(36, floor - 8, 5, 8); b.Plat(29, floor - 8, 5); b.Plat(43, floor - 9, 6);
    b.Fill(51, floor - 10, 20, 10); b.Clear(55, floor - 5, 12, 4); b.Clear(51, floor - 5, 5, 4); b.Plat(63, floor - 10, 3); b.Clear(63, floor - 9, 3, 5); b.Plat(63, floor - 5, 3);
    b.Fill(71, floor - 1, 23, 1, '~');
    b.Plat(73, floor - 6, 6); b.Plat(82, floor - 9, 6); b.Plat(76, floor - 13, 7);
    // Chains of anvils (solid cover) and hanging bridges.
    for (int lvl = 0; lvl < 8; ++lvl) {
        const int y = floor - 17 - lvl * 5;
        const int shift = lvl % 2 ? 9 : 0;
        for (int x = 6 + shift; x < 88; x += 18) {
            b.Plat(x, y + 1, 11);
            if ((x / 18 + lvl) % 3 == 0) b.Fill(x + 4, y - 1, 3, 2);
        }
        for (int x = 1 + shift; x < 90; x += 18) b.Plat(x, y + 4, 5);
    }
    b.Pad(22, floor - 7); b.Pad(53, floor - 11); b.Pad(38, floor - 9);
    b.Mirror();
    b.Fill(90, floor - 4, 8, 4); b.Plat(88, floor - 13, 12); b.Pad(94, floor - 5);
    return Grow(b, 100, 46, 0, Place::Rocks, 404, "Forja Volcánica", "Puentes colgantes sobre lava", Theme::Volcano, 10);
}

Arena FrozenPeaks() {
    Builder b(156, 104);
    const int floor = b.h - 2;
    // Two mountains made of shelves; the valley between them climbs in zigzag.
    for (int i = 0; i < 20; ++i) {
        const int half = 26 - i;
        b.Fill(36 - half, floor - 4 * (i + 1), half * 2, 4);
    }
    // Caves crossing the mountain at three heights.
    for (int k = 0; k < 3; ++k) {
        const int y = floor - 4 - k * 20;
        b.Clear(8, y, 56, 4);
        b.Clear(34 + (k % 2 ? -10 : 8), y - 16, 4, 17);
        for (int yy = y; yy > y - 17; yy -= 4) b.Plat(34 + (k % 2 ? -10 : 8), yy, 4);
    }
    // Ledges beside the cave mouths, so both slopes can be climbed outside.
    for (int k = 1; k < 3; ++k) {
        const int half = 26 - 5 * k;
        b.Plat(36 - half - 4, floor - 4 - k * 20, 5); b.Plat(36 + half - 1, floor - 4 - k * 20, 5);
    }
    for (int lvl = 0; lvl < 21; ++lvl) {
        const int y = floor - 4 - lvl * 4;
        b.Plat(lvl % 2 ? 66 : 72, y, 8);
        if (lvl > 6 && lvl % 3 == 0) b.Plat(56 + lvl % 5, y, 7);
        if (lvl > 8 && lvl % 2 == 0) b.Plat(2 + lvl % 4, y, 8 + lvl / 3);
        if (lvl > 11) b.Plat(lvl % 2 ? 12 : 20, y, 7);
    }
    b.Fill(60, floor - 60, 6, 2); b.Fill(4, floor - 72, 8, 2);
    b.Pad(68, floor - 1); b.Pad(8, floor - 1); b.Pad(64, floor - 1); b.Pad(62, floor - 61);
    b.Mirror();
    b.Fill(74, floor - 88, 8, 2);
    return Grow(b, 112, 26, 0, Place::Peaks, 405, "Cumbres Heladas", "Dos montañas y un abismo", Theme::Ice, 70);
}

Arena OrbitalStation() {
    Builder b(208, 72);
    const int floor = b.h - 2;
    // Modules joined by corridors on three decks.
    for (int deck = 0; deck < 3; ++deck) {
        const int y = floor - 12 - deck * 18;
        for (int m = 0; m < 4; ++m) {
            const int x = 5 + m * 26 + (deck % 2 ? 10 : 0);
            if (x + 18 > 104) continue;
            b.Fill(x, y, 18, 12); b.Clear(x + 1, y + 1, 16, 10);
            b.Clear(x, y + 7, 1, 4); b.Clear(x + 17, y + 7, 1, 4);
            b.Plat(x + 3, y + 7, 5); b.Plat(x + 9, y + 4, 6);
            b.Plat(x + 6, y, 6); b.Plat(x + 6, y + 11, 6);
            if (m % 2 == deck % 2) b.Fill(x + 8, y + 9, 2, 2);
            b.Plat(x + 18, y + 11, 8); b.Plat(x + 20, y + 3, 5); b.Plat(x + 19, y + 7, 4);
            b.Plat(x + 1, y - 4, 5); b.Plat(x + 11, y - 4, 6);
        }
    }
    b.Plat(1, floor - 4, 4); b.Plat(1, floor - 20, 5); b.Plat(1, floor - 24, 12); b.Plat(1, floor - 16, 4); b.Plat(1, floor - 8, 4); b.Plat(1, floor - 12, 4); b.Plat(1, floor - 28, 8);
    b.Pad(28, floor - 1); b.Pad(80, floor - 1); b.Pad(54, floor - 1);
    b.Mirror();
    for (int y = floor - 4, i = 0; y > floor - 60; y -= 4, ++i) b.Plat(i % 2 ? 98 : 104, y, 7);
    b.Pad(103, floor - 1);
    return Grow(b, 92, 46, 0, Place::Station, 406, "Estación Orbital", "Pasillos en tres cubiertas", Theme::Orbital, 20);
}

Arena PharaohTomb() {
    Builder b(240, 108);
    const int floor = b.h - 2, g = floor - 18;  // g: first solid row of the desert
    b.Fill(1, g, b.w - 2, 18);
    // Great pyramid with a gallery at every third step and a central shaft.
    const int cx = 52;
    for (int i = 0; i < 15; ++i) b.Fill(cx - (36 - i * 2), g - 4 * (i + 1), 2 * (36 - i * 2), 4);
    for (int k = 0; k < 4; ++k) {
        const int y = g - 1 - k * 12, half = 36 - k * 6;
        Tunnel(b, cx - half, y, half * 2, 5);
        if (k) { b.Plat(cx - half - 4, y + 1, 5); b.Plat(cx + half - 1, y + 1, 5); }
    }
    Shaft(b, cx - 3, g - 48, floor - 1, 6);
    // Pharaoh's chamber and side rooms.
    b.Clear(cx - 14, g - 21, 28, 6); b.Plat(cx - 12, g - 17, 6); b.Plat(cx + 6, g - 17, 6);
    // Crypts: two levels of tunnels.
    Tunnel(b, 3, floor - 1, 110, 5); Tunnel(b, 10, floor - 9, 98, 5);
    for (int x : {12, 32, 74, 100}) Shaft(b, x, g, floor - 1, 5);
    for (int x : {22, 66, 88}) { b.Fill(x, floor - 3, 3, 3); b.Fill(x + 4, floor - 11, 2, 2); }
    b.Pad(26, floor - 1); b.Pad(84, floor - 1);
    // Temple with columns, seen from the centre.
    for (int x : {97, 106}) { b.Fill(x, g - 14, 2, 10); b.Plat(x - 3, g - 4, 8); b.Plat(x - 3, g - 8, 8); }
    b.Fill(93, g - 16, 20, 2); b.Plat(100, g - 16, 5); b.Plat(100, g - 12, 5);
    b.Plat(91, g - 20, 9); b.Plat(103, g - 24, 10); b.Plat(92, g - 28, 10);
    b.Pad(92, g - 1); b.Pad(3, g - 1);
    Scatter(b, 41, 2, 118, 8, g - 20, 82);
    b.Mirror();
    // Obelisk between both pyramids.
    b.Fill(118, g - 44, 4, 41); b.Plat(112, g - 4, 16);
    for (int y = g - 8, i = 0; y > g - 48; y -= 4, ++i) b.Plat(i % 2 ? 112 : 122, y, 6);
    b.Plat(116, g - 48, 8);
    return Grow(b, 80, 18, 18, Place::Desert, 407, "Tumba del Faraón", "Dos pirámides sobre sus criptas", Theme::Desert, 116);
}

Arena SkyIslands() {
    Builder b(244, 124);
    const int floor = b.h - 2;
    auto island = [&](int x, int y, int w, int deep) {
        for (int i = 0; i < deep; ++i) { const int in = i * i / 3 + (i > 0); if (w - in * 2 > 1) b.Fill(x + in, y + i, w - in * 2, 1); }
    };
    // Cloud sea at the bottom, with vents that throw you back up.
    for (int x : {14, 38, 62, 86, 110}) { b.Fill(x, floor - 4, 14, 4); b.Pad(x + 6, floor - 5); b.Pad(x + 19, floor - 1); }
    island(4, floor - 18, 34, 7); island(50, floor - 22, 30, 7); island(94, floor - 17, 26, 6);
    island(20, floor - 40, 40, 9); island(74, floor - 44, 34, 8);
    island(3, floor - 64, 26, 7); island(42, floor - 68, 36, 9); island(92, floor - 70, 28, 7);
    island(18, floor - 90, 30, 7); island(66, floor - 94, 30, 7);
    // Houses and a windmill on the islands.
    b.Building(28, floor - 40 - 16, 16, 16); b.Building(84, floor - 44 - 12, 14, 12);
    b.Building(52, floor - 68 - 16, 16, 16); b.Building(8, floor - 18 - 12, 14, 12);
    for (int x : {33, 58, 77, 104}) b.Pad(x, floor - 23 + (x == 33 ? 4 : x == 104 ? 5 : x == 77 ? 0 : 0));
    b.Pad(24, floor - 41); b.Pad(100, floor - 45); b.Pad(74, floor - 69); b.Pad(6, floor - 65);
    Scatter(b, 77, 2, 120, 8, floor - 8, 88);
    b.Mirror();
    b.Fill(117, floor - 56, 10, 2);
    for (int y = floor - 4, i = 0; y > floor - 112; y -= 4, ++i) if (b.rows[y][118] == '.' && b.rows[y][125] == '.') b.Plat(i % 2 ? 115 : 122, y, 7);
    return Grow(b, 76, 10, 0, Place::Clouds, 408, "Islas del Cielo", "Un archipiélago sobre las nubes", Theme::Sky, 60);
}

Arena HauntedManor() {
    Builder b(232, 110);
    const int floor = b.h - 2, g = floor - 14;
    b.Fill(1, g, b.w - 2, 14);
    // Catacombs.
    Tunnel(b, 4, floor - 1, 112, 6);
    for (int x : {10, 34, 60, 88}) Shaft(b, x, g, floor - 1, 5);
    for (int x : {22, 48, 74, 102}) { b.Fill(x, floor - 4, 4, 4); b.Plat(x - 5, floor - 4, 4); }
    b.Fill(24, floor - 7, 1, 1);
    b.Pad(28, floor - 1); b.Pad(80, floor - 1);
    // Watch tower, wall and the manor with its three wings.
    b.Building(6, g - 44, 16, 44); b.Building(30, g - 24, 24, 24);
    b.Building(58, g - 40, 28, 40); b.Building(90, g - 60, 18, 60);
    // Pointed roofs.
    for (int i = 0; i < 6; ++i) { b.Fill(60 + i * 2, g - 41 - i, 24 - i * 4, 1); b.Fill(92 + i, g - 61 - i, 14 - i * 2, 1); }
    b.Clear(70, g - 46, 4, 7); b.Plat(70, g - 40, 4); b.Plat(69, g - 44, 6);
    b.Clear(97, g - 66, 4, 7); b.Plat(97, g - 60, 4); b.Plat(96, g - 64, 6);
    // Interior walls with doors, so rooms feel separate.
    for (int y = g - 8; y > g - 40; y -= 8) { b.Fill(72, y - 7, 1, 4); b.Fill(42, y > g - 24 ? y - 7 : 0, y > g - 24 ? 1 : 0, 4); }
    b.Pad(25, g - 1); b.Pad(56, g - 1); b.Pad(88, g - 1); b.Pad(36, g - 25);
    Scatter(b, 13, 2, 114, 8, g - 4, 80);
    b.Mirror();
    // Hanging bridge and the bell between both manors.
    for (int y = g - 4, i = 0; y > g - 76; y -= 4, ++i) if (b.rows[y][112] == '.' && b.rows[y][119] == '.') b.Plat(i % 2 ? 109 : 116, y, 7);
    b.Fill(114, g - 36, 4, 3);
    return Grow(b, 80, 18, 14, Place::Graves, 409, "Mansión Embrujada", "Salones, torres y catacumbas", Theme::Haunted, 28);
}

Arena CandyKingdom() {
    Builder b(248, 104);
    const int floor = b.h - 2;
    // Chocolate rivers between cake hills.
    b.Fill(1, floor - 3, 122, 3);
    for (int x : {30, 74}) { b.Clear(x, floor - 3, 14, 3); b.Fill(x, floor - 1, 14, 1, '~'); b.Plat(x + 4, floor - 5, 6); }
    // Layer cake: wide tiers with halls inside.
    for (int i = 0; i < 5; ++i) b.Fill(2 + i * 2, floor - 3 - 8 * (i + 1), 26 - i * 4, 8);
    for (int i = 0; i < 5; ++i) {
        const int x = 2 + i * 2, w = 26 - i * 4, y = floor - 4 - 8 * i;
        Tunnel(b, x + (i ? 1 : 0), y, w - (i ? 1 : 0), 5);
        b.Plat(x + w, y + 1, 4); if (i < 4) b.Plat(x + w - 2, y - 3, 6);
    }
    Shaft(b, 13, floor - 43, floor - 8, 4);
    // Candy towers joined by bridges.
    b.Building(46, floor - 3 - 28, 18, 28); b.Building(92, floor - 3 - 44, 20, 44);
    for (int i = 0; i < 5; ++i) b.Fill(94 + i * 2, floor - 48 - i, 16 - i * 4, 1);
    b.Clear(100, floor - 52, 4, 6); b.Plat(100, floor - 47, 4); b.Plat(99, floor - 51, 6);
    // Giant lollipops: a stick and a round top.
    for (int x : {70, 34}) {
        const int top = x == 70 ? floor - 40 : floor - 30;
        for (int y = floor - 7; y > top + 8; y -= 4) b.Plat(x + ((floor - y) / 4 % 2 ? 2 : -5), y, 6);
        for (int dy = -5; dy <= 5; ++dy) for (int dx = -7; dx <= 7; ++dx) if (dx * dx * 25 + dy * dy * 49 <= 25 * 49) b.Fill(x + 1 + dx, top + dy, 1, 1);
    }
    b.Pad(29, floor - 4); b.Pad(45, floor - 4); b.Pad(66, floor - 4); b.Pad(90, floor - 4); b.Pad(118, floor - 4);
    Scatter(b, 23, 2, 122, 8, floor - 11, 84);
    b.Mirror();
    b.Fill(119, floor - 24, 10, 2); b.Fill(121, floor - 60, 6, 2);
    for (int y = floor - 7, i = 0; y > floor - 92; y -= 4, ++i) if (b.rows[y][118] == '.' && b.rows[y][127] == '.') b.Plat(i % 2 ? 116 : 125, y, 7);
    return Grow(b, 72, 24, 3, Place::Sweets, 410, "Reino de Dulce", "Pasteles y ríos de chocolate", Theme::Candy, 48);
}

// The inside of a gigantic ship: low corridors on twelve decks, never more than
// four tiles high, joined by hatches. Crates and bulkheads give cover everywhere.
Arena Mothership(int kDecks = 18, int kSections = 7) {
    constexpr int kPitch = 6, kSection = 26;
    Builder b(kSections * kSection * 2 + 4, kDecks * kPitch + 8);
    Rng rng(4242);
    const int floor = b.h - 2, half = b.w / 2;
    b.Fill(0, 0, b.w, b.h);
    auto level = [&](int section, int deck) { return floor - 2 - deck * kPitch - (section % 2 ? 2 : 0); };  // neighbours sit two tiles apart
    for (int s = 0; s < kSections; ++s) for (int d = 0; d < kDecks; ++d) b.Clear(2 + s * kSection, level(s, d) - 4, kSection - 2, 4);
    // Doors between sections. A few stay shut, so the way is sometimes up or down.
    for (int s = 0; s + 1 < kSections; ++s) for (int d = 0; d < kDecks; ++d) {
        const int x = (s + 1) * kSection, a = level(s, d), c = level(s + 1, d);
        if (rng.Chance(.28f)) continue;
        b.Clear(x, std::max(a, c) - 4, 2, std::min(a, c) - std::max(a, c) + 4);
    }
    for (int s = 0; s < kSections; ++s) {
        const int x0 = 2 + s * kSection;
        for (int d = 0; d < kDecks; ++d) {
            const int y = level(s, d);
            const int hatch = x0 + (d % 2 ? 3 : 16) + rng.Range(0, 2), under = d ? x0 + (d % 2 ? 16 : 3) : -20;
            auto open = [&](int x, int len) { return (x + len <= hatch - 1 || x > hatch + 5) && (x + len <= under - 1 || x > under + 5); };
            if (d + 1 < kDecks) {  // hatch to the deck above, with a step to reach it
                b.Clear(hatch, y - kPitch, 5, 2); b.Plat(hatch, y - kPitch, 5); b.Plat(hatch + 1, y - 3, 3);
            }
            for (int x = x0 + 1; x < x0 + kSection - 5;) {
                if (!open(x, 3)) { ++x; continue; }
                switch (rng.Range(0, 5)) {
                    case 0: b.Fill(x, y - 2, 2, 2); break;                                // tall crate
                    case 1: b.Fill(x, y - 1, 3, 1); b.Fill(x + 1, y - 2, 1, 1); break;     // pile
                    case 2: b.Fill(x, y - 4, 1, 1); b.Fill(x, y - 1, 1, 1); break;         // half open bulkhead
                    case 3: b.Fill(x, y - 4, 5, 1); break;                                // lower ceiling
                    case 4: b.Fill(x, y - 4, 2, 2); break;                                // duct hanging from above
                    default: b.Fill(x, y - 1, 1, 1); b.Fill(x + 2, y - 2, 1, 2); break;    // low wall and tall wall
                }
                x += rng.Range(5, 7);
            }
        }
    }
    b.Mirror();
    // Spine of the ship: the elevator that crosses every deck, a step every three tiles.
    for (int d = 0; d < kDecks; ++d) b.Clear(half - 3, level(kSections - 1, d) - 4, 6, 4);
    b.Clear(half - 3, level(kSections - 1, kDecks - 1) - 4, 6, kPitch * (kDecks - 1) + 4);
    for (int y = level(kSections - 1, 0) - 3, k = 0; y > level(kSections - 1, kDecks - 1) - 2; y -= 3, ++k) b.Plat(half - 3 + (k % 2 ? 0 : 2), y, 4);
    // Coolant leaks under the lowest deck.
    for (int x = 22; x < half - 50; x += 52) { b.Fill(x, level(0, 0), 2, 1, '~'); b.Fill(b.w - 2 - x, level(0, 0), 2, 1, '~'); }
    return Finish(b, "Nave Nodriza", "Túneles bajos y mucha cobertura", Theme::Ship, 10, {half - 80, b.h - 80, 160, 80});
}

}  // namespace

namespace {
// Tiny arenas for one against one and two against two: little more than a screen,
// the same on both sides, with a high place in the middle worth fighting for.
void AddSmall(std::vector<Arena>& arenas) {
    {
        Builder b(54, 26); const int f = b.h - 2;
        b.Fill(1, f - 4, 7, 4); b.Plat(8, f - 4, 5); b.Plat(12, f - 8, 7); b.Plat(3, f - 12, 8); b.Fill(17, f - 2, 3, 2); b.Plat(17, f - 13, 5); b.Pad(14, f - 1);
        b.Mirror(); b.Plat(23, f - 4, 8); b.Fill(24, f - 9, 6, 1); b.Plat(22, f - 17, 10);
        arenas.push_back(Finish(b, "Patio Romano", "Columnas y un balcón al centro", Theme::Colosseum, 10));
    }
    {
        Builder b(58, 28); const int f = b.h - 2;
        b.Building(4, f - 12, 13, 12); b.Plat(18, f - 4, 6); b.Plat(20, f - 8, 5); b.Plat(18, f - 12, 6); b.Plat(6, f - 16, 8); b.Pad(20, f - 1);
        b.Mirror(); b.Fill(26, f - 3, 6, 1); b.Plat(26, f - 11, 6); b.Plat(24, f - 16, 10);
        arenas.push_back(Finish(b, "Azotea Neón", "Dos edificios frente a frente", Theme::Neon, 20));
    }
    {
        Builder b(52, 28); const int f = b.h - 2;
        for (int i = 0; i < 4; ++i) b.Fill(14 + i * 3, f - 2 * (i + 1), 3, 2 * (i + 1));
        b.Fill(17, f - 3, 9, 3); b.Clear(18, f - 3, 8, 3); b.Clear(14, f - 3, 4, 3); b.Fill(14, f - 4, 3, 1);
        b.Plat(3, f - 4, 7); b.Plat(8, f - 8, 5); b.Plat(2, f - 12, 7); b.Plat(12, f - 13, 6); b.Pad(6, f - 1);
        b.Mirror(); b.Plat(22, f - 12, 8); b.Plat(21, f - 17, 10);
        arenas.push_back(Finish(b, "Templo Chico", "Una pirámide con pasaje abajo", Theme::Jungle, 10));
    }
    {
        Builder b(56, 26); const int f = b.h - 2;
        b.Fill(1, f - 3, 10, 3); b.Fill(11, f - 1, 7, 1); b.Fill(22, f, 6, 1, '~'); b.Plat(12, f - 5, 6); b.Plat(3, f - 8, 7); b.Plat(12, f - 10, 6); b.Plat(5, f - 14, 7); b.Pad(15, f - 2);
        b.Mirror(); b.Plat(23, f - 4, 10); b.Fill(25, f - 9, 6, 1); b.Plat(23, f - 14, 10);
        arenas.push_back(Finish(b, "Caldera", "Lava al centro: no te caigas", Theme::Volcano, 8));
    }
    {
        Builder b(60, 24); const int f = b.h - 2;
        b.Fill(12, f - 6, 2, 3); b.Fill(1, f - 6, 7, 1); b.Plat(8, f - 6, 4); b.Plat(14, f - 6, 7); b.Plat(2, f - 11, 8); b.Fill(14, f - 12, 6, 1); b.Plat(20, f - 12, 4); b.Fill(18, f - 1, 3, 1); b.Pad(10, f - 1); b.Plat(3, f - 3, 5);
        b.Mirror(); b.Plat(26, f - 4, 8); b.Fill(27, f - 9, 6, 1); b.Plat(24, f - 16, 12);
        arenas.push_back(Finish(b, "Cápsula", "Dos pisos con mucha cobertura", Theme::Orbital, 10));
    }
}
}  // namespace

// The arena of a ranked match: the one everybody knows is the centre of a world
// more than twice as large, made of the same things.
Arena Giant(const Arena& a, int index) {
    constexpr struct { Place place; int ground; } kinds[kBigArenas] = {{Place::Rome, 0}, {Place::City, 0}, {Place::Jungle, 0}, {Place::Rocks, 0}, {Place::Peaks, 0}, {Place::Station, 0}, {Place::Desert, 18}, {Place::Clouds, 0}, {Place::Graves, 14}, {Place::Sweets, 3}, {Place::Station, 0},
        {Place::Harbor, 0}, {Place::Clock, 0}, {Place::Farm, 10}, {Place::Crystal, 0}, {Place::Circus, 0}, {Place::Castle, 18}, {Place::Rail, 10}, {Place::Lab, 18}, {Place::Reef, 0}, {Place::Dojo, 10}};
    if (index < 0 || index >= kBigArenas) return a;
    Arena big;
    if (a.theme == Theme::Ship) big = Mothership(30, 11);
    else if (a.theme == Theme::Crystal) big = CrystalCaves(600, 192);
    else {
        Builder core(world::MapWidth(a.map), world::MapHeight(a.map)); core.rows = a.map.rows;
        big = Grow(core, (616 - core.w) / 2, 192 - core.h, kinds[index].ground, kinds[index].place, 9001u + static_cast<uint32_t>(index) * 37, a.map.name.c_str(), a.tagline.c_str(), a.theme, 20);
    }
    big.heart = {};
    AddGiantSteps(big, index);
    return big;
}

std::vector<Arena> BuildArenas() {
    std::vector<Arena> arenas;
    arenas.push_back(GoldenColosseum());
    arenas.push_back(NeonCity());
    arenas.push_back(JungleTemple());
    arenas.push_back(VolcanoForge());
    arenas.push_back(FrozenPeaks());
    arenas.push_back(OrbitalStation());
    arenas.push_back(PharaohTomb());
    arenas.push_back(SkyIslands());
    arenas.push_back(HauntedManor());
    arenas.push_back(CandyKingdom());
    arenas.push_back(Mothership());
    AddWorlds(arenas);
    AddLedges(arenas); AddRests(arenas);
    AddSmall(arenas);
    return arenas;
}

void NavGraph::Build(const world::Map& map) {
    w_ = world::MapWidth(map); h_ = world::MapHeight(map);
    grid_.assign(static_cast<size_t>(w_) * h_, -1);
    cells_.clear(); links_.clear(); main_.clear();
    auto solid = [&](int x, int y) { return world::IsSolid(map, x, y); };
    auto lava = [&](int x, int y) { return world::TileAt(map, x, y) == '~'; };
    auto floorAt = [&](int x, int y) { return solid(x, y) || world::IsPlatform(map, x, y); };
    for (int y = 1; y < h_ - 1; ++y) for (int x = 1; x < w_ - 1; ++x) {
        if (solid(x, y) || lava(x, y) || lava(x, y + 1)) continue;
        if (!floorAt(x, y + 1) && !world::IsLadder(map, x, y)) continue;
        grid_[y * w_ + x] = static_cast<int>(cells_.size());
        cells_.push_back({x, y});
    }
    const int n = NodeCount();
    links_.assign(n, {}); back_.assign(n, {});
    auto fallFrom = [&](int x, int y) {
        for (; y < h_ && !solid(x, y); ++y) { if (lava(x, y)) return -1; if (Index(x, y) >= 0) return Index(x, y); }
        return -1;
    };
    auto columnFree = [&](int x, int from, int to) {
        for (int y = std::min(from, to); y <= std::max(from, to); ++y) if (solid(x, y)) return false;
        return true;
    };
    auto rowFree = [&](int y, int from, int to) {
        for (int x = std::min(from, to); x <= std::max(from, to); ++x) if (solid(x, y)) return false;
        return true;
    };
    for (int i = 0; i < n; ++i) {
        const auto c = cells_[i];
        std::vector<Link>& out = links_[i];
        auto add = [&](int to, Move move) {
            if (to < 0 || to == i) return;
            for (const Link& l : out) if (l.to == to) return;
            out.push_back({to, move});
        };
        for (int d : {-1, 1}) {
            if (solid(c.x + d, c.y)) continue;
            const int side = Index(c.x + d, c.y);
            add(side >= 0 ? side : fallFrom(c.x + d, c.y), Move::Walk);
        }
        if (world::IsPlatform(map, c.x, c.y + 1)) add(fallFrom(c.x, c.y + 1), Move::Drop);
        if (world::IsLadder(map, c.x, c.y)) { add(Index(c.x, c.y - 1), Move::Climb); add(Index(c.x, c.y + 1), Move::Climb); }
        const bool pad = world::TileAt(map, c.x, c.y) == 'J';
        for (int up = -3; up <= (pad ? 13 : 6); ++up) {
            const int reach = pad ? 6 : up >= 6 ? 2 : up >= 5 ? 3 : up >= 3 ? 5 : 6;
            for (int dx = -reach; dx <= reach; ++dx) {
                const int to = Index(c.x + dx, c.y - up);
                if (to < 0 || (up == 0 && std::abs(dx) < 2) || (up <= 0 && dx == 0)) continue;
                const int ty = c.y - up;
                if (up == 0) {  // no hopping where there is a floor all the way
                    bool gap = false; for (int x = c.x; x != c.x + dx && !gap; x += dx > 0 ? 1 : -1) gap = Index(x, c.y) < 0 && !(solid(x, c.y + 1) || world::IsPlatform(map, x, c.y + 1));
                    if (!gap) continue;
                }
                bool caught = false;  // some other floor would stop the fall before getting there
                for (int y = std::min(c.y, ty); y <= ty && !caught; ++y) caught = world::IsPlatform(map, c.x + dx, y);
                if (up <= 0) for (int x = c.x; x != c.x + dx && !caught; x += dx > 0 ? 1 : -1) for (int y = c.y - 2; y <= c.y && !caught; ++y) caught = world::IsPlatform(map, x, y);  // even the smallest jump would end on it
                if (caught) continue;
                // Either rise first and then move across, or arc one tile above both ends.
                const int crest = std::min(c.y, ty) - (up < 6 ? 1 : 0);
                const bool clear = columnFree(c.x, c.y, crest) && rowFree(crest, c.x, c.x + dx) && columnFree(c.x + dx, crest, ty);
                const bool low = columnFree(c.x, c.y, ty) && rowFree(ty, c.x, c.x + dx);
                if (clear || (up > 0 && low)) add(to, pad && up > 6 ? Move::Pad : Move::Jump);
            }
        }
    }
    for (int i = 0; i < n; ++i) for (const Link& l : links_[i]) back_[l.to].push_back(i);

    // Largest area where any two places reach each other: forward and backward
    // floods from a few seeds, keeping the best intersection.
    std::vector<char> taken(n, 0);
    for (int seed = 0; seed < n; ++seed) {
        if (taken[seed]) continue;
        std::vector<char> fwd(n, 0), bwd(n, 0);
        std::vector<int> stack{seed}; fwd[seed] = 1;
        while (!stack.empty()) { int v = stack.back(); stack.pop_back(); for (const Link& l : links_[v]) if (!fwd[l.to]) { fwd[l.to] = 1; stack.push_back(l.to); } }
        stack.push_back(seed); bwd[seed] = 1;
        while (!stack.empty()) { int v = stack.back(); stack.pop_back(); for (int p : back_[v]) if (!bwd[p]) { bwd[p] = 1; stack.push_back(p); } }
        std::vector<int> area;
        for (int v = 0; v < n; ++v) if (fwd[v] && bwd[v]) { taken[v] = 1; area.push_back(v); }
        if (area.size() > main_.size()) main_ = std::move(area);
        if (static_cast<int>(main_.size()) * 2 > n) break;
    }
}

int NavGraph::NodeAt(const world::Map& map, Vector2 center) const {
    const int x = static_cast<int>(center.x) / cfg::TILE;
    for (int y = static_cast<int>(center.y) / cfg::TILE; y < h_; ++y) {
        if (Index(x, y) >= 0) return Index(x, y);
        if (world::IsSolid(map, x, y)) break;
    }
    // Standing on the very edge of a floor: the centre is already past it.
    const int y = static_cast<int>(center.y) / cfg::TILE;
    if (Index(x - 1, y) >= 0) return Index(x - 1, y);
    return Index(x + 1, y);
}

void NavGraph::RouteTo(int target, std::vector<int>& next) const {
    next.assign(cells_.size(), -1);
    if (target < 0 || target >= NodeCount()) return;
    std::vector<int> queue{target};
    next[target] = target;
    for (size_t i = 0; i < queue.size(); ++i)
        for (int p : back_[queue[i]]) if (next[p] < 0) { next[p] = queue[i]; queue.push_back(p); }
}

std::vector<Vector2> NavGraph::SpreadPoints(int count, Rng& rng, const std::vector<Vector2>& avoid) const {
    std::vector<Vector2> points;
    if (main_.empty()) return points;
    std::vector<int> options;
    for (int node : main_) {
        const auto c = cells_[node];
        // Prefer real floors: not a ladder or a pad, with room on both sides.
        if (Index(c.x - 1, c.y) >= 0 && Index(c.x + 1, c.y) >= 0) options.push_back(node);
    }
    if (options.empty()) options = main_;
    std::vector<int> best(options.size(), INT_MAX);
    auto lower = [&](int x, int y) {
        for (size_t i = 0; i < options.size(); ++i) {
            const auto c = cells_[options[i]];
            best[i] = std::min(best[i], (c.x - x) * (c.x - x) + (c.y - y) * (c.y - y));
        }
    };
    for (const Vector2& p : avoid) lower(static_cast<int>(p.x) / cfg::TILE, static_cast<int>(p.y) / cfg::TILE);
    for (int k = 0; k < count; ++k) {
        // Best of a random sample: evenly spread, but different on every seed.
        int pick = -1;
        for (int t = 0; t < 24; ++t) {
            const int i = rng.Range(0, static_cast<int>(options.size()) - 1);
            if (pick < 0 || best[i] > best[pick]) pick = i;
        }
        const auto c = cells_[options[pick]];
        points.push_back({c.x * cfg::TILE + 8.0f, c.y * cfg::TILE + 8.0f});
        lower(c.x, c.y);
    }
    return points;
}

}  // namespace ac::royale

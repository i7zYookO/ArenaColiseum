// What each world looks like: palette, tiles, decorations and the three layers behind.
#include "royale/ArtKit.h"

#include <algorithm>
#include <array>

namespace ac::royale {
namespace {
const Palette kPalettes[kThemeCount] = {
    {{196, 150, 98, 255}, {170, 124, 80, 255}, {126, 86, 62, 255}, {226, 186, 124, 255}, {250, 224, 164, 255}, {190, 52, 56, 255}, {150, 92, 52, 255}, {214, 172, 84, 255}},
    {{52, 54, 86, 255}, {42, 42, 70, 255}, {28, 26, 50, 255}, {74, 78, 122, 255}, {76, 232, 236, 255}, {246, 74, 168, 255}, {84, 88, 136, 255}, {76, 232, 236, 255}},
    {{124, 124, 104, 255}, {102, 104, 88, 255}, {66, 74, 64, 255}, {84, 158, 70, 255}, {146, 208, 86, 255}, {232, 178, 62, 255}, {128, 88, 50, 255}, {176, 150, 82, 255}},
    {{86, 68, 78, 255}, {68, 52, 64, 255}, {44, 32, 44, 255}, {122, 96, 100, 255}, {176, 136, 126, 255}, {255, 122, 44, 255}, {96, 90, 104, 255}, {190, 120, 70, 255}},
    {{126, 168, 212, 255}, {100, 142, 194, 255}, {68, 100, 156, 255}, {232, 244, 255, 255}, {255, 255, 255, 255}, {130, 236, 255, 255}, {134, 104, 82, 255}, {190, 226, 250, 255}},
    {{128, 136, 160, 255}, {106, 114, 140, 255}, {66, 72, 98, 255}, {182, 190, 210, 255}, {232, 238, 250, 255}, {255, 176, 54, 255}, {150, 158, 182, 255}, {96, 206, 255, 255}},
    {{222, 180, 112, 255}, {200, 154, 92, 255}, {146, 102, 66, 255}, {240, 208, 138, 255}, {255, 236, 178, 255}, {40, 150, 168, 255}, {168, 104, 56, 255}, {240, 190, 70, 255}},
    {{226, 230, 246, 255}, {196, 204, 230, 255}, {142, 152, 194, 255}, {112, 200, 120, 255}, {178, 238, 142, 255}, {255, 196, 84, 255}, {196, 150, 96, 255}, {246, 210, 104, 255}},
    {{88, 80, 116, 255}, {68, 60, 94, 255}, {40, 34, 62, 255}, {104, 112, 96, 255}, {150, 166, 118, 255}, {146, 240, 110, 255}, {96, 66, 72, 255}, {150, 140, 170, 255}},
    {{250, 176, 200, 255}, {236, 142, 178, 255}, {170, 84, 130, 255}, {255, 240, 246, 255}, {255, 255, 255, 255}, {96, 214, 214, 255}, {132, 78, 58, 255}, {255, 236, 246, 255}},
    {{92, 104, 118, 255}, {70, 80, 94, 255}, {36, 42, 56, 255}, {148, 164, 174, 255}, {216, 234, 238, 255}, {70, 230, 214, 255}, {186, 118, 48, 255}, {255, 160, 66, 255}},
    // Harbor, Clock, Farm, Crystal, Circus, Castle, Rail, Lab, Reef, Dojo
    {{178, 122, 76, 255}, {148, 98, 62, 255}, {92, 58, 48, 255}, {214, 178, 118, 255}, {246, 222, 160, 255}, {48, 170, 176, 255}, {168, 112, 66, 255}, {224, 186, 96, 255}},
    {{170, 108, 74, 255}, {138, 82, 62, 255}, {82, 46, 48, 255}, {206, 156, 84, 255}, {252, 214, 122, 255}, {94, 206, 190, 255}, {158, 116, 62, 255}, {236, 190, 92, 255}},
    {{150, 102, 66, 255}, {122, 80, 54, 255}, {80, 52, 44, 255}, {112, 178, 66, 255}, {178, 226, 98, 255}, {214, 62, 52, 255}, {186, 130, 74, 255}, {226, 226, 214, 255}},
    {{92, 74, 146, 255}, {72, 56, 122, 255}, {42, 32, 82, 255}, {132, 104, 196, 255}, {204, 176, 255, 255}, {112, 240, 246, 255}, {118, 90, 170, 255}, {238, 150, 250, 255}},
    {{206, 60, 70, 255}, {174, 42, 60, 255}, {104, 24, 52, 255}, {250, 212, 104, 255}, {255, 242, 176, 255}, {70, 150, 240, 255}, {232, 178, 72, 255}, {250, 202, 84, 255}},
    {{146, 152, 174, 255}, {120, 126, 150, 255}, {74, 78, 104, 255}, {176, 182, 200, 255}, {222, 228, 240, 255}, {64, 96, 196, 255}, {132, 88, 58, 255}, {240, 196, 88, 255}},
    {{150, 96, 70, 255}, {120, 76, 62, 255}, {66, 46, 48, 255}, {172, 140, 116, 255}, {224, 192, 154, 255}, {238, 172, 58, 255}, {120, 116, 126, 255}, {206, 122, 70, 255}},
    {{214, 222, 232, 255}, {188, 198, 214, 255}, {112, 124, 150, 255}, {236, 242, 250, 255}, {255, 255, 255, 255}, {104, 240, 130, 255}, {140, 154, 184, 255}, {104, 230, 220, 255}},
    {{54, 132, 150, 255}, {42, 106, 132, 255}, {24, 62, 92, 255}, {240, 134, 128, 255}, {255, 190, 168, 255}, {255, 214, 110, 255}, {196, 150, 110, 255}, {120, 230, 220, 255}},
    {{104, 72, 74, 255}, {84, 56, 62, 255}, {48, 32, 42, 255}, {182, 62, 62, 255}, {244, 118, 92, 255}, {250, 196, 84, 255}, {176, 54, 54, 255}, {238, 188, 92, 255}}};
// How the ground of each world is built.
enum class Build { Blocks, Rock, Panels, Cake, Planks, Bricks, Tent };
Build StyleOf(Theme t) {
    switch (t) {
        case Theme::Colosseum: case Theme::Jungle: case Theme::Desert: case Theme::Sky: case Theme::Haunted: case Theme::Castle: return Build::Blocks;
        case Theme::Candy: return Build::Cake;
        case Theme::Neon: case Theme::Orbital: case Theme::Ship: case Theme::Lab: case Theme::Rail: return Build::Panels;
        case Theme::Harbor: case Theme::Farm: case Theme::Dojo: return Build::Planks;
        case Theme::Clock: return Build::Bricks;
        case Theme::Circus: return Build::Tent;
        default: return Build::Rock;
    }
}
bool Leafy(Theme t) { return t == Theme::Jungle || t == Theme::Ice || t == Theme::Candy || t == Theme::Sky || t == Theme::Farm || t == Theme::Reef; }
}  // namespace
const Palette& ThemePalette(Theme t) { return kPalettes[static_cast<int>(t)]; }
bool Metal(Theme t) { return t == Theme::Neon || t == Theme::Orbital || t == Theme::Ship || t == Theme::Lab || t == Theme::Rail; }
SkyLook ThemeSky(Theme t) {
    static const Color sky[kThemeCount][3] = {{{92, 98, 168, 255}, {250, 178, 124, 255}, {255, 226, 170, 255}}, {{18, 12, 46, 255}, {92, 38, 116, 255}, {150, 200, 255, 255}},
        {{120, 200, 206, 255}, {214, 236, 190, 255}, {210, 255, 160, 255}}, {{32, 14, 34, 255}, {146, 44, 42, 255}, {255, 150, 70, 255}},
        {{24, 36, 92, 255}, {128, 176, 226, 255}, {240, 250, 255, 255}}, {{8, 8, 24, 255}, {30, 30, 66, 255}, {170, 200, 255, 255}},
        {{74, 128, 196, 255}, {255, 214, 146, 255}, {255, 232, 170, 255}}, {{70, 140, 236, 255}, {198, 232, 255, 255}, {255, 255, 255, 255}},
        {{16, 14, 40, 255}, {70, 58, 104, 255}, {160, 255, 140, 255}}, {{134, 178, 250, 255}, {255, 206, 228, 255}, {255, 255, 255, 255}},
        {{12, 8, 30, 255}, {52, 26, 66, 255}, {150, 230, 224, 255}},
        {{66, 156, 206, 255}, {252, 232, 190, 255}, {255, 250, 220, 255}}, {{44, 38, 78, 255}, {214, 138, 96, 255}, {255, 214, 140, 255}},
        {{96, 178, 240, 255}, {236, 246, 214, 255}, {250, 240, 160, 255}}, {{14, 10, 40, 255}, {62, 38, 116, 255}, {190, 220, 255, 255}},
        {{34, 26, 78, 255}, {196, 92, 128, 255}, {255, 226, 130, 255}}, {{84, 124, 196, 255}, {222, 222, 226, 255}, {240, 236, 220, 255}},
        {{92, 88, 122, 255}, {240, 172, 116, 255}, {230, 196, 160, 255}}, {{16, 34, 50, 255}, {48, 96, 110, 255}, {170, 255, 190, 255}},
        {{10, 44, 96, 255}, {42, 148, 176, 255}, {180, 244, 255, 255}}, {{70, 50, 104, 255}, {250, 168, 150, 255}, {255, 190, 206, 255}}};
    const Color* c = sky[static_cast<int>(t)];
    auto look = [&](Color a, Color b, Color light) { return SkyLook{c[0], c[1], c[2], a, b, light}; };
    switch (t) {
        case Theme::Neon: case Theme::Orbital: case Theme::Ship: case Theme::Haunted: case Theme::Lab: return look({90, 230, 110, 255}, {28, 130, 84, 255}, {214, 255, 170, 255});
        case Theme::Ice: case Theme::Harbor: case Theme::Castle: case Theme::Dojo: return look({120, 214, 255, 255}, {50, 110, 200, 255}, {236, 252, 255, 255});
        case Theme::Candy: return look({140, 80, 52, 255}, {88, 46, 36, 255}, {214, 156, 110, 255});
        case Theme::Farm: return look({140, 104, 66, 255}, {88, 62, 48, 255}, {196, 158, 104, 255});       // mud
        case Theme::Crystal: return look({214, 110, 255, 255}, {110, 40, 180, 255}, {250, 214, 255, 255});
        case Theme::Reef: return look({110, 255, 214, 255}, {30, 150, 150, 255}, {226, 255, 244, 255});
        default: return look({255, 118, 36, 255}, {196, 44, 32, 255}, {255, 224, 110, 255});
    }
}
Image BuildTiles(Theme theme) {
    const int t = static_cast<int>(theme);
    const Palette& p = kPalettes[t];
    const Build style = StyleOf(theme);
    Image img = GenImageColor(16 * TcCount, 16, BLANK);
    for (int v = 0; v < 4; ++v) {
        const int ox = v * 16;
        for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) {
            Color c = p.b;
            const float n = Noise(x, y, v * 7 + t);
            if (style == Build::Planks) {                                      // long boards with their grain
                const int row = y / 5, by = y % 5, seam = (row * 7 + v * 5) % 16;
                c = by == 4 || y == 15 ? p.c : x == seam ? Shade(p.c, .08f) : by == 0 ? p.a : p.b;
                if (by == 2 && Noise(x / 4, y + v * 9, t) > .6f) c = Shade(p.b, -.14f);
                if ((x == (seam + 2) % 16 || x == (seam + 14) % 16) && by == 2) c = p.metal;
                if (theme == Theme::Harbor && v == 2 && std::abs(x - 8) + std::abs(y - 8) < 5) c = std::abs(x - 8) + std::abs(y - 8) < 3 ? Color{34, 60, 86, 255} : p.metal;  // porthole
                if (theme == Theme::Dojo && v == 3 && y > 2 && y < 13 && x > 2 && x < 14) c = x % 5 == 3 || y == 7 ? p.c : Color{246, 236, 212, 255};                      // paper window
                if (theme == Theme::Farm && v == 3 && (x == y || x == 15 - y)) c = {236, 228, 214, 255};
            } else if (style == Build::Bricks) {
                const int row = y / 4, bx = (x + (row % 2 ? 4 : 0)) % 8, by = y % 4;
                c = bx == 0 || by == 3 ? p.c : by == 0 ? p.a : Noise((x + (row % 2 ? 4 : 0)) / 8 + v * 3, row, t) > .7f ? Shade(p.b, -.14f) : p.b;
                if (v >= 2) { const float d = std::sqrt((x - 7.5f) * (x - 7.5f) + (y - 7.5f) * (y - 7.5f)), a = std::atan2(y - 7.5f, x - 7.5f); const float edge = v == 2 ? 6 + (std::fmod(a + 7, .785f) < .4f ? 1.2f : 0) : 4 + (std::fmod(a + 7, 1.047f) < .5f ? 1.2f : 0); if (d < edge) c = d < 1.8f ? p.c : d < 3 ? Shade(p.metal, -.4f) : y < 7 ? p.metal : Shade(p.metal, -.2f); }
            } else if (style == Build::Tent) {                                 // canvas with stripes and stars
                const bool light = ((x + v * 4) / 4) % 2; c = light ? Color{250, 236, 214, 255} : p.b;
                if ((x + v * 4) % 4 == 3) c = Shade(c, -.16f);
                if (y == 15) c = p.c;
                if (v == 3) { const int a = std::abs(x - 8), b = std::abs(y - 7); if (a + b < 5 || (a < 2 && b < 6) || (b < 2 && a < 6)) c = p.metal; }
            } else if (style == Build::Blocks) {        // stone blocks
                const int row = y / 8, shift = (row + v) % 2 ? 8 : 0, bx = (x + shift) % 16, by = y % 8;
                c = (bx < 1 || by == 7) ? p.c : by == 0 || bx == 1 ? p.a : p.b;
                if (by > 1 && by < 6 && n > .93f) c = Shade(p.b, -.15f);
                if (theme == Theme::Jungle && v == 2 && n > .6f && y < 9) c = Mix(c, p.top, .6f);
                if (theme == Theme::Desert && v == 3 && y > 1 && y < 7 && x > 4 && x < 11) c = (x + y) % 3 == 0 || y == 2 ? Mix(p.accent, p.b, .35f) : p.c;  // glyphs
                if (theme == Theme::Haunted && v == 2 && std::abs(x - 8 - y / 4) < 1) c = p.c;
                if (theme == Theme::Castle && v == 2 && y > 1 && y < 7 && n > .72f) c = Mix({96, 140, 84, 255}, c, .3f);
                if (theme == Theme::Castle && v == 3 && x > 5 && x < 11 && y > 2 && y < 14) c = y == 3 || x == 6 ? p.c : Color{38, 38, 62, 255};  // arrow slit
            } else if (style == Build::Cake) {                               // sponge cake with cream and sprinkles
                c = y % 8 == 7 ? p.c : y % 8 == 6 ? Shade(p.a, .5f) : n > .9f ? p.a : p.b;
                if (v == 1 && (x * 3 + y * 5) % 23 == 0) c = p.accent;
                if (v == 2 && (x * 5 + y * 3) % 19 == 0) c = {255, 226, 110, 255};
                if (v == 3 && (x - 8) * (x - 8) + (y - 3) * (y - 3) < 8) c = {214, 52, 84, 255};
            } else if (style == Build::Panels) {     // bolted panels
                const bool edge = x == 0 || y == 15, light = x == 1 || y == 0;
                c = edge ? p.c : light ? p.a : p.b;
                if ((x == 3 || x == 13) && (y == 3 || y == 12)) c = p.a;
                if (v == 1 && y >= 6 && y <= 9 && x > 3 && x < 13) c = y % 2 ? p.c : p.a;
                if (v == 2 && theme == Theme::Neon && (x == 8 || (y == 8 && x > 8))) c = Mix(p.accent, p.b, .45f);
                if (theme == Theme::Ship) {  // hull plates with vents, cables and hazard stripes
                    if (v == 0 && (x == 8 || y == 8) && !edge && !light) c = Shade(p.b, -.18f);
                    if (v == 2 && x > 4 && x < 12 && y > 3 && y < 13) c = y % 3 == 0 ? p.c : Shade(p.b, .12f);
                    if (v == 3 && y > 5 && y < 9 && !edge) c = y == 7 ? p.accent : p.c;
                }
                if (theme == Theme::Rail) { if (n > .84f) c = Mix(c, {214, 112, 56, 255}, .5f); if (v == 3 && y > 5 && y < 10) c = ((x + y) / 3) % 2 ? p.accent : p.c; }
                if (theme == Theme::Lab) { if ((x == 3 || x == 13) && (y == 3 || y == 12)) c = p.b; if (v == 2 && x > 3 && x < 13 && y > 3 && y < 12) c = y == 4 ? p.c : (x * 3 + y) % 7 == 0 ? p.accent : Color{34, 62, 76, 255}; if (v == 3 && y == 8) c = p.accent; }
                if (v == 3 && theme == Theme::Orbital && y > 10 && y < 14) c = ((x + y) / 3) % 2 ? p.accent : p.c;
            } else {                                                          // rough rock or ice
                const float big = Noise((x + v * 5) / 4, (y + v * 3) / 3, t + v);
                c = big > .66f ? p.a : big < .28f ? Mix(p.b, p.c, .6f) : p.b;
                if (n > .95f) c = p.a;
                if (theme == Theme::Volcano && v == 3 && (x == 7 + (y / 3) % 2 || (y == 8 && x > 7 && x < 13))) c = Mix(p.accent, p.b, .25f);
                if (theme == Theme::Ice && (x + y + v * 5) % 16 == 0 && big > .4f) c = Shade(p.a, .4f);
                if (theme == Theme::Crystal && v >= 2) { const int cx = v == 2 ? 6 : 10, a = std::abs(x - cx), b = std::abs(y - 8); if (a * 2 + b < 7) c = x < cx ? Shade(v == 2 ? p.accent : p.metal, .35f) : v == 2 ? p.accent : p.metal; else if (a * 2 + b < 9) c = p.c; }
                if (theme == Theme::Reef && v == 1 && n > .86f) c = p.top;
                if (theme == Theme::Reef && v == 3 && (x - 8) * (x - 8) + (y - 8) * (y - 8) < 14) c = (x + y) % 3 == 0 ? Shade(p.topLight, -.2f) : p.topLight;  // shell
            }
            Put(img, ox + x, y, c);
        }
        // Walkable surface, drawn over the fill
        const int sx = (TcTop + v) * 16;
        for (int x = 0; x < 16; ++x) {
            const int depth = Metal(theme) ? 2 : 3 + static_cast<int>(Noise(x / 2, v, 40 + t) * (Leafy(theme) ? 5 : 2));
            for (int y = 0; y < depth; ++y) Put(img, sx + x, y, y == 0 ? p.topLight : p.top);
            Put(img, sx + x, depth, Mix(p.c, p.b, .3f));
        }
        if (theme == Theme::Jungle || theme == Theme::Farm) for (int i = 0; i < 3; ++i) Put(img, sx + (v * 5 + i * 6) % 16, 0, Shade(p.topLight, .35f));
    }
    // One-way platform
    const int px = TcPlatform * 16;
    if (Metal(theme)) {
        Box(img, px, 0, 16, 1, p.topLight); Box(img, px, 1, 16, 3, p.platform); Box(img, px, 4, 16, 1, p.c);
        for (int x = 2; x < 16; x += 6) Box(img, px + x, 2, 3, 1, p.accent);
    } else {
        Box(img, px, 0, 16, 1, Shade(p.platform, theme == Theme::Ice ? .85f : .4f)); Box(img, px, 1, 16, 3, p.platform); Box(img, px, 4, 16, 1, Shade(p.platform, -.45f));
        Box(img, px + 7, 1, 1, 3, Shade(p.platform, -.4f)); Box(img, px + 15, 1, 1, 3, Shade(p.platform, -.4f));
        Box(img, px + 2, 5, 2, 2, Shade(p.platform, -.3f)); Box(img, px + 11, 5, 2, 2, Shade(p.platform, -.3f));
    }
    // Ladder
    const int lx = TcLadder * 16;
    const Color rail = Shade(p.metal, -.15f), rung = Shade(p.metal, .2f);
    Box(img, lx + 2, 0, 2, 16, rail); Box(img, lx + 12, 0, 2, 16, rail);
    for (int y = 2; y < 16; y += 5) { Box(img, lx + 3, y, 10, 1, rung); Box(img, lx + 3, y + 1, 10, 1, Shade(rail, -.35f)); }
    // Launch pad, two frames
    for (int f = 0; f < 2; ++f) {
        const int jx = (TcPad + f) * 16;
        Box(img, jx + 1, 13, 14, 3, {74, 78, 104, 255}); Box(img, jx + 1, 13, 14, 1, {146, 152, 180, 255});
        Box(img, jx + 3, 11 - f, 10, 2, {255, 206, 72, 255}); Box(img, jx + 3, 11 - f, 10, 1, {255, 240, 170, 255});
        for (int i = 0; i < 3; ++i) { Put(img, jx + 7 - i, 5 + i - f * 2, {255, 230, 120, 255}); Put(img, jx + 8 + i, 5 + i - f * 2, {255, 230, 120, 255}); }
        Outline(img, jx, 0, 16, 16);
    }
    // Small decorations that stand on floors (0-3) or hang from ceilings (4-7)
    auto D = [&](int i) { return (TcDecor + i) * 16; };
    switch (theme) {
        case Theme::Colosseum:
            Box(img, D(0) + 5, 6, 6, 10, p.a); Box(img, D(0) + 4, 5, 8, 2, p.topLight); Box(img, D(0) + 7, 7, 1, 9, p.c); Box(img, D(0) + 4, 14, 8, 2, p.topLight);
            Box(img, D(1) + 6, 7, 4, 9, {110, 72, 48, 255}); Box(img, D(1) + 5, 3, 6, 4, {255, 150, 46, 255}); Box(img, D(1) + 6, 1, 3, 4, {255, 226, 120, 255});
            Box(img, D(2) + 4, 8, 8, 8, {182, 104, 66, 255}); Box(img, D(2) + 5, 6, 6, 2, {214, 136, 88, 255}); Box(img, D(2) + 4, 11, 8, 1, p.c);
            Box(img, D(4) + 3, 0, 10, 12, p.accent); Box(img, D(4) + 3, 0, 10, 1, p.metal); Box(img, D(4) + 6, 3, 4, 5, p.metal); Box(img, D(4) + 5, 12, 2, 2, p.accent); Box(img, D(4) + 9, 12, 2, 2, p.accent);
            break;
        case Theme::Neon:
            Box(img, D(0) + 7, 4, 2, 12, p.a); Box(img, D(0) + 4, 2, 8, 3, p.topLight);
            Box(img, D(1) + 3, 5, 10, 11, p.c); Box(img, D(1) + 4, 6, 8, 5, p.accent); Box(img, D(1) + 5, 7, 4, 1, WHITE); Box(img, D(1) + 5, 13, 6, 1, p.topLight);
            Box(img, D(2) + 4, 9, 9, 7, {70, 72, 104, 255}); Box(img, D(2) + 3, 8, 11, 2, {104, 108, 150, 255});
            Box(img, D(4) + 3, 0, 1, 4, p.a); Box(img, D(4) + 12, 0, 1, 4, p.a); Box(img, D(4) + 2, 4, 12, 7, p.c); Box(img, D(4) + 3, 5, 10, 5, p.accent); Box(img, D(4) + 5, 7, 6, 1, WHITE);
            break;
        case Theme::Jungle:
            for (int i = 0; i < 7; ++i) { Put(img, D(0) + 8 - i, 15 - i + i * i / 9, p.top); Put(img, D(0) + 8 + i, 14 - i + i * i / 8, p.topLight); Put(img, D(0) + 8, 15 - i, p.top); }
            Box(img, D(1) + 6, 9, 4, 7, {226, 214, 188, 255}); Box(img, D(1) + 3, 6, 10, 4, {212, 66, 60, 255}); Put(img, D(1) + 5, 7, WHITE); Put(img, D(1) + 9, 8, WHITE);
            Box(img, D(2) + 7, 8, 1, 8, p.top); Box(img, D(2) + 5, 5, 5, 4, {238, 112, 184, 255}); Box(img, D(2) + 7, 6, 1, 2, {255, 232, 120, 255});
            for (int i = 0; i < 15; ++i) { Box(img, D(4) + 7 + (i / 3) % 2, i, 1, 1, p.top); if (i % 3 == 1) Box(img, D(4) + 5 + (i / 3 % 2) * 4, i, 2, 2, p.topLight); }
            break;
        case Theme::Volcano:
            for (int i = 0; i < 9; ++i) Box(img, D(0) + 8 - i / 3, 7 + i, 1 + i / 2, 1, i < 3 ? p.topLight : p.a);
            Box(img, D(1) + 4, 12, 8, 4, p.c); Box(img, D(1) + 5, 11, 5, 2, p.accent); Box(img, D(1) + 6, 9, 2, 2, {255, 220, 110, 255});
            Box(img, D(2) + 5, 7, 6, 9, {104, 92, 110, 255}); Box(img, D(2) + 4, 6, 8, 2, {150, 132, 142, 255}); Box(img, D(2) + 6, 10, 4, 3, p.accent);
            for (int i = 0; i < 9; ++i) Box(img, D(4) + 6 + i / 3, 0 + i, 5 - i / 2, 1, i < 3 ? p.a : p.b);
            break;
        case Theme::Ice:
            for (int i = 0; i < 11; ++i) { Box(img, D(0) + 8 - i / 3, 5 + i, 1 + i / 2, 1, p.accent); Put(img, D(0) + 8, 5 + i, WHITE); }
            for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) Box(img, D(1) + 8 - j - i / 2, 3 + i * 3 + j, 1 + j * 2 + i / 2 * 2, 1, j == 0 ? WHITE : Color{58, 124, 118, 255});
            Box(img, D(2) + 4, 11, 9, 5, WHITE); Box(img, D(2) + 6, 9, 5, 2, WHITE); Box(img, D(2) + 4, 14, 9, 2, p.a);
            for (int k = 0; k < 4; ++k) for (int i = 0; i < 9 - k * 2; ++i) Box(img, D(4) + 2 + k * 4, i, i < 3 ? 2 : 1, 1, i < 3 ? WHITE : p.accent);
            break;
        case Theme::Orbital:
            Box(img, D(0) + 3, 6, 10, 10, {92, 100, 128, 255}); Box(img, D(0) + 4, 7, 8, 4, {60, 214, 160, 255}); Box(img, D(0) + 5, 12, 2, 2, p.accent); Box(img, D(0) + 9, 12, 2, 2, {230, 80, 80, 255});
            Box(img, D(1) + 4, 5, 8, 11, p.accent); Box(img, D(1) + 4, 8, 8, 2, WHITE); Box(img, D(1) + 5, 4, 6, 1, p.topLight);
            Box(img, D(2) + 7, 3, 2, 13, p.a); Box(img, D(2) + 6, 1, 4, 3, {240, 80, 80, 255});
            Box(img, D(4) + 2, 0, 3, 9, p.a); Box(img, D(4) + 9, 0, 3, 12, p.b); Box(img, D(4) + 2, 7, 10, 2, p.topLight); Box(img, D(4) + 6, 9, 3, 3, {110, 240, 255, 255});
            break;
        case Theme::Ship:
            Box(img, D(0) + 2, 5, 12, 11, {96, 84, 62, 255}); Box(img, D(0) + 2, 5, 12, 1, {168, 146, 100, 255}); Box(img, D(0) + 2, 10, 12, 1, {60, 50, 40, 255}); Box(img, D(0) + 6, 7, 4, 2, p.metal); Box(img, D(0) + 6, 12, 4, 2, p.accent);
            Box(img, D(1) + 4, 3, 8, 13, {52, 62, 82, 255}); Box(img, D(1) + 5, 5, 6, 8, {40, 150, 150, 255}); Box(img, D(1) + 6, 6, 1, 6, {150, 255, 240, 255}); Box(img, D(1) + 8, 8, 2, 2, {150, 255, 240, 255}); Box(img, D(1) + 4, 3, 8, 1, p.topLight);
            Box(img, D(2) + 3, 9, 10, 7, {60, 68, 86, 255}); Box(img, D(2) + 2, 7, 12, 3, p.a); Box(img, D(2) + 4, 11, 2, 1, p.accent); Box(img, D(2) + 7, 11, 2, 1, p.metal); Box(img, D(2) + 10, 11, 2, 1, {240, 80, 80, 255});
            Box(img, D(4) + 4, 0, 8, 2, p.a); Box(img, D(4) + 5, 2, 6, 3, p.metal); Box(img, D(4) + 6, 5, 4, 1, {255, 226, 160, 255});
            break;
        case Theme::Desert:
            Box(img, D(0) + 7, 4, 4, 12, {74, 150, 84, 255}); Box(img, D(0) + 3, 7, 2, 5, {74, 150, 84, 255}); Box(img, D(0) + 3, 11, 5, 2, {74, 150, 84, 255}); Box(img, D(0) + 12, 5, 2, 5, {104, 180, 98, 255}); Box(img, D(0) + 11, 9, 3, 2, {104, 180, 98, 255}); Box(img, D(0) + 8, 4, 1, 12, {134, 206, 116, 255});
            Box(img, D(1) + 4, 7, 8, 9, {196, 110, 64, 255}); Box(img, D(1) + 6, 5, 4, 2, {196, 110, 64, 255}); Box(img, D(1) + 5, 4, 6, 1, p.metal); Box(img, D(1) + 4, 10, 8, 2, p.accent);
            Box(img, D(2) + 4, 8, 8, 8, p.metal); Box(img, D(2) + 5, 5, 6, 5, p.metal); Box(img, D(2) + 4, 5, 1, 8, p.accent); Box(img, D(2) + 11, 5, 1, 8, p.accent); Box(img, D(2) + 6, 7, 1, 1, kOutline); Box(img, D(2) + 9, 7, 1, 1, kOutline);
            Box(img, D(4) + 4, 0, 8, 10, p.accent); Box(img, D(4) + 4, 3, 8, 2, p.metal); Box(img, D(4) + 6, 10, 4, 2, p.accent); Box(img, D(4) + 7, 6, 2, 2, p.metal);
            break;
        case Theme::Sky:
            Box(img, D(0) + 7, 9, 2, 7, {150, 104, 66, 255}); Box(img, D(0) + 3, 3, 10, 6, p.top); Box(img, D(0) + 5, 1, 6, 2, p.topLight); Box(img, D(0) + 4, 4, 3, 1, p.topLight);
            Box(img, D(1) + 7, 10, 1, 6, p.top); Box(img, D(1) + 5, 7, 5, 3, {255, 236, 120, 255}); Box(img, D(1) + 7, 8, 1, 1, {240, 140, 60, 255}); Box(img, D(1) + 12, 12, 1, 4, p.top); Box(img, D(1) + 11, 10, 3, 2, {240, 130, 180, 255});
            Box(img, D(2) + 7, 2, 1, 14, {150, 104, 66, 255}); Box(img, D(2) + 8, 2, 6, 5, {236, 86, 96, 255}); Box(img, D(2) + 8, 4, 6, 1, WHITE);
            for (int i = 0; i < 12; ++i) { Put(img, D(4) + 5 + (i / 3) % 2, i, p.top); if (i < 8) Put(img, D(4) + 10 - (i / 2) % 2, i, p.topLight); }
            break;
        case Theme::Haunted:
            Box(img, D(0) + 4, 6, 8, 10, {138, 138, 158, 255}); Box(img, D(0) + 5, 5, 6, 1, {170, 170, 190, 255}); Box(img, D(0) + 7, 8, 2, 5, p.c); Box(img, D(0) + 6, 9, 4, 1, p.c);
            Box(img, D(1) + 3, 9, 10, 6, {236, 128, 46, 255}); Box(img, D(1) + 7, 7, 2, 2, {92, 140, 70, 255}); Box(img, D(1) + 5, 10, 2, 2, {255, 232, 120, 255}); Box(img, D(1) + 9, 10, 2, 2, {255, 232, 120, 255}); Box(img, D(1) + 6, 13, 4, 1, {255, 232, 120, 255});
            Box(img, D(2) + 7, 6, 2, 10, {112, 104, 126, 255}); Box(img, D(2) + 4, 5, 8, 1, {112, 104, 126, 255}); for (int i : {4, 7, 11}) { Box(img, D(2) + i, 2, 2, 3, {240, 236, 214, 255}); Put(img, D(2) + i, 1, {190, 255, 130, 255}); }
            for (int i = 0; i < 8; ++i) { Put(img, D(4) + i * 2, i, {200, 200, 220, 255}); Put(img, D(4) + 15 - i, i, {200, 200, 220, 255}); Put(img, D(4) + 8, i + 2, {160, 160, 184, 255}); }
            break;
        case Theme::Candy:
            Box(img, D(0) + 7, 8, 2, 8, WHITE); Box(img, D(0) + 4, 2, 8, 7, {240, 70, 110, 255}); Box(img, D(0) + 6, 4, 4, 3, {255, 190, 210, 255}); Box(img, D(0) + 7, 5, 2, 1, {240, 70, 110, 255});
            Box(img, D(1) + 5, 8, 6, 8, {190, 128, 78, 255}); Box(img, D(1) + 4, 5, 8, 4, {255, 240, 246, 255}); Box(img, D(1) + 6, 3, 4, 2, {255, 240, 246, 255}); Box(img, D(1) + 7, 1, 2, 2, {214, 52, 84, 255});
            for (int i = 0; i < 12; ++i) Box(img, D(2) + 6, 4 + i, 2, 1, i % 4 < 2 ? WHITE : Color{226, 50, 70, 255}); Box(img, D(2) + 7, 3, 4, 2, WHITE); Box(img, D(2) + 10, 4, 2, 3, {226, 50, 70, 255});
            for (int i = 0; i < 16; ++i) Box(img, D(4) + i, 0, 1, 3 + (i * 5 % 7), {120, 66, 50, 255});
            break;
        case Theme::Harbor:
            Box(img, D(0) + 3, 6, 10, 10, {150, 96, 58, 255}); Box(img, D(0) + 2, 8, 12, 6, {168, 112, 66, 255}); Box(img, D(0) + 2, 8, 12, 1, {86, 88, 108, 255}); Box(img, D(0) + 2, 13, 12, 1, {86, 88, 108, 255}); Box(img, D(0) + 4, 6, 8, 1, {206, 156, 96, 255});
            Box(img, D(1) + 7, 3, 2, 12, {120, 126, 150, 255}); Box(img, D(1) + 5, 2, 6, 2, {120, 126, 150, 255}); Box(img, D(1) + 5, 5, 6, 1, {120, 126, 150, 255}); for (int i = 0; i < 5; ++i) { Box(img, D(1) + 7 - i, 14 - i / 2, 1, 2, {150, 158, 182, 255}); Box(img, D(1) + 8 + i, 14 - i / 2, 1, 2, {150, 158, 182, 255}); }
            Box(img, D(2) + 3, 11, 10, 5, {46, 44, 60, 255}); Box(img, D(2) + 5, 6, 9, 5, {64, 62, 84, 255}); Box(img, D(2) + 12, 5, 2, 7, {92, 92, 118, 255}); Box(img, D(2) + 4, 13, 3, 3, {140, 88, 52, 255});
            for (int i = 0; i < 4; ++i) for (int x = 0; x < 16; x += 4) { Put(img, D(4) + (x + i * 2) % 16, i * 3, {206, 186, 146, 255}); Put(img, D(4) + (x + i * 2 + 1) % 16, i * 3 + 1, {206, 186, 146, 255}); Put(img, D(4) + (x + i * 2 + 2) % 16, i * 3 + 2, {176, 152, 112, 255}); }
            break;
        case Theme::Clock:
            Disc(img, D(0) + 8.0f, 10, 5.5f, 5.5f, p.metal); Disc(img, D(0) + 8.0f, 10, 4, 4, {250, 240, 216, 255}); Box(img, D(0) + 8, 7, 1, 4, kOutline); Box(img, D(0) + 8, 10, 3, 1, kOutline); Box(img, D(0) + 4, 3, 3, 2, p.metal); Box(img, D(0) + 10, 3, 3, 2, p.metal);
            for (int k = 0; k < 8; ++k) { const float a = k * .785f; Disc(img, D(1) + 8 + 5 * std::cos(a), 10 + 5 * std::sin(a), 1.4f, 1.4f, p.metal); } Disc(img, D(1) + 8.0f, 10, 4.6f, 4.6f, Shade(p.metal, -.15f)); Disc(img, D(1) + 8.0f, 10, 1.6f, 1.6f, p.c);
            Box(img, D(2) + 5, 5, 6, 11, {130, 80, 54, 255}); Box(img, D(2) + 4, 4, 8, 2, p.metal); Box(img, D(2) + 7, 8, 2, 5, {250, 230, 170, 255}); Box(img, D(2) + 4, 15, 8, 1, p.metal);
            Box(img, D(4) + 7, 0, 1, 10, p.metal); Disc(img, D(4) + 7.0f, 11, 3, 3, p.metal); Put(img, D(4) + 6, 10, {255, 246, 200, 255});
            break;
        case Theme::Farm:
            Box(img, D(0) + 2, 8, 13, 8, {232, 190, 84, 255}); for (int i = 0; i < 13; i += 3) Box(img, D(0) + 2 + i, 9, 1, 6, {196, 146, 56, 255}); Box(img, D(0) + 5, 8, 1, 8, {168, 84, 60, 255}); Box(img, D(0) + 11, 8, 1, 8, {168, 84, 60, 255});
            Box(img, D(1) + 7, 5, 2, 11, {92, 160, 62, 255}); Disc(img, D(1) + 7.5f, 4, 4, 4, {250, 202, 60, 255}); Disc(img, D(1) + 7.5f, 4, 1.8f, 1.8f, {110, 66, 40, 255}); Box(img, D(1) + 9, 10, 3, 2, {112, 184, 72, 255});
            Box(img, D(2) + 2, 6, 2, 10, {240, 236, 226, 255}); Box(img, D(2) + 11, 6, 2, 10, {240, 236, 226, 255}); Box(img, D(2) + 0, 8, 16, 2, {250, 248, 240, 255}); Box(img, D(2) + 0, 12, 16, 2, {226, 222, 210, 255});
            for (int k = 0; k < 3; ++k) { Box(img, D(4) + 3 + k * 4, 0, 1, 4, {160, 120, 70, 255}); Disc(img, D(4) + 3.0f + k * 4, 6, 1.6f, 3, k == 1 ? Color{250, 202, 60, 255} : Color{226, 90, 50, 255}); }
            break;
        case Theme::Crystal:
            for (int k = 0; k < 3; ++k) { const int h = 13 - std::abs(k - 1) * 5, cx = D(0) + 4 + k * 4; for (int y = 0; y < h; ++y) { const int w = y < 3 ? y / 2 : 1; Box(img, cx - w, 16 - h + y, w * 2 + 1, 1, k == 1 ? p.accent : Shade(p.accent, -.22f)); Put(img, cx - w, 16 - h + y, WHITE); } }
            for (int k = 0; k < 2; ++k) { const int h = 11 - k * 4, cx = D(1) + 6 + k * 5; for (int y = 0; y < h; ++y) { Box(img, cx - 1, 16 - h + y, y < 2 ? 1 : 3, 1, p.metal); Put(img, cx - 1, 16 - h + y, {255, 226, 255, 255}); } }
            Box(img, D(2) + 6, 9, 3, 7, {226, 222, 250, 255}); Disc(img, D(2) + 7.5f, 8, 5.5f, 3.4f, {90, 210, 226, 255}); Put(img, D(2) + 5, 7, WHITE); Put(img, D(2) + 9, 8, WHITE);
            for (int k = 0; k < 3; ++k) for (int i = 0; i < 11 - k * 3; ++i) { Box(img, D(4) + 3 + k * 5, i, i < 6 ? 2 : 1, 1, k % 2 ? p.metal : p.accent); Put(img, D(4) + 3 + k * 5, i, WHITE); }
            break;
        case Theme::Circus:
            Disc(img, D(0) + 8.0f, 10, 6, 6, {70, 150, 240, 255}); Box(img, D(0) + 2, 9, 12, 3, {250, 236, 214, 255}); Disc(img, D(0) + 6.0f, 7, 1.4f, 1.4f, WHITE);
            Box(img, D(1) + 3, 9, 10, 7, {206, 60, 70, 255}); Box(img, D(1) + 3, 9, 10, 1, p.metal); Box(img, D(1) + 3, 15, 10, 1, p.metal); for (int i = 0; i < 10; i += 4) Box(img, D(1) + 3 + i, 10, 2, 5, {250, 236, 214, 255});
            Box(img, D(2) + 7, 8, 1, 8, {220, 220, 232, 255}); Disc(img, D(2) + 5.0f, 4, 2.6f, 3.4f, {250, 90, 120, 255}); Disc(img, D(2) + 10.0f, 5, 2.6f, 3.4f, {112, 206, 100, 255}); Put(img, D(2) + 4, 3, WHITE); Put(img, D(2) + 9, 4, WHITE);
            for (int k = 0; k < 4; ++k) for (int y = 0; y < 6; ++y) Box(img, D(4) + k * 4 + y / 3, 1 + y, std::max(1, 4 - y / 3 * 2), 1, k % 2 ? Color{70, 150, 240, 255} : p.metal); Box(img, D(4), 0, 16, 1, {250, 236, 214, 255});
            break;
        case Theme::Castle:
            Box(img, D(0) + 6, 3, 5, 8, {150, 158, 182, 255}); Box(img, D(0) + 7, 1, 3, 3, {178, 186, 206, 255}); Box(img, D(0) + 7, 2, 3, 1, kOutline); Box(img, D(0) + 6, 11, 2, 5, {118, 126, 152, 255}); Box(img, D(0) + 9, 11, 2, 5, {118, 126, 152, 255}); Box(img, D(0) + 13, 1, 1, 15, {150, 104, 66, 255}); Box(img, D(0) + 12, 0, 3, 3, {220, 224, 236, 255});
            Box(img, D(1) + 6, 7, 4, 9, {110, 72, 48, 255}); Box(img, D(1) + 5, 3, 6, 4, {255, 150, 46, 255}); Box(img, D(1) + 6, 1, 3, 4, {255, 226, 120, 255});
            Box(img, D(2) + 3, 4, 10, 8, p.accent); Box(img, D(2) + 5, 12, 6, 2, p.accent); Box(img, D(2) + 7, 14, 2, 2, p.accent); Box(img, D(2) + 7, 4, 2, 11, p.metal); Box(img, D(2) + 3, 7, 10, 2, p.metal);
            Box(img, D(4) + 3, 0, 10, 12, p.accent); Box(img, D(4) + 3, 0, 10, 1, p.metal); Box(img, D(4) + 6, 3, 4, 4, p.metal); Box(img, D(4) + 5, 12, 2, 2, p.accent); Box(img, D(4) + 9, 12, 2, 2, p.accent);
            break;
        case Theme::Rail:
            Disc(img, D(0) + 8.0f, 10, 6, 6, {92, 92, 112, 255}); Disc(img, D(0) + 8.0f, 10, 4.4f, 4.4f, {140, 84, 62, 255}); Box(img, D(0) + 3, 10, 11, 1, {92, 92, 112, 255}); Box(img, D(0) + 8, 5, 1, 11, {92, 92, 112, 255});
            Box(img, D(1) + 7, 2, 2, 14, {92, 92, 112, 255}); Box(img, D(1) + 5, 1, 6, 8, {44, 42, 58, 255}); Disc(img, D(1) + 7.5f, 3, 1.5f, 1.5f, {240, 80, 70, 255}); Disc(img, D(1) + 7.5f, 7, 1.5f, 1.5f, {90, 150, 90, 255});
            Box(img, D(2) + 3, 10, 11, 6, {60, 52, 60, 255}); for (int i = 0; i < 9; ++i) Box(img, D(2) + 3 + (i * 5) % 10, 8 + i % 3, 2, 2, {42, 38, 50, 255});
            for (int i = 0; i < 12; ++i) Put(img, D(4) + 8 + (i % 4 < 2), i, {150, 150, 170, 255}); Box(img, D(4) + 6, 12, 6, 2, p.metal);
            break;
        case Theme::Lab:
            Box(img, D(0) + 4, 2, 8, 12, {60, 190, 130, 255}); Box(img, D(0) + 4, 2, 2, 12, {170, 250, 200, 255}); Box(img, D(0) + 3, 1, 10, 2, p.platform); Box(img, D(0) + 3, 13, 10, 3, p.platform); Disc(img, D(0) + 8.5f, 8, 2, 2.4f, {226, 250, 190, 255});
            Box(img, D(1) + 3, 5, 10, 8, p.c); Box(img, D(1) + 4, 6, 8, 5, {34, 62, 76, 255}); Box(img, D(1) + 5, 7, 4, 1, p.accent); Box(img, D(1) + 5, 9, 6, 1, p.accent); Box(img, D(1) + 7, 13, 2, 3, p.c);
            Box(img, D(2) + 3, 6, 10, 10, {250, 202, 60, 255}); Box(img, D(2) + 3, 6, 10, 1, {255, 236, 150, 255}); Disc(img, D(2) + 8.0f, 11, 3, 3, {40, 36, 52, 255}); Disc(img, D(2) + 8.0f, 11, 1, 1, {250, 202, 60, 255});
            Box(img, D(4) + 2, 0, 12, 2, p.c); Box(img, D(4) + 3, 2, 10, 2, {214, 255, 226, 255});
            break;
        case Theme::Reef:
            for (int k = 0; k < 4; ++k) { const int h = 6 + k * 5 % 8; for (int i = 0; i < h; ++i) Box(img, D(0) + 3 + k * 3 + (i / 2) % 2, 15 - i, 2, 1, k % 2 ? Color{90, 210, 130, 255} : Color{46, 160, 110, 255}); }
            Box(img, D(1) + 7, 8, 3, 8, p.top); Box(img, D(1) + 3, 5, 2, 7, p.top); Box(img, D(1) + 3, 10, 5, 2, p.top); Box(img, D(1) + 11, 3, 2, 8, p.topLight); Box(img, D(1) + 9, 9, 4, 2, p.topLight); Box(img, D(1) + 7, 5, 2, 4, p.topLight);
            Disc(img, D(2) + 8.0f, 11, 6, 5, {250, 214, 226, 255}); Box(img, D(2) + 2, 12, 13, 2, {214, 130, 168, 255}); Disc(img, D(2) + 8.0f, 12, 1.8f, 1.8f, WHITE);
            for (int k = 0; k < 4; ++k) for (int i = 0; i < 6 + k * 3 % 7; ++i) Put(img, D(4) + 2 + k * 4 + (i / 2) % 2, i, k % 2 ? p.metal : p.topLight);
            break;
        case Theme::Dojo:
            Box(img, D(0) + 4, 13, 8, 3, {150, 150, 164, 255}); Box(img, D(0) + 6, 8, 4, 5, {250, 214, 120, 255}); Box(img, D(0) + 3, 6, 10, 2, {128, 128, 146, 255}); Box(img, D(0) + 5, 5, 6, 1, {150, 150, 164, 255}); Box(img, D(0) + 7, 3, 2, 2, {150, 150, 164, 255});
            for (int k = 0; k < 3; ++k) { Box(img, D(1) + 3 + k * 4, 2 + k * 2, 2, 14 - k * 2, {104, 170, 84, 255}); for (int y = 5; y < 16; y += 4) Box(img, D(1) + 3 + k * 4, y + k, 2, 1, {60, 118, 62, 255}); } Box(img, D(1) + 5, 5, 3, 1, {140, 204, 104, 255});
            Box(img, D(2) + 7, 6, 2, 10, {112, 72, 58, 255}); Box(img, D(2) + 5, 14, 6, 2, {70, 110, 150, 255}); Disc(img, D(2) + 5.0f, 5, 3.4f, 2.6f, {250, 170, 196, 255}); Disc(img, D(2) + 11.0f, 4, 3.4f, 2.8f, {255, 206, 220, 255});
            Box(img, D(4) + 7, 0, 2, 2, kOutline); Disc(img, D(4) + 8.0f, 6, 4.6f, 4.6f, {226, 60, 56, 255}); Box(img, D(4) + 4, 6, 9, 1, {250, 140, 90, 255}); Box(img, D(4) + 6, 10, 4, 1, p.metal); Box(img, D(4) + 7, 11, 1, 3, p.metal);
            break;
    }
    for (int i = 0; i < 8; ++i) Outline(img, D(i), 0, 16, 16, Shade(p.c, -.55f));
    return img;
}

namespace {
constexpr int kLayerW = 480, kLayerH = 270;
// Repeating ridge used by hills and mountains.
float Ridge(int x, int seed, float rough) {
    float v = 0; const float a = static_cast<float>(x) / kLayerW * 2 * PI;
    for (int k = 1; k <= 7; ++k) v += std::sin(a * k * (1 + (seed + k) % 3) + seed * 1.7f * k) / k * (k > 3 ? rough : 1);
    return v;
}

}  // namespace
Image BuildLayer(Theme theme, int layer) {
    Image img = GenImageColor(kLayerW, kLayerH, BLANK);
    const int seed = static_cast<int>(theme) * 10 + layer;
    auto rnd = [&, n = 0]() mutable { return Noise(++n, layer, seed); };
    auto hills = [&](float base, float amp, float rough, Color light, Color dark) {
        for (int x = 0; x < kLayerW; ++x) {
            const int top = static_cast<int>(base - Ridge(x, seed + 3, rough) * amp);
            for (int y = std::max(0, top); y < kLayerH; ++y) Put(img, x, y, y < top + 2 ? light : Mix(light, dark, std::min(1.0f, .25f + (y - top) / 110.0f)));
        }
    };
    auto stars = [&](int count, Color c) { for (int i = 0; i < count; ++i) { const int x = static_cast<int>(rnd() * kLayerW), y = static_cast<int>(rnd() * kLayerH * .8f); Put(img, x, y, ColorAlpha(c, .35f + rnd() * .65f)); if (rnd() > .92f) { Put(img, x + 1, y, c); Put(img, x, y + 1, c); } } };
    auto disc = [&](int cx, int cy, int r, Color a, Color b) { for (int y = -r; y <= r; ++y) for (int x = -r; x <= r; ++x) if (x * x + y * y <= r * r) Put(img, cx + x, cy + y, Mix(a, b, (x + y + r * 1.2f) / (2.4f * r))); };
    auto puff = [&](int cx, int cy, int size, Color c) { for (int k = 0; k < 5; ++k) { const float r = size * (.45f + rnd() * .5f), ox = (k - 2.0f) * size * .62f; for (int y = static_cast<int>(-r); y <= r * .45f; ++y) for (int x = static_cast<int>(-r); x <= r; ++x) if (x * x + y * y <= r * r) Put(img, ((cx + static_cast<int>(ox) + x) % kLayerW + kLayerW) % kLayerW, cy + y, y < -r * .4f ? Shade(c, .3f) : y > 0 ? Shade(c, -.07f) : c); } };
    auto gear = [&](int cx, int cy, int r, Color c) { for (int y = -r - 5; y <= r + 5; ++y) for (int x = -r - 5; x <= r + 5; ++x) { const float d = std::sqrt(static_cast<float>(x * x + y * y)), a = std::atan2(static_cast<float>(y), static_cast<float>(x)) + 7; const float edge = r + (std::fmod(a, 2 * PI / 12) < PI / 12 ? 4.0f : 0.0f); if (d > edge || (d > r * .55f && d < r * .78f && std::fmod(a, PI / 3) > .3f) || d < r * .16f) continue; Put(img, ((cx + x) % kLayerW + kLayerW) % kLayerW, cy + y, d > edge - 2 ? Shade(c, y < 0 ? .2f : -.2f) : c); } };
    auto shard = [&](int cx, int base, int h, int w, Color c, float lean) { for (int k = 0; k < h; ++k) { const int half = std::min(w, 1 + (h - k)) * (k > h - w ? 1 : 1), x0 = cx + static_cast<int>(lean * k); for (int x = -half; x <= half; ++x) Put(img, ((x0 + x) % kLayerW + kLayerW) % kLayerW, base - k, x < -half / 3 ? Shade(c, .28f) : x > half / 2 ? Shade(c, -.25f) : c); } };
    switch (theme) {
        case Theme::Colosseum:
            if (layer == 0) { disc(340, 96, 34, {255, 236, 176, 255}, {255, 206, 130, 255}); for (int i = 0; i < 9; ++i) { const int x = static_cast<int>(rnd() * 480), y = 40 + static_cast<int>(rnd() * 110), w = 30 + static_cast<int>(rnd() * 60); for (int k = 0; k < 4; ++k) for (int q = 0; q < w - k * 8; ++q) Put(img, (x + k * 5 + q) % kLayerW, y - k * 2, {255, 226, 190, 120}); } }
            if (layer == 1) hills(190, 14, .4f, {206, 132, 104, 255}, {166, 94, 92, 255});
            if (layer == 2) for (int f = 0; f < 3; ++f) for (int x = 0; x < kLayerW; ++x) {  // tiers of arches
                const int y0 = 96 + f * 58, bx = x % 40;
                for (int y = y0; y < y0 + 58; ++y) {
                    const int dy = y - y0; const float dx = std::fabs(bx - 20.0f);
                    const bool arch = dx < 11 && dy > 14 && (dy > 25 || std::sqrt(dx * dx + (dy - 25.0f) * (dy - 25.0f)) < 11);
                    if (f == 0 && x > 190 && x < 300 && y < y0 + 24 + static_cast<int>(Noise(x / 9, 1, 5) * 26)) continue;  // the broken wall
                    Put(img, x, y, arch ? Color{88, 46, 62, 255} : dy < 4 ? Color{196, 130, 98, 255} : bx < 2 ? Color{134, 78, 74, 255} : Color{158, 98, 84, 255});
                }
            }
            break;
        case Theme::Neon:
            if (layer == 0) { stars(90, {190, 200, 255, 255}); disc(110, 80, 40, {255, 120, 190, 255}, {120, 60, 170, 255}); for (int y = 80; y < 122; y += 6) Box(img, 60, y, 100, 1 + (y - 80) / 16, {40, 20, 70, 255}); }
            else for (int x = 0; x < kLayerW;) {
                const int w = 22 + static_cast<int>(rnd() * 34), h = (layer == 1 ? 90 : 60) + static_cast<int>(rnd() * (layer == 1 ? 90 : 110));
                const Color wall = layer == 1 ? Color{46, 32, 84, 255} : Color{28, 20, 56, 255};
                const Color lights[3] = {{255, 206, 120, 255}, {84, 230, 240, 255}, {250, 96, 190, 255}};
                const Color lit = lights[static_cast<int>(rnd() * 2.99f)];
                Box(img, x, kLayerH - h, w, h, wall); Box(img, x, kLayerH - h, w, 1, Shade(wall, .3f)); Box(img, x, kLayerH - h, 1, h, Shade(wall, .15f));
                for (int wy = kLayerH - h + 5; wy < kLayerH - 4; wy += 7) for (int wx = x + 4; wx < x + w - 4; wx += 6) if (rnd() > .58f) Box(img, wx, wy, 3, 3, ColorAlpha(Mix(wall, lit, layer == 1 ? .45f : .75f), 1));
                if (rnd() > .5f) Box(img, x + w / 2, kLayerH - h - 12, 1, 12, Shade(wall, .25f));
                x += w + (rnd() > .7f ? 6 : 0);
            }
            break;
        case Theme::Jungle:
            if (layer == 0) { disc(380, 70, 26, {255, 250, 210, 255}, {236, 246, 200, 255}); hills(170, 24, .3f, {112, 176, 156, 255}, {84, 146, 136, 255}); }
            if (layer == 1) { for (int k = 0; k < 9; ++k) Box(img, 150 + k * 9, 190 - k * 14, 180 - k * 18, 14, k % 2 ? Color{92, 124, 96, 255} : Color{104, 138, 104, 255}); Box(img, 226, 52, 28, 14, {104, 138, 104, 255}); Box(img, 236, 56, 8, 10, {44, 66, 62, 255}); for (int y = 66; y < 204; ++y) Box(img, 232, y, 16, 1, y % 4 < 2 ? Color{126, 158, 116, 255} : Color{86, 118, 90, 255}); hills(204, 12, .8f, {72, 128, 92, 255}, {52, 100, 80, 255}); }
            if (layer == 2) { for (int i = 0; i < 9; ++i) { const int x = i * 54 + static_cast<int>(rnd() * 20), w = 8 + static_cast<int>(rnd() * 8); Box(img, x, 0, w, kLayerH, {38, 66, 58, 255}); Box(img, x, 0, 2, kLayerH, {56, 88, 70, 255}); }
                for (int x = 0; x < kLayerW; ++x) { const int d = 26 + static_cast<int>(Ridge(x * 2 % kLayerW, 5, 1) * 9 + Noise(x / 3, 1, 8) * 10); Box(img, x, 0, 1, d, {42, 84, 62, 255}); Put(img, x, d, {76, 130, 80, 255}); } hills(236, 10, 1.4f, {44, 86, 62, 255}, {28, 58, 50, 255}); }
            break;
        case Theme::Volcano:
            if (layer == 0) { stars(40, {255, 170, 120, 255}); for (int x = 0; x < 260; ++x) { const float d = std::fabs(x - 130.0f); const int top = d < 22 ? 92 + static_cast<int>(3 * std::sin(x * 1.0f)) : static_cast<int>(92 + (d - 22) * 1.15f); for (int y = top; y < kLayerH; ++y) Put(img, 110 + x, y, Mix({84, 40, 56, 255}, {46, 24, 44, 255}, (y - top) / 90.0f)); if (d < 22) Box(img, 110 + x, top, 1, 4, {255, 140, 50, 255}); if (d < 3 || (x > 138 && x < 143)) for (int y = 94; y < 190; ++y) Put(img, 110 + x + static_cast<int>(4 * std::sin(y * .09f)), y, Mix({255, 170, 60, 255}, {190, 50, 40, 255}, (y - 94) / 96.0f)); } }
            if (layer == 1) hills(186, 22, 1.8f, {92, 44, 54, 255}, {52, 26, 40, 255});
            if (layer == 2) { hills(226, 16, 2.4f, {54, 32, 44, 255}, {28, 16, 30, 255}); for (int i = 0; i < 6; ++i) { const int x = i * 80 + 20, h = 60 + static_cast<int>(rnd() * 60); for (int y = 0; y < h; ++y) { const int w = 14 * (h - y) / h; Box(img, x - w, y, w * 2, 1, {40, 24, 38, 255}); } } }
            break;
        case Theme::Ice:
            if (layer == 0) { stars(70, {230, 244, 255, 255}); for (int b = 0; b < 3; ++b) for (int x = 0; x < kLayerW; ++x) { const int y0 = 46 + b * 22 + static_cast<int>(Ridge(x, b + 2, .2f) * 12); for (int y = 0; y < 34; ++y) if (Get(img, x, y0 - y).a < 200) Put(img, x, y0 - y, ColorAlpha(b == 1 ? Color{150, 130, 255, 255} : Color{90, 250, 200, 255}, .42f * (1 - y / 34.0f))); } }
            if (layer == 1 || layer == 2) for (int x = 0; x < kLayerW; ++x) {
                const int top = static_cast<int>((layer == 1 ? 130 : 196) - Ridge(x, seed, 1.4f) * (layer == 1 ? 38 : 20));
                const float slope = Ridge(x + 2, seed, 1.4f) - Ridge(x, seed, 1.4f);
                const Color rock = layer == 1 ? Color{94, 128, 184, 255} : Color{66, 96, 152, 255};
                const int snow = 16 + static_cast<int>(Noise(x / 3, 2, seed) * 16);
                for (int y = std::max(0, top); y < kLayerH; ++y) Put(img, x, y, y - top < snow ? (slope > 0 ? Color{236, 246, 255, 255} : Color{182, 208, 240, 255}) : Mix(Shade(rock, slope > 0 ? .1f : -.1f), {150, 184, 224, 255}, (y - top) / 200.0f));
            }
            break;
        case Theme::Orbital:
            if (layer == 0) { stars(200, WHITE); disc(130, 120, 74, {96, 196, 236, 255}, {28, 50, 130, 255}); for (int y = -74; y <= 74; ++y) for (int x = -74; x <= 74; ++x) if (x * x + y * y < 74 * 74 && Noise((x + 90) / 9, (y + 90) / 4, 3) > .7f) Put(img, 130 + x, 120 + y, Mix({120, 214, 150, 255}, {30, 80, 110, 255}, (x + y + 90) / 180.0f)); }
            if (layer == 1) { disc(390, 70, 16, {226, 214, 200, 255}, {120, 106, 120, 255}); stars(50, {150, 190, 255, 255}); for (int i = 0; i < 4; ++i) { Box(img, 260 + i * 24, 180, 20, 36, {48, 74, 140, 255}); for (int k = 0; k < 36; k += 6) Box(img, 260 + i * 24, 180 + k, 20, 1, {98, 130, 196, 255}); } Box(img, 240, 196, 130, 4, {148, 156, 180, 255}); }
            if (layer == 2) for (int x = 0; x < kLayerW; x += 120) { Box(img, x, 0, 10, kLayerH, {44, 48, 72, 255}); Box(img, x, 0, 2, kLayerH, {78, 84, 116, 255}); Box(img, x + 10, 214, 110, 56, {36, 40, 62, 255}); Box(img, x + 10, 214, 110, 2, {78, 84, 116, 255}); for (int k = 0; k < 5; ++k) Box(img, x + 18 + k * 20, 226, 10, 4, k % 2 ? Color{255, 176, 54, 255} : Color{96, 206, 255, 255}); }
            break;
        case Theme::Ship:
            if (layer == 0) { stars(240, WHITE); disc(150, 130, 60, {255, 170, 110, 255}, {120, 40, 80, 255}); for (int x = -104; x <= 104; ++x) for (int k = 0; k < 5; ++k) { const int y = x / 5 + k; if (x * x + y * y > 60 * 60 || y > 6) Put(img, 150 + x, 130 + y, k % 2 ? Color{250, 210, 170, 255} : Color{186, 130, 130, 255}); } }
            if (layer == 1) { stars(40, {160, 220, 255, 255}); for (int s = 0; s < 3; ++s) { const int x = 40 + s * 160, y = 60 + s * 62; Box(img, x, y, 46, 7, {58, 66, 92, 255}); Box(img, x + 46, y + 2, 10, 3, {58, 66, 92, 255}); Box(img, x + 8, y - 5, 16, 5, {74, 84, 112, 255}); Box(img, x - 6, y + 1, 6, 5, {90, 220, 255, 255}); for (int k = 0; k < 6; ++k) Box(img, x + 6 + k * 6, y + 3, 2, 1, {255, 220, 140, 255}); } }
            if (layer == 2) {  // inner wall: ribs, big windows, pipes and light strips
                const Color wall{34, 40, 56, 255}, light{58, 68, 90, 255}, dark{22, 26, 38, 255};
                Box(img, 0, 0, kLayerW, kLayerH, wall);
                for (int x = 0; x < kLayerW; x += 120) for (int y = 0; y < kLayerH; y += 90) {
                    const bool window = (x / 120 + y / 90) % 2 == 0;
                    Box(img, x, y, 8, 90, light); Box(img, x, y, 1, 90, {84, 98, 124, 255}); Box(img, x + 8, y, 2, 90, dark); Box(img, x, y + 84, 120, 6, light); Box(img, x, y + 89, 120, 1, dark);
                    if (window) { Box(img, x + 24, y + 16, 82, 54, light); Box(img, x + 27, y + 19, 76, 48, dark); for (int yy = y + 21; yy < y + 65; ++yy) for (int xx = x + 29; xx < x + 101; ++xx) if (std::abs(xx - x - 65) + std::abs(yy - y - 43) < 52) ImageDrawPixel(&img, xx, yy, BLANK); }
                    else { for (int k = 0; k < 3; ++k) { Box(img, x + 10, y + 20 + k * 9, 110, 5, k == 1 ? Color{92, 66, 44, 255} : Color{48, 74, 84, 255}); Box(img, x + 10, y + 20 + k * 9, 110, 1, k == 1 ? Color{140, 100, 62, 255} : Color{74, 110, 120, 255}); Box(img, x + 34 + k * 26, y + 18 + k * 9, 5, 9, light); } for (int k = 0; k < 5; ++k) Box(img, x + 24 + k * 18, y + 60, 9, 3, k == 2 ? Color{255, 160, 66, 255} : Color{50, 150, 142, 255}); }
                }
            }
            break;
        case Theme::Desert:
            if (layer == 0) { disc(120, 80, 28, {255, 250, 214, 255}, {255, 226, 150, 255}); hills(206, 10, .2f, {238, 186, 124, 255}, {222, 160, 106, 255}); }
            if (layer == 1) { for (const auto& [cx, top, half] : {std::array<int, 3>{150, 96, 120}, {300, 130, 84}, {400, 152, 60}}) for (int y = top; y < kLayerH; ++y) { const int w = (y - top) * half / (230 - top); for (int x = -w; x <= w; ++x) Put(img, ((cx + x) % kLayerW + kLayerW) % kLayerW, y, x < w / 4 ? (y % 9 == 0 ? Color{204, 150, 96, 255} : Color{220, 168, 110, 255}) : (y % 9 == 0 ? Color{156, 104, 82, 255} : Color{174, 120, 90, 255})); } hills(216, 9, .3f, {232, 180, 116, 255}, {196, 138, 92, 255}); }
            if (layer == 2) { hills(232, 9, .4f, {214, 156, 98, 255}, {158, 104, 74, 255}); for (int i = 0; i < 5; ++i) { const int x = 30 + i * 96 + static_cast<int>(rnd() * 30), h = 60 + static_cast<int>(rnd() * 34), y = 240 - h; for (int k = 0; k < h; ++k) Box(img, x + static_cast<int>(5 * std::sin(k * .03f)), 240 - k, 5, 1, k % 6 < 2 ? Color{112, 70, 54, 255} : Color{136, 88, 62, 255}); const int tx = x + static_cast<int>(5 * std::sin(h * .03f)) + 2; for (int a = -2; a <= 2; ++a) for (int k = 0; k < 26; ++k) Box(img, tx + a * k / 2 + (a == 0 ? k / 3 : 0), y - (a % 2 ? 6 : 2) + k * k / 30 - k / 4, 3, 3, k % 5 < 2 ? Color{58, 112, 78, 255} : Color{78, 140, 86, 255}); } }
            break;
        case Theme::Sky: case Theme::Candy: {
            const bool candy = theme == Theme::Candy;
            auto cloud = [&](int cx, int cy, int size, Color c) { for (int k = 0; k < 6; ++k) { const int r = size / 2 + static_cast<int>(rnd() * size / 2), ox = static_cast<int>((k - 2.5f) * size * .7f); for (int y = -r; y <= r / 3; ++y) for (int x = -r; x <= r; ++x) if (x * x + y * y <= r * r) Put(img, ((cx + ox + x) % kLayerW + kLayerW) % kLayerW, cy + y, y > r / 8 ? Shade(c, -.12f) : c); } };
            if (layer == 0) {
                if (candy) { const Color bow[5] = {{255, 150, 170, 255}, {255, 206, 140, 255}, {255, 244, 160, 255}, {164, 232, 180, 255}, {164, 196, 255, 255}}; for (int x = 0; x < kLayerW; ++x) for (int y = 0; y < 230; ++y) { const float d = std::sqrt((x - 240.0f) * (x - 240.0f) + (y - 240.0f) * (y - 240.0f)); if (d > 150 && d < 190) Put(img, x, y, bow[static_cast<int>((190 - d) / 8)]); } }
                else disc(360, 66, 24, {255, 252, 222, 255}, {255, 240, 176, 255});
                for (int i = 0; i < 7; ++i) cloud(static_cast<int>(rnd() * 480), 50 + static_cast<int>(rnd() * 130), 12 + static_cast<int>(rnd() * 12), candy ? Color{255, 232, 244, 255} : Color{226, 242, 255, 255});
            }
            if (layer == 1 && !candy) for (int i = 0; i < 5; ++i) { const int cx = 40 + i * 96 + static_cast<int>(rnd() * 30), y0 = 90 + static_cast<int>(rnd() * 90), w = 22 + static_cast<int>(rnd() * 22); for (int y = 0; y < w; ++y) { const int half = w - y * y / w; Box(img, cx - half, y0 + y, half * 2, 1, y < 3 ? Color{136, 208, 146, 255} : Mix({166, 176, 214, 255}, {126, 140, 192, 255}, static_cast<float>(y) / w)); } Box(img, cx - 6, y0 - 16, 12, 16, {214, 220, 240, 255}); for (int k = 0; k < 9; ++k) Box(img, cx - 9 + k, y0 - 16 - k, 18 - k * 2, 1, {224, 116, 112, 255}); Box(img, cx - 2, y0 - 7, 4, 7, {122, 130, 176, 255}); for (int k = 0; k < 40; ++k) Put(img, cx + w / 2, y0 + 4 + k, {214, 240, 255, 200}); }
            if (layer == 1 && candy) { for (int i = 0; i < 6; ++i) { const int x = 36 + i * 80, y = 110 + static_cast<int>(rnd() * 60), r = 16 + static_cast<int>(rnd() * 8); Box(img, x - 2, y, 4, 270 - y, {255, 246, 250, 255}); for (int b = -r; b <= r; ++b) for (int a = -r; a <= r; ++a) if (a * a + b * b <= r * r) { const float swirl = std::atan2(static_cast<float>(b), static_cast<float>(a)) + std::sqrt(static_cast<float>(a * a + b * b)) * .28f; Put(img, x + a, y + b, std::sin(swirl * 3) > 0 ? (i % 2 ? Color{240, 128, 176, 255} : Color{128, 206, 222, 255}) : Color{255, 244, 250, 255}); } } hills(214, 13, .3f, {255, 190, 214, 255}, {232, 146, 190, 255}); }
            if (layer == 2 && !candy) for (int i = 0; i < 13; ++i) cloud(i * 38, 236 + static_cast<int>(rnd() * 14), 20 + static_cast<int>(rnd() * 14), {244, 250, 255, 255});
            if (layer == 2 && !candy) Box(img, 0, 238, kLayerW, 32, {214, 230, 248, 255});
            if (layer == 2 && candy) { hills(236, 9, .5f, {146, 92, 72, 255}, {96, 54, 52, 255}); for (int x = 0; x < kLayerW; ++x) { const int d = 12 + static_cast<int>(Ridge(x * 3 % kLayerW, 4, 1) * 6); Box(img, x, 0, 1, std::max(4, d), {150, 92, 74, 255}); Put(img, x, std::max(4, d), {196, 134, 108, 255}); } for (int i = 0; i < 60; ++i) { const Color s[3] = {{255, 128, 160, 255}, {120, 220, 220, 255}, {255, 230, 120, 255}}; Box(img, static_cast<int>(rnd() * 480), 250 + static_cast<int>(rnd() * 18), 3, 1, s[i % 3]); } }
            break;
        }
        case Theme::Harbor:
            if (layer == 0) { disc(110, 80, 26, {255, 250, 220, 255}, {255, 232, 160, 255}); for (int i = 0; i < 6; ++i) puff(static_cast<int>(rnd() * 480), 50 + static_cast<int>(rnd() * 70), 12 + static_cast<int>(rnd() * 8), {255, 246, 226, 255}); for (int y = 176; y < kLayerH; ++y) for (int x = 0; x < kLayerW; ++x) Put(img, x, y, (x + y * 7) % 37 < 3 && y % 4 == 0 ? Color{190, 236, 240, 255} : Mix({96, 190, 212, 255}, {40, 112, 164, 255}, (y - 176) / 94.0f)); }
            if (layer == 1) for (int s = 0; s < 2; ++s) {  // sailing ships
                const int x = 60 + s * 240, y = 196 + s * 8; const Color hull{104, 64, 56, 255}, sail{246, 234, 206, 255};
                for (int k = 0; k < 18; ++k) Box(img, x + k / 2, y + k, 96 - k, 1, k < 3 ? Color{160, 104, 70, 255} : hull);
                for (int m = 0; m < 3; ++m) { const int mx = x + 18 + m * 28, h = 84 - std::abs(m - 1) * 18; Box(img, mx, y - h, 2, h, {84, 54, 50, 255}); for (int q = 0; q < 2; ++q) for (int k = 0; k < h / 2 - 8; ++k) Box(img, mx - 10 + (k % (h / 2 - 8)) / 9, y - h + 6 + q * (h / 2 - 2) + k, 20 + static_cast<int>(3 * std::sin(k * .12f)), 1, k % 9 == 8 ? Shade(sail, -.15f) : sail); }
                Box(img, x + 47, y - 92, 12, 7, {40, 36, 52, 255});
            }
            if (layer == 2) { for (int x = 0; x < kLayerW; x += 60) { Box(img, x + 8, 190, 7, 80, {84, 56, 56, 255}); Box(img, x + 8, 190, 2, 80, {124, 84, 70, 255}); Box(img, x + 6, 188, 11, 3, {140, 98, 76, 255}); } for (int y = 214; y < 224; ++y) Box(img, 0, y, kLayerW, 1, y == 214 ? Color{160, 112, 80, 255} : y % 5 == 0 ? Color{76, 50, 52, 255} : Color{112, 74, 64, 255}); for (int i = 0; i < 4; ++i) { const int x = 30 + i * 118; Box(img, x, 194, 24, 20, {120, 80, 60, 255}); Box(img, x, 194, 24, 2, {166, 116, 78, 255}); Box(img, x + 11, 194, 2, 20, {84, 56, 54, 255}); } }
            break;
        case Theme::Clock:
            if (layer == 0) { stars(40, {255, 230, 190, 255}); disc(240, 110, 70, {250, 226, 176, 255}, {214, 150, 100, 255}); for (int k = 0; k < 12; ++k) { const float a = k * PI / 6; for (int r = 54; r < 64; ++r) Box(img, 240 + static_cast<int>(r * std::cos(a)), 110 + static_cast<int>(r * std::sin(a)), 3, 3, {120, 70, 70, 255}); } for (int r = 0; r < 44; ++r) { Box(img, 240 + r / 2, 110 - r, 3, 2, {92, 52, 62, 255}); if (r < 34) Box(img, 240 - r, 110 + r / 3, 2, 3, {92, 52, 62, 255}); } }
            if (layer == 1) for (int k = 0; k < 7; ++k) gear(30 + k * 72, 150 + static_cast<int>(rnd() * 70), 24 + static_cast<int>(rnd() * 24), k % 2 ? Color{150, 96, 70, 255} : Color{122, 78, 68, 255});
            if (layer == 2) { for (int k = 0; k < 6; ++k) gear(k * 84 + 20, 250 + static_cast<int>(rnd() * 14), 30 + static_cast<int>(rnd() * 18), {84, 52, 58, 255}); for (int x = 0; x < kLayerW; x += 96) { Box(img, x, 0, 12, kLayerH, {74, 46, 56, 255}); Box(img, x, 0, 2, kLayerH, {110, 70, 66, 255}); for (int y = 10; y < kLayerH; y += 30) Box(img, x + 5, y, 3, 3, {176, 124, 74, 255}); } Box(img, 0, 0, kLayerW, 12, {74, 46, 56, 255}); Box(img, 0, 11, kLayerW, 2, {140, 92, 66, 255}); }
            break;
        case Theme::Farm:
            if (layer == 0) { disc(90, 64, 24, {255, 250, 200, 255}, {255, 230, 130, 255}); for (int i = 0; i < 7; ++i) puff(static_cast<int>(rnd() * 480), 40 + static_cast<int>(rnd() * 80), 12 + static_cast<int>(rnd() * 10), {250, 253, 255, 255}); hills(186, 12, .3f, {164, 206, 130, 255}, {120, 176, 112, 255}); }
            if (layer == 1) { hills(206, 9, .4f, {126, 188, 82, 255}, {88, 146, 72, 255});
                for (int s = 0; s < 2; ++s) { const int x = 70 + s * 230, y = 200; for (int k = 0; k < 26; ++k) Box(img, x + 26 - k, y - 58 + k, k * 2, 1, {120, 44, 48, 255}); Box(img, x + 4, y - 32, 44, 34, {196, 62, 56, 255}); for (int i = 0; i < 44; i += 6) Box(img, x + 4 + i, y - 32, 1, 34, {158, 44, 50, 255}); Box(img, x + 16, y - 20, 20, 22, {240, 232, 220, 255}); Box(img, x + 18, y - 18, 16, 20, {150, 44, 48, 255}); for (int i = 0; i < 16; ++i) { Put(img, x + 18 + i, y - 18 + i, {240, 232, 220, 255}); Put(img, x + 33 - i, y - 18 + i, {240, 232, 220, 255}); } }
                const int mx = 220, my = 130; for (int y = 0; y < 76; ++y) Box(img, mx - 6 - y / 9, my + y, 12 + y / 9 * 2, 1, y % 8 == 0 ? Color{206, 196, 180, 255} : Color{236, 228, 212, 255}); for (int b = 0; b < 4; ++b) for (int r = 4; r < 34; ++r) { const float a = b * PI / 2 + .5f; Box(img, mx + static_cast<int>(r * std::cos(a)) - 2, my + static_cast<int>(r * std::sin(a)) - 2, 4, 4, r % 5 == 0 ? Color{150, 104, 70, 255} : Color{250, 246, 232, 255}); } }
            if (layer == 2) { hills(240, 6, .5f, {104, 164, 60, 255}, {64, 112, 56, 255}); for (int x = 0; x < kLayerW; x += 6) { const int h = 18 + static_cast<int>(Noise(x, 3, 4) * 14), y = 244 - h; Box(img, x, y, 1, h, {120, 150, 60, 255}); Box(img, x - 1, y - 5, 3, 7, {236, 196, 84, 255}); Put(img, x - 1, y - 5, {255, 232, 150, 255}); } }
            break;
        case Theme::Crystal:
            if (layer == 0) { stars(120, {190, 220, 255, 255}); for (int i = 0; i < 9; ++i) shard(26 + i * 54, 230, 70 + static_cast<int>(rnd() * 90), 14, {74, 58, 136, 255}, i % 2 ? .2f : -.2f); }
            if (layer == 1) { for (int i = 0; i < 12; ++i) shard(14 + i * 40, 262, 60 + static_cast<int>(rnd() * 70), 10, i % 3 == 0 ? Color{70, 150, 200, 255} : i % 3 == 1 ? Color{136, 84, 196, 255} : Color{88, 70, 170, 255}, (rnd() - .5f) * .8f); hills(238, 10, 1.6f, {66, 48, 118, 255}, {38, 28, 78, 255}); }
            if (layer == 2) { for (int x = 0; x < kLayerW; ++x) { const int d = 14 + static_cast<int>(Ridge(x * 2 % kLayerW, 6, 1.5f) * 8 + Noise(x / 7, 1, 3) * 26 * (x % 7 < 4)); Box(img, x, 0, 1, std::max(4, d), {36, 26, 70, 255}); } hills(248, 8, 2.0f, {44, 32, 86, 255}, {24, 16, 50, 255}); for (int i = 0; i < 6; ++i) shard(40 + i * 80, 256, 26 + static_cast<int>(rnd() * 22), 6, i % 2 ? Color{110, 230, 240, 255} : Color{226, 130, 246, 255}, (rnd() - .5f) * .6f); }
            break;
        case Theme::Circus:
            if (layer == 0) { stars(90, {255, 240, 190, 255}); for (int b = 0; b < 3; ++b) { const int cx = 80 + b * 160, cy = 60 + static_cast<int>(rnd() * 40); const Color inks[3] = {{255, 210, 100, 255}, {120, 220, 255, 255}, {255, 130, 180, 255}}; for (int k = 0; k < 16; ++k) for (int r = 6; r < 26; r += 3) Put(img, cx + static_cast<int>(r * std::cos(k * PI / 8)), cy + static_cast<int>(r * std::sin(k * PI / 8)) + r * r / 90, Shade(inks[b], .5f - r / 40.0f)); } }
            if (layer == 1) {  // tents and a big wheel
                for (int k = 0; k < 24; ++k) { const float a = k * PI / 12; for (int r = 0; r < 66; r += 2) Put(img, 370 + static_cast<int>(r * std::cos(a)), 150 + static_cast<int>(r * std::sin(a)), {130, 84, 150, 255}); if (k % 2 == 0) Box(img, 366 + static_cast<int>(66 * std::cos(a)), 148 + static_cast<int>(66 * std::sin(a)), 9, 8, k % 4 ? Color{250, 202, 84, 255} : Color{112, 206, 240, 255}); }
                for (int r = 0; r < 720; ++r) Box(img, 370 + static_cast<int>(66 * std::cos(r * PI / 360)), 150 + static_cast<int>(66 * std::sin(r * PI / 360)), 2, 2, {196, 120, 176, 255});
                for (int s = 0; s < 2; ++s) { const int cx = 90 + s * 150, top = 96 + s * 22; for (int y = top; y < kLayerH; ++y) { const int d = y - top, w = d < 62 ? 4 + d : 66 + (d - 62) / 8; for (int x = -w; x <= w; ++x) { const bool light = static_cast<int>((x + w) * 12.0f / (2 * w + 1)) % 2; Put(img, cx + x, y, d == 62 || d == 63 ? Color{250, 202, 84, 255} : light ? Color{236, 206, 206, 255} : Color{186, 58, 88, 255}); } } Box(img, cx, top - 16, 1, 16, {250, 236, 214, 255}); Box(img, cx + 1, top - 16, 10, 6, {250, 202, 84, 255}); }
            }
            if (layer == 2) { for (int x = 0; x < kLayerW; ++x) { const int d = 14 + static_cast<int>(9 * std::fabs(std::sin(x * PI / 60))); for (int y = 0; y < d; ++y) Put(img, x, y, (x / 20) % 2 ? Color{190, 46, 74, 255} : Color{240, 216, 206, 255}); Put(img, x, d, {250, 202, 84, 255}); if (x % 20 == 10) Disc(img, static_cast<float>(x), d + 3.0f, 2, 2, {255, 240, 170, 255}); } for (int y = 226; y < kLayerH; ++y) for (int x = 0; x < kLayerW; ++x) if (y > 226 + static_cast<int>(5 * Noise(x / 7, 1, 9))) { const float n = Noise(x / 5, y / 6, 12); Put(img, x, y, n > .8f ? Color{120, 60, 110, 255} : n > .5f ? Color{84, 40, 92, 255} : Color{62, 30, 76, 255}); } }
            break;
        case Theme::Castle:
            if (layer == 0) { disc(380, 70, 22, {255, 252, 230, 255}, {255, 236, 180, 255}); for (int i = 0; i < 6; ++i) puff(static_cast<int>(rnd() * 480), 46 + static_cast<int>(rnd() * 80), 12 + static_cast<int>(rnd() * 10), {246, 246, 250, 255}); hills(196, 18, .8f, {140, 168, 190, 255}, {120, 146, 168, 255}); }
            if (layer == 1) { hills(224, 8, .4f, {122, 160, 112, 255}, {92, 126, 98, 255}); const Color wall{132, 140, 172, 255}; const std::array<int, 3> parts[7] = {{100, 28, 96}, {128, 60, 60}, {188, 34, 134}, {222, 70, 64}, {292, 30, 108}, {322, 44, 52}, {366, 24, 88}}; for (const auto& [x, w, h] : parts) { const int y = 232 - h; Box(img, x, y, w, h, wall); Box(img, x, y, 2, h, Shade(wall, .2f)); Box(img, x + w - 4, y, 4, h, Shade(wall, -.14f)); for (int k = 0; k < w; k += 8) Box(img, x + k, y - 5, 5, 5, wall); if (w < 40) { for (int k = 0; k < 24; ++k) Box(img, x + w / 2 - k * w / 48, y - 29 + k, k * w / 24, 1, {76, 98, 176, 255}); Box(img, x + w / 2, y - 40, 1, 12, {92, 92, 112, 255}); Box(img, x + w / 2 + 1, y - 40, 8, 5, {214, 60, 70, 255}); } for (int wy = y + 14; wy < 222; wy += 22) for (int wx = x + 8; wx < x + w - 8; wx += 16) Box(img, wx, wy, 3, 7, {70, 72, 104, 255}); } }
            if (layer == 2) for (int x = 0; x < kLayerW; ++x) { const int y0 = 206 + ((x / 16) % 2 ? 0 : 12); for (int y = y0; y < kLayerH; ++y) { const int row = y / 9, bx = (x + (row % 2) * 10) % 20; Put(img, x, y, y < y0 + 2 ? Color{150, 154, 178, 255} : bx == 0 || y % 9 == 0 ? Color{72, 76, 104, 255} : Color{96, 100, 130, 255}); } }
            break;
        case Theme::Rail:
            if (layer == 0) { disc(330, 116, 34, {255, 226, 170, 255}, {250, 170, 110, 255}); for (int i = 0; i < 8; ++i) { const int x = static_cast<int>(rnd() * 480), y = 60 + static_cast<int>(rnd() * 90), w = 50 + static_cast<int>(rnd() * 70); for (int k = 0; k < 4; ++k) for (int q = 0; q < w - k * 10; ++q) Put(img, (x + k * 6 + q) % kLayerW, y - k * 2, {214, 150, 126, 150}); } hills(200, 10, .5f, {176, 118, 106, 255}, {132, 88, 96, 255}); }
            if (layer == 1) { for (int k = 0; k < 4; ++k) { const int x = 20 + k * 120, h = 90 + static_cast<int>(rnd() * 50); Box(img, x, 250 - h, 16, h, {110, 70, 76, 255}); Box(img, x, 250 - h, 3, h, {146, 96, 90, 255}); Box(img, x - 2, 250 - h, 20, 4, {84, 54, 66, 255}); for (int q = 0; q < 5; ++q) Disc(img, x + 14.0f + q * 9, 236.0f - h - q * 9, 6.0f + q * 2, 5.0f + q * 1.6f, {150, 118, 128, 200}); } for (int x = 0; x < kLayerW; ++x) { const int y = 206 + static_cast<int>(26 * std::fabs(std::sin(x * PI / 160))) * -1 + 26; Box(img, x, y, 1, 3, {96, 62, 74, 255}); if (x % 14 == 0) Box(img, x, y, 2, 236 - y, {96, 62, 74, 255}); Box(img, x, 236, 1, 34, {84, 54, 68, 255}); } }
            if (layer == 2) for (int c = 0; c < 4; ++c) {  // wagons left behind
                const int x = c * 120, y = 204; const Color inks[4] = {{120, 56, 56, 255}, {62, 84, 96, 255}, {124, 92, 56, 255}, {70, 74, 84, 255}}; const Color b = inks[c];
                Box(img, x + 4, y, 110, 42, b); Box(img, x + 4, y, 110, 3, Shade(b, .25f)); for (int k = 0; k < 110; k += 9) Box(img, x + 4 + k, y + 4, 1, 36, Shade(b, -.2f)); Box(img, x + 46, y + 8, 26, 32, Shade(b, -.4f)); for (int k = 0; k < 14; ++k) Box(img, x + 8 + static_cast<int>(rnd() * 100), y + 30 + static_cast<int>(rnd() * 10), 3, 3, {150, 86, 58, 255});
                for (int wh : {18, 34, 84, 100}) { Disc(img, static_cast<float>(x + wh), y + 48.0f, 7, 7, {40, 34, 46, 255}); Disc(img, static_cast<float>(x + wh), y + 48.0f, 3, 3, {104, 98, 112, 255}); } Box(img, x + 114, y + 36, 10, 3, {40, 34, 46, 255}); Box(img, x, y + 55, 120, 2, {130, 124, 136, 255}); Box(img, x, y + 57, 120, 9, {62, 48, 56, 255});
            }
            break;
        case Theme::Lab:
            if (layer == 0) { for (int y = 0; y < kLayerH; ++y) for (int x = 0; x < kLayerW; ++x) if (x % 40 == 0 || y % 40 == 0) Put(img, x, y, {60, 112, 122, 110}); for (int i = 0; i < 5; ++i) { const int x = 40 + i * 92; for (int k = 0; k < 150; ++k) { const float a = k * .12f; Box(img, x + static_cast<int>(14 * std::sin(a)), 40 + k, 3, 2, {90, 210, 170, 255}); Box(img, x - static_cast<int>(14 * std::sin(a)), 40 + k, 3, 2, {70, 150, 190, 255}); if (k % 9 == 0) Box(img, x - static_cast<int>(14 * std::fabs(std::sin(a))), 40 + k, static_cast<int>(28 * std::fabs(std::sin(a))), 1, {70, 130, 140, 255}); } } }
            if (layer == 1) for (int i = 0; i < 6; ++i) { const int x = 16 + i * 80, y = 120; Box(img, x, y - 8, 46, 10, {92, 112, 130, 255}); Box(img, x, y + 100, 46, 50, {92, 112, 130, 255}); Box(img, x, y - 8, 46, 2, {140, 164, 178, 255}); for (int yy = y + 2; yy < y + 100; ++yy) for (int xx = x + 3; xx < x + 43; ++xx) Put(img, xx, yy, xx < x + 7 ? Color{150, 240, 190, 255} : (xx * 7 + yy * 3) % 61 == 0 ? Color{190, 255, 214, 255} : Color{44, 134, 112, 255}); if (i % 2) { Disc(img, x + 23.0f, y + 46.0f, 9, 11, {130, 196, 140, 255}); Box(img, x + 18, y + 54, 10, 24, {130, 196, 140, 255}); Disc(img, x + 20.0f, y + 45.0f, 2, 3, {20, 40, 44, 255}); Disc(img, x + 27.0f, y + 45.0f, 2, 3, {20, 40, 44, 255}); } else Disc(img, x + 23.0f, y + 50.0f, 13, 16, {186, 230, 150, 255}); }
            if (layer == 2) { Box(img, 0, 0, kLayerW, 22, {40, 58, 74, 255}); Box(img, 0, 20, kLayerW, 2, {90, 120, 138, 255}); for (int x = 0; x < kLayerW; x += 80) { Box(img, x + 10, 6, 40, 5, {190, 255, 226, 255}); Box(img, x + 64, 22, 8, 210, {40, 58, 74, 255}); Box(img, x + 64, 22, 2, 210, {84, 112, 130, 255}); } Box(img, 0, 222, kLayerW, 48, {36, 52, 68, 255}); Box(img, 0, 222, kLayerW, 2, {90, 120, 138, 255}); for (int x = 0; x < kLayerW; x += 12) Box(img, x, 228, 6, 4, (x / 12) % 5 == 0 ? Color{104, 240, 130, 255} : (x / 12) % 7 == 0 ? Color{240, 90, 80, 255} : Color{70, 96, 114, 255}); }
            break;
        case Theme::Reef:
            if (layer == 0) { for (int k = 0; k < 7; ++k) for (int y = 0; y < 230; ++y) Box(img, (30 + k * 70 + y / 3) % kLayerW, y, 12 + y / 14, 1, {190, 246, 255, static_cast<unsigned char>(60 * (1 - y / 230.0f))}); for (int i = 0; i < 26; ++i) { const int x = static_cast<int>(rnd() * 470), y = 50 + static_cast<int>(rnd() * 140); Box(img, x, y, 5, 2, {24, 92, 136, 255}); Put(img, x - 1, y - 1, {24, 92, 136, 255}); Put(img, x - 1, y + 2, {24, 92, 136, 255}); } }
            if (layer == 1) { for (int s = 0; s < 4; ++s) { const int x = 30 + s * 120, h = 90 + static_cast<int>(rnd() * 40), y = 236 - h; for (int c = 0; c < 3; ++c) { Box(img, x + c * 20, y + 16 + (c == 1 && s % 2 ? 40 : 0), 9, h, {48, 128, 152, 255}); Box(img, x + c * 20, y + 16 + (c == 1 && s % 2 ? 40 : 0), 2, h, {92, 176, 190, 255}); } Box(img, x - 4, y + 8, 58, 9, {60, 142, 162, 255}); for (int k = 0; k < 9; ++k) Box(img, x + 24 - k * 3, y + k - 1, k * 6 + 2, 1, {74, 158, 174, 255}); } hills(232, 9, .8f, {58, 138, 150, 255}, {30, 86, 120, 255}); }
            if (layer == 2) { hills(248, 7, .9f, {30, 84, 112, 255}, {16, 52, 84, 255}); for (int i = 0; i < 14; ++i) { const int x = 10 + i * 34, h = 40 + static_cast<int>(rnd() * 60); for (int k = 0; k < h; ++k) Box(img, x + static_cast<int>(4 * std::sin(k * .11f + i)), 252 - k, 4 - k * 3 / h, 1, i % 3 == 0 ? Color{168, 74, 110, 255} : Color{26, 112, 104, 255}); } }
            break;
        case Theme::Dojo:
            if (layer == 0) { disc(330, 110, 44, {255, 120, 100, 255}, {236, 70, 84, 255}); for (int x = 0; x < 300; ++x) { const float d = std::fabs(x - 150.0f); const int top = d < 16 ? 90 : static_cast<int>(90 + std::pow(d - 16, .92f) * 1.1f); for (int y = top; y < kLayerH; ++y) Put(img, 10 + x, y, y - top < 26 + static_cast<int>(8 * std::sin(x * .5f)) ? Color{250, 236, 244, 255} : Mix({150, 112, 164, 255}, {206, 146, 164, 255}, (y - top) / 160.0f)); } }
            if (layer == 1) { hills(228, 8, .4f, {122, 84, 124, 255}, {92, 62, 104, 255}); for (int s = 0; s < 2; ++s) { const int cx = 120 + s * 240, floors = 5 - s; for (int f = 0; f < floors; ++f) { const int w = 66 - f * 9, y = 212 - f * 27; Box(img, cx - w / 2 + 6, y - 14, w - 12, 18, {150, 60, 76, 255}); for (int k = 0; k < w - 14; k += 9) Box(img, cx - w / 2 + 9 + k, y - 10, 4, 10, {250, 214, 150, 255}); for (int k = 0; k < 9; ++k) Box(img, cx - w / 2 - 8 + k, y - 23 + (8 - k) / 2 + k / 2, w + 16 - k * 2, 2, k < 2 ? Color{98, 66, 104, 255} : Color{74, 48, 88, 255}); } Box(img, cx - 1, 212 - floors * 27 - 14, 2, 18, {220, 170, 90, 255}); } }
            if (layer == 2) { hills(250, 6, .6f, {84, 52, 84, 255}, {52, 34, 64, 255}); for (int i = 0; i < 5; ++i) { const int x = 40 + i * 96, h = 64 + static_cast<int>(rnd() * 30); for (int k = 0; k < h; ++k) Box(img, x + static_cast<int>(6 * std::sin(k * .06f + i)), 254 - k, 5 - k * 3 / h, 1, {70, 44, 60, 255}); for (int b = 0; b < 9; ++b) puff(x + static_cast<int>((rnd() - .5f) * 56), 254 - h + static_cast<int>((rnd() - .6f) * 32), 9 + static_cast<int>(rnd() * 5), b % 3 == 0 ? Color{255, 196, 214, 255} : Color{236, 138, 172, 255}); } }
            break;
        case Theme::Haunted:
            if (layer == 0) { stars(80, {210, 210, 255, 255}); disc(350, 78, 34, {244, 246, 222, 255}, {204, 208, 196, 255}); disc(338, 70, 6, {214, 216, 200, 255}, {200, 202, 190, 255}); disc(362, 90, 8, {214, 216, 200, 255}, {196, 198, 188, 255}); for (int i = 0; i < 9; ++i) { const int x = 40 + static_cast<int>(rnd() * 400), y = 40 + static_cast<int>(rnd() * 90); for (int k = 0; k < 5; ++k) { Put(img, x - k, y - k % 3, {24, 20, 44, 255}); Put(img, x + k, y - k % 3, {24, 20, 44, 255}); Put(img, x + k, y - k % 3 + 1, {24, 20, 44, 255}); Put(img, x - k, y - k % 3 + 1, {24, 20, 44, 255}); } } }
            if (layer == 1) { hills(206, 14, .8f, {66, 56, 96, 255}, {44, 38, 72, 255}); const Color wall{50, 42, 78, 255}; const std::array<int, 3> parts[5] = {{96, 26, 90}, {122, 44, 66}, {166, 20, 116}, {186, 40, 60}, {226, 24, 82}}; for (const auto& [x, w, h] : parts) { Box(img, x, 210 - h, w, h, wall); for (int k = 0; k <= w / 2 + 3; ++k) Box(img, x - 3 + k, 210 - h - k, w + 6 - k * 2, 1, {36, 30, 60, 255}); for (int wy = 210 - h + 8; wy < 200; wy += 16) for (int wx = x + 5; wx < x + w - 5; wx += 10) { const bool lit = rnd() > .45f; Box(img, wx, wy, 4, 7, lit ? Color{250, 206, 96, 255} : Color{32, 26, 54, 255}); } } }
            if (layer == 2) { hills(242, 7, .9f, {44, 40, 66, 255}, {24, 20, 42, 255}); for (int i = 0; i < 5; ++i) { const int x = 30 + i * 96 + static_cast<int>(rnd() * 24), h = 80 + static_cast<int>(rnd() * 50); for (int k = 0; k < h; ++k) Box(img, x + static_cast<int>(4 * std::sin(k * .07f + i)), 244 - k, 7 - k * 5 / h, 1, {28, 22, 44, 255}); for (int b = 0; b < 6; ++b) for (int k = 0; k < 24; ++k) Box(img, x + 2 + (b % 2 ? k : -k), 244 - h * (b + 4) / 10 - k * (b + 2) / 5 + static_cast<int>(2 * std::sin(k * .5f)), 2, 2, {28, 22, 44, 255}); } for (int i = 0; i < 8; ++i) { const int x = 12 + i * 60; Box(img, x, 230, 12, 16, {60, 56, 84, 255}); Box(img, x + 1, 228, 10, 2, {76, 72, 102, 255}); Box(img, x + 5, 233, 2, 7, {36, 32, 56, 255}); Box(img, x + 3, 235, 6, 2, {36, 32, 56, 255}); } }
            break;
    }
    return img;
}

}  // namespace ac::royale

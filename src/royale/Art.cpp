#include "royale/Art.h"

#include "core/Config.h"
#include "raymath.h"
#include "rlgl.h"
#include "world/Collision.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string>

namespace ac::royale {

const char* const kCharacterNames[kCharacterCount] = {"Gladiador", "Ninja", "Robot", "Mago", "Vikingo", "Astronauta", "Catrín", "Zorro",
    "Luchador", "Ajolote", "Pirata", "Samurái", "Vaquera", "Panda", "Rana", "Diablito"};
const char* const kCharacterBlurbs[kCharacterCount] = {
    "Nació en la arena.", "Ya estaba detrás de ti.", "Programado para ganar.", "Barba larga, mecha corta.",
    "Vino por el botín.", "Muy lejos de casa.", "La fiesta es eterna.", "Nadie lo ve venir.",
    "Sin límite de tiempo.", "Le vuelve a crecer todo.", "El cofre es suyo.", "Un corte, un honor.",
    "La más rápida del oeste.", "Duerme, come, gana.", "Salta primero, piensa luego.", "Hace travesuras con lava."};
const Color kTeamColors[kColorCount] = {{62, 196, 122, 255}, {226, 74, 84, 255}, {78, 142, 250, 255}, {250, 194, 50, 255},
    {170, 96, 246, 255}, {250, 134, 48, 255}, {46, 208, 204, 255}, {248, 104, 178, 255}};

Color Mix(Color a, Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    auto m = [&](unsigned char x, unsigned char y) { return static_cast<unsigned char>(std::lround(x + (y - x) * t)); };
    return {m(a.r, b.r), m(a.g, b.g), m(a.b, b.b), m(a.a, b.a)};
}
Color Shade(Color c, float amount) {
    const Color target = amount < 0 ? Color{14, 10, 26, c.a} : Color{255, 255, 255, c.a};
    return Mix(c, target, std::fabs(amount));
}

namespace {
constexpr Color kOutline{20, 14, 30, 255};

Texture2D Upload(Image& img) {
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(t, TEXTURE_FILTER_POINT);
    return t;
}
bool Inside(const Image& i, int x, int y) { return x >= 0 && y >= 0 && x < i.width && y < i.height; }
Color Get(const Image& i, int x, int y) { return Inside(i, x, y) ? static_cast<Color*>(i.data)[y * i.width + x] : BLANK; }
void Put(Image& i, int x, int y, Color c) { if (Inside(i, x, y)) static_cast<Color*>(i.data)[y * i.width + x] = c; }
void Box(Image& i, int x, int y, int w, int h, Color c) { for (int b = 0; b < h; ++b) for (int a = 0; a < w; ++a) Put(i, x + a, y + b, c); }

// Dark contour around everything drawn so far in the cell.
void Outline(Image& img, int cx, int cy, int w, int h, Color color = kOutline) {
    std::vector<std::pair<int, int>> add;
    for (int y = cy; y < cy + h; ++y) for (int x = cx; x < cx + w; ++x) {
        if (Get(img, x, y).a) continue;
        auto solid = [&](int a, int b) { return a >= cx && b >= cy && a < cx + w && b < cy + h && Get(img, a, b).a > 0; };
        if (solid(x - 1, y) || solid(x + 1, y) || solid(x, y - 1) || solid(x, y + 1)) add.push_back({x, y});
    }
    for (auto [x, y] : add) Put(img, x, y, color);
}

struct Look { const char* rows[13]; Color leg, boot; };
// 14x13 upper bodies facing right. A/a/L team colour, S/s skin, M/m metal, K dark,
// W white, R red, Y/y gold, B/b leather, C glow, O/o orange fur, G grey, D visor.
const Look kLooks[kFirstCreatureLook + 4] = {
    {{"....RRRRR.....", "..RRRRRRRRR...", ".RRRMMMMMMR...", ".RRMMWMMMMM...", ".RRMMMMMMMM...", ".RRMYYYYYYYY..", "..RMMKKWKKW...",
      "...MMMMKKKM...", "....mMMKKM....", ".AAYYYYYYYSS..", "AAASSYYYYSSS..", "AAaBBBYYBBBS..", "AAaBYBYBYBY..."}, {214, 158, 116, 255}, {126, 78, 46, 255}},
    {{"..............", "....KKKKKK....", "...KKKKKKKKK..", "...KKKKKKKKK..", "A.AAAAAALLLL..", "AAaKSSSSSSSK..", ".A.KSSWKSSWK..",
      "a..KKKKKKKKK..", "....KKKKKKK...", "...GKKKKKKG...", "..KKGKKKKGKK..", "..KKKGKKGKKK..", "...AAAALLLA..."}, {58, 60, 86, 255}, {40, 40, 62, 255}},
    {{".......C......", ".......m......", "...MMMMMMMM...", "..MMWWMMMMMm..", "..MKKKKKKKKm..", "..MKCCKKCCKm..", "..MKCCKKCCKm..",
      "..MKKKKKKKKm..", "...mmmmmmmm...", "..MAAAALLAAm..", ".MMAAKCCKAAMm.", ".MmAAKCCKAAmm.", "...aaaaaaaa..."}, {126, 134, 156, 255}, {82, 88, 112, 255}},
    {{"...AA.........", "...AAAA.......", "....AALA......", "....AAALA.....", "...AAAALLA....", "...YYYYYYYY...", ".AAAAAAALLLLA.",
      "...SSSSSSSS...", "...SWKSSWKS...", "...WWWSSWWW...", "..AWWWWWWWWA..", ".AAAWWWWWWAAA.", ".AaAAWWWWAAAA."}, {92, 74, 150, 255}, {96, 62, 40, 255}},
    {{"W..........W..", "WW..MMMMM..WW.", ".WWMMMWMMMWW..", "..mMMMMMMMM...", "..YYYYYYYYYY..", "...SSSSSSSS...", "...SWKSSWKS...",
      "..OOSSSSSSOO..", "..OOOOooOOOO..", ".BBOOOOOOOOB..", "BBbAOOOOOOAAB.", "BBbAAOOOOAAAS.", "...BBBYYBBB..."}, {118, 90, 62, 255}, {86, 56, 36, 255}},
    {{"...WWWWWWW....", "..WWWWWWWWWW..", ".WWWKKKKKKKW..", ".WWKDDDDDDCK..", ".WWKDDDDCCDK..", ".WWKDDDDDDDK..", ".WWWKKKKKKKW..",
      "..WWWWWWWWW...", "...GGGGGGG....", "GGWAAWWWWAAW..", "GGWWWWRCGWWW..", "GGWWWWWWWWWW..", ".GGAAAAAAAA..."}, {226, 230, 240, 255}, {156, 164, 186, 255}},
    {{"....KKKKKKK...", "....KKKKKKK...", "....AAAALLL...", "..KKKKKKKKKKK.", "...WWWWWWWW...", "...WKKWWKKW...", "...WKCWWKCW...",
      "...WWWWKWWW...", "....WKWKWW....", "...KKWWWWKK...", "..KKKRAALKKK..", "..KKWKKKKWKK..", "...KKWKKWKK..."}, {52, 46, 66, 255}, {32, 26, 42, 255}},
    {{"..O.......O...", "..OO.....OO...", "..OBO...OBO...", "..OOOOOOOOO...", "..OOOOOOOOOO..", "..OOWKOOWKO...", "..OOWKOOWKOW..",
      "..WWOOOOOWWWK.", "...WWWWWWWW...", "..AAAAAALLL...", ".AAaAAAAALO...", "..aOOOWWWOO...", "...OOOWWWO...."}, {206, 104, 44, 255}, {84, 48, 40, 255}},
    {{"....AAAAAA....", "...AAAWWAAA...", "..AAAWWWWAAA..", "..AAAAWWAAAA..", "..AWWAAAWWAA..", "..AWKWAAWKWA..", "..AAWAAAAWAA..",
      "..AASSSSSSAA..", "...ASRRRRSA...", "..SSSSSSSSSS..", ".SSSSsSSsSSSS.", ".SSYYYYYYYYSS.", "...AAALLAAA..."}, {236, 182, 138, 255}, {232, 232, 242, 255}},
    {{"..............", ".p..PPPPPP..p.", "pPpPPPPPPPPpPp", ".pPPPPPPPPPPp.", "pPPPPPPPPPPPPp", ".pPKKPPPPKKPp.", "pPPKWPPPPKWPPp",
      ".pPPPPPPPPPPp.", "..RPPKKKKPPR..", "...AAAAAAAA...", "..PAALLLLAAP..", "..PAAALLAAAP..", "...AAAAAAAA..."}, {250, 160, 198, 255}, {214, 104, 152, 255}},
    {{"....KKKKKK....", "..KKKKWWKKKK..", ".KKKKWKKWKKKK.", "KKKKKKWWKKKKKK", "..YYYYYYYYYY..", "..BSSSSSSSSS..", "..BSKKSSWKSS..",
      "..BSKKSSSSSS..", "..BBBSBBBBSB..", "..KAAWWWWAAK..", ".KKAARWWRAAKK.", ".KKAAARRAAAKS.", "...KKYYYKKK..."}, {92, 70, 60, 255}, {44, 36, 50, 255}},
    {{"..Y........Y..", "..YY......YY..", "...YYAAAAYY...", "..AAAAAAAAAA..", ".AAAYYYYYYAAA.", "AAa.SSSSSS.aAA", "Aa.SWKSSWKS.aA",
      "...SSSSSSSS...", "...KMMMMMMK...", ".AAaAAYYAAaAA.", "AAAaAAAAAAaAAA", "MMaAAYAAYAAaMM", "...aaaaaaaa..."}, {70, 62, 84, 255}, {40, 34, 50, 255}},
    {{"....BBBBBB....", "....BBBBBB....", "....BRRRRB....", "BBBBBBBBBBBBBB", ".bbbbbbbbbbbb.", "..OSSSSSSSSO..", "..OSWKSSWKSO..",
      "..OSSSSSSSSO..", "..OAAAAAAAAO..", "...BAALLAAB...", "..BBBAWWABBB..", "..SBBWWWWBBS..", "...BBBYYBBB..."}, {84, 112, 178, 255}, {120, 72, 44, 255}},
    {{"..KK......KK..", ".KKKK....KKKK.", ".KKWWWWWWWWKK.", "..WWWWWWWWWW..", "..WWWWWWWWWW..", "..WKKWWWWKKW..", "..KKWKWWKWKK..",
      "..WKKWKKWKKW..", "...WWWWWWWW...", "..KAAAAAAAAK..", ".KKAALLLLAAKK.", ".KKAAALLAAAKK.", "...AAAAAAAA..."}, {52, 50, 72, 255}, {34, 32, 50, 255}},
    {{"..VVV....VVV..", ".VWWWV..VWWWV.", ".VWKKVVVVWKKV.", ".VVVVVVVVVVVV.", ".VVVVVVVVVVVV.", ".VVVvVVVVvVVV.", ".VKVVVVVVVVKV.",
      ".VVKKKKKKKKVV.", "..VWWWWWWWWV..", "...AAWWWWAA...", "..VAAAWWAAAV..", "..VAALLLLAAV..", "...AAAAAAAA..."}, {92, 172, 74, 255}, {232, 176, 62, 255}},
    {{".Y..........Y.", ".YY........YY.", "..YYRRRRRRYY..", "...RRRRRRRR...", "..RRRRRRRRRR..", "..RYYRRRRYYR..", "..RYKRRRRYKR..",
      "..RRRRRRRRRR..", "...RWKWWKWR...", "..rAAAAAAAAr..", ".RRAALLLLAARR.", ".RRAAAYYAAARR.", "...AAAAAAAA..."}, {188, 42, 56, 255}, {70, 28, 44, 255}},
    // The body everybody shares, with plain clothes.
    {{"..............", "....bbbbbb....", "...bBBBBBBb...", "...bBBBBBBBb..", "...BSSSSSSSS..", "...SSSSSSSSS..", "...SSWKSSWKS..",
      "...SSSSSSSSS..", "....SSSSSSs...", "...AAAAAAAA...", "..AAAAAALAAA..", "..SAAAAALAAS..", "...aaaaaaaa..."}, {92, 100, 136, 255}, {58, 54, 80, 255}},
    // Creatures of the arena: guard, brute, queen and titan.
    {{"......RR......", ".....RRRR.....", "...KKKKKKKK...", "..KKKKKKKKKK..", "..KGGGGGGGGK..", "..KGKKKKKKKK..", "..KGKRRKKRRK..",
      "..KGKKKKKKKK..", "...KGGGGGGK...", "..GGKKKKKKGG..", ".GGGKKRRKKGGG.", ".KKGKKRRKKGKK.", "...GGGGGGGG..."}, {62, 60, 84, 255}, {38, 36, 54, 255}},
    {{"..............", "....vvvvvv....", "...vVVVVVVv...", "..vVVVVVVVVv..", "..VvvvVVvvvV..", "..VKKKVVKKKV..", "..VVYKVVYKVV..",
      "..VVVVvvVVVV..", "..VWKKKKKKWV..", "VVVVWKKKKWVVVV", "VVVBBVVVVBBVVV", "VvVVBBBBBBVVvV", "VV..BBYYBB..VV"}, {92, 162, 74, 255}, {94, 58, 40, 255}},
    {{"..Y...YY...Y..", "..YY.YCCY.YY..", "..YYYYCCYYYY..", "..AAAAAAAAAA..", ".AAPPPPPPPPAA.", ".AAPPPPPPPPAA.", ".AAPCKPPCKPAA.",
      "AAAPPPPPPPPAAA", "AA..PPRRPP..AA", "A..AAYYYYAA..A", "..CAALLLLAAC..", ".CCaALLLLAaCC.", "..aaaaaaaaaa.."}, {222, 96, 150, 255}, {250, 202, 84, 255}},
    {{".K..........K.", ".KK........KK.", "..KKmmmmmmKK..", "..mmmmmmmmmm..", ".mmGGGGGGGGmm.", ".mGGGGGGGGGGm.", ".mGOYGGGGOYGm.",
      ".mGGGGGGGGGGm.", "mmmGKOKOKOGmmm", "mmmmGGGGGGmmmm", "mGmGGOYYOGGmGm", "mG.GGOYYOGG.Gm", "...mGGOOGGm..."}, {112, 118, 142, 255}, {74, 50, 56, 255}}};

Color Key(char c, Color team) {
    switch (c) {
        case 'A': return team; case 'a': return Shade(team, -.35f); case 'L': return Shade(team, .32f);
        case 'S': return {236, 182, 138, 255}; case 's': return {200, 140, 104, 255};
        case 'M': return {178, 186, 206, 255}; case 'm': return {118, 126, 152, 255};
        case 'K': return {42, 40, 62, 255}; case 'G': return {112, 118, 142, 255};
        case 'W': return {244, 244, 250, 255}; case 'R': return {214, 50, 60, 255};
        case 'Y': return {250, 202, 84, 255}; case 'y': return {190, 136, 48, 255};
        case 'B': return {140, 88, 52, 255}; case 'b': return {94, 58, 40, 255};
        case 'C': return {112, 240, 255, 255}; case 'D': return {50, 88, 156, 255};
        case 'P': return {250, 160, 198, 255}; case 'p': return {222, 96, 150, 255};
        case 'V': return {112, 196, 88, 255}; case 'v': return {66, 140, 64, 255};
        case 'r': return {146, 30, 48, 255};
        case 'O': return {236, 126, 52, 255}; case 'o': return {184, 86, 36, 255};
        default: return BLANK;
    }
}

struct Leg { float foot, lift; };  // foot offset from the hip and height above the floor
struct FrameSpec { int bob, lean; Leg back, front; };
// One stride: the foot lands ahead, the body passes over it, it pushes off
// behind and comes back folded. Each leg does the same half a stride apart.
constexpr Leg kStride[8] = {{5, 0}, {2.5f, 0}, {0, 0}, {-3, 0}, {-5, 1}, {-4, 3}, {0, 3}, {4, 2}};
constexpr int kStrideBob[8] = {0, 1, 1, 0, 0, 1, 1, 0};
FrameSpec FrameOf(int f) {
    if (f >= PoseRun && f < PoseJump) { const int k = f - PoseRun; return {kStrideBob[k], 1, kStride[(k + 4) % 8], kStride[k]}; }
    switch (f) {
        case 1: return {1, 0, {-1, 0}, {1, 0}};
        case PoseJump: return {-1, 0, {-3, 0}, {3, 3}};
        case PoseFall: return {0, 0, {-3, 2}, {3, 1}};
        case PoseDash: return {2, 2, {-6, 2}, {-3, 1}};
        case PoseHurt: return {1, -1, {-2, 0}, {4, 1}};
        case PoseClimb: return {0, 0, {-2, 0}, {2, 3}};
        case PoseClimb + 1: return {0, 0, {-2, 3}, {2, 0}};
        default: return {0, 0, {-1, 0}, {1, 0}};
    }
}

// Thigh and shin with a knee that bends forward.
void DrawLeg(Image& img, int hipX, int hipY, int floorY, Leg leg, Color skin, Color boot) {
    const float hx = static_cast<float>(hipX), hy = static_cast<float>(hipY), fx = hx + leg.foot, fy = floorY - leg.lift;
    const float dx = fx - hx, dy = fy - hy, d = std::max(.5f, std::sqrt(dx * dx + dy * dy)), bone = std::max(leg.lift > 0 ? 3.4f : 2.7f, d * .5f + .01f);
    const float out = std::sqrt(std::max(0.0f, bone * bone - d * d * .25f));
    const float kx = (hx + fx) * .5f + dy / d * out, ky = (hy + fy) * .5f - dx / d * out;
    auto limb = [&](float ax, float ay, float bx, float by, Color c) {
        for (int i = 0; i <= 8; ++i) { const float t = i / 8.0f; Box(img, static_cast<int>(std::lround(ax + (bx - ax) * t)), static_cast<int>(std::lround(ay + (by - ay) * t)), 3, 1, c); }
    };
    limb(hx, hy, kx, ky, skin); limb(kx, ky, fx, fy, Shade(skin, -.1f));
    limb((kx + fx) * .5f, (ky + fy) * .5f + .5f, fx, fy, boot);
    const int footX = static_cast<int>(std::lround(fx)), footY = static_cast<int>(std::lround(fy));
    Box(img, footX, footY - 1, 3, 1, Shade(boot, .12f)); Box(img, footX, footY, 4, 1, boot);
}

constexpr int kTorsoRows = 7, kTorsoW = 16;
constexpr int kTorsoFrom[kTorsoRows] = {0, 0, 1, 1, 2, 2, 3};  // rows of the drawing, stretched
int TopOf(int frame) { return kFrameSize - 23 + FrameOf(frame).bob; }

Texture2D BuildCharacter(const Outfit& o, Color team, bool white) {
    Image img = GenImageColor(kFrameSize * PoseCount, kFrameSize, BLANK);
    const bool drawn = o.sprite.size() == static_cast<size_t>(kSpriteLetters);
    auto known = [](int part) { return part < static_cast<int>(std::size(kLooks)) ? part : kBasePart; };
    const Look &head = kLooks[known(o.head)], &chest = kLooks[known(o.chest)], &legs = kLooks[known(o.legs)];
    const int id = o.chest;  // tails and capes come with the chest
    Color leg = legs.leg, boot = legs.boot;
    if (drawn && o.legs == kOwnPart) { const Color a = Key(o.sprite[kSpriteW * kSpriteH], team), b = Key(o.sprite[kSpriteW * kSpriteH + 1], team); if (a.a) leg = a; if (b.a) boot = b; }
    for (int f = 0; f < PoseCount; ++f) {
        const FrameSpec s = FrameOf(f);
        const int cell = f * kFrameSize, ox = cell + 2, top = TopOf(f), floor = kFrameSize - 2;
        const int hip = top + kHeadRows + kTorsoRows, sway = f == 1 || (f >= PoseRun && f < PoseJump && f % 4 < 2) ? 1 : 0;
        const bool flying = f >= PoseRun && f <= PoseDash;
        // Behind the body
        if (id == 7) {  // bushy tail
            for (int i = 0; i < 7; ++i) Box(img, ox + 5 - i + (i > 4 ? 1 : 0), hip - 1 - i / 2 - sway * (i > 3), 3, 4 - (i > 5), i > 4 ? Key('W', team) : Key('O', team));
        }
        if (id == 9 || id == 15) {  // long tail
            const Color tail = Key(id == 9 ? 'P' : 'R', team);
            for (int i = 0; i < 6; ++i) Box(img, ox + 7 - i, hip - 1 + (i < 4 ? i / 2 : 3 - i) - sway * (i > 2), 2, id == 9 ? 3 - i / 3 : 1 + (i == 5), tail);
        }
        if (id == 8) for (int i = 0; i < 9; ++i) Box(img, ox + 6 - (flying ? i / 2 : i / 6), hip - 7 + i, 4, 1, Shade(team, .1f - i * .05f));
        if (id == 0 || id == 3 || id == 11)  // cape
            for (int i = 0; i < 11; ++i) Box(img, ox + 6 - (flying ? i / 2 + sway * (i > 5) : i / 5), hip - 7 + i - (flying ? i / 3 : 0), 5, 1, Shade(team, i % 3 == 2 ? -.45f : -.32f));
        // The arm behind swings against its leg.
        Color sleeve = BLANK, hand = BLANK;
        auto pixel = [&](int x, int y) { const bool top9 = y < kHeadRows, own = drawn && (top9 ? o.head : o.chest) == kOwnPart; return Key(own ? o.sprite[y * kSpriteW + x] : (top9 ? head : chest).rows[y][x], team); };
        for (int x = 1; x < 6 && !sleeve.a; ++x) sleeve = pixel(x, kHeadRows + 1);
        hand = pixel(2, kHeadRows + 2); if (!hand.a) hand = sleeve;
        const float swing = f >= PoseRun && f < PoseJump ? -s.back.foot * .9f : f == PoseJump ? 4 : f == PoseFall ? -4 : f == PoseDash ? -5 : -1;
        if (sleeve.a) for (int i = 0; i < 6; ++i) Box(img, ox + 9 + static_cast<int>(std::lround(swing * i / 5.0f)), top + kHeadRows + 1 + i - (std::fabs(swing) > 3 && i > 3), 3, 1, Shade(i < 4 ? sleeve : hand, -.35f));
        DrawLeg(img, ox + 9, hip, floor, s.back, Shade(leg, -.3f), Shade(boot, -.3f));
        DrawLeg(img, ox + 14, hip, floor, s.front, leg, boot);
        for (int y = 0; y < kTorsoRows; ++y) for (int x = 0; x < kTorsoW; ++x) {
            Color c = pixel((x * (kSpriteW - 1) + (kTorsoW - 1) / 2) / (kTorsoW - 1), kHeadRows + kTorsoFrom[y]);
            if (!c.a || (y == 0 && (x < 2 || x > kTorsoW - 3) && !pixel(x < 2 ? 0 : kSpriteW - 1, kHeadRows).a)) continue;
            // Shadow of the head, light on the chest and a darker back: volume.
            const float light = (y == 0 ? -.2f : y == 1 || y == 2 ? .07f : y > 4 ? -.1f : 0) + (x < 5 ? -.14f : x > 9 && x < 13 ? .07f : 0);
            Put(img, ox + 6 + x + (y < 3 && s.lean > 0 ? 1 : 0), top + kHeadRows + y, Shade(c, light));
        }
        for (int y = 0; y < kHeadRows; ++y) for (int x = 0; x < kSpriteW; ++x) {
            const Color c = pixel(x, y);
            if (c.a) Put(img, ox + 7 + x + s.lean, top + y, Shade(c, (y == 0 || !pixel(x, y - 1).a ? .12f : 0) + (x < 4 ? -.1f : 0) + (y == kHeadRows - 1 ? -.1f : 0)));
        }
        if (f == PoseHurt)  // closed eyes read as pain at this size
            for (int x = 10; x < 20; ++x) if (Get(img, ox + x, top + 6).r > 230 && Get(img, ox + x, top + 6).b > 230 && o.head != 5 && o.head != kOwnPart) Put(img, ox + x, top + 6, Key('K', team));
        Outline(img, cell, 0, kFrameSize, kFrameSize);
    }
    if (white) for (int i = 0; i < img.width * img.height; ++i) { Color& c = static_cast<Color*>(img.data)[i]; if (c.a) c = WHITE; }
    return Upload(img);
}

// Old stone: rounded blocks lit from above, moss, and cracks where the fire inside shows.
float StoneNoise(int x, int y) { uint32_t h = static_cast<uint32_t>(x * 374761393 + y * 668265263); h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 1023) / 1023.0f; }
void Boulder(Image& img, float cx, float cy, float rx, float ry, float square, Color base, int seed) {
    for (int y = static_cast<int>(cy - ry); y <= cy + ry; ++y) for (int x = static_cast<int>(cx - rx); x <= cx + rx; ++x) {
        const float u = (x - cx) / rx, v = (y - cy) / ry, d = std::pow(std::fabs(u), square) + std::pow(std::fabs(v), square);
        if (d > 1) continue;
        // Cells of an irregular grid are the slabs; their borders are the joints.
        float best = 1e9f, second = 1e9f; int slab = 0;
        const int gx = x / 17, gy = y / 14;
        for (int b = gy - 1; b <= gy + 1; ++b) for (int a = gx - 1; a <= gx + 1; ++a) {
            const float px = (a + .2f + .6f * StoneNoise(a + seed, b)) * 17, py = (b + .2f + .6f * StoneNoise(a, b + seed)) * 14, e = (px - x) * (px - x) + (py - y) * (py - y);
            if (e < best) { second = best; best = e; slab = a * 7 + b * 13; } else if (e < second) second = e;
        }
        const float joint = std::sqrt(second) - std::sqrt(best);
        float light = -.28f * v - .16f * u - .3f * d * d * d + .1f * (StoneNoise(slab, seed) - .5f) + (StoneNoise(x / 2, y / 2) - .5f) * .09f;
        light = std::floor(light * 9) / 9;  // few tones, like the rest of the art
        Color c = Shade(base, std::clamp(light, -.75f, .5f));
        if (joint < 1.3f) c = Shade(base, -.68f);
        else if (joint < 2.4f && light > -.2f) c = Shade(c, .16f);
        if (joint < 1.0f && StoneNoise(slab + 5, seed + 2) > .68f) c = {255, 122, 44, 255};
        if (v < -.35f && joint > 1.2f && StoneNoise(x / 3, y / 2) > .5f + .5f * (v + 1)) c = Shade({86, 138, 74, 255}, light);
        Put(img, x, y, c);
    }
}
Image BuildGiant() {
    Image img = GenImageColor(150, 240, BLANK);
    const Color stone{122, 116, 142, 255}, dark{92, 86, 116, 255}, gold{236, 180, 74, 255}, fire{255, 122, 44, 255};
    // Loose rocks that follow it instead of legs.
    Boulder(img, 75, 188, 34, 15, 2.6f, dark, 3); Boulder(img, 60, 211, 16, 11, 2.4f, dark, 9); Boulder(img, 92, 210, 13, 9, 2.4f, dark, 4); Boulder(img, 76, 229, 9, 7, 2.2f, dark, 6);
    Boulder(img, 75, 152, 44, 26, 3, dark, 2);                                                   // belly
    Boulder(img, 75, 116, 60, 36, 3.2f, stone, 1);                                               // chest
    Boulder(img, 22, 96, 21, 24, 2.6f, stone, 7); Boulder(img, 128, 96, 21, 24, 2.6f, stone, 8);  // shoulders
    for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 3; ++k) for (int y = 0; y < 14 - k * 2; ++y) Box(img, 75 + s * (46 + k * 9) - (6 - y / 3) / 2, 74 + k * 4 - y + 2, std::max(1, 6 - y / 2), 1, y > 9 ? Shade(gold, .3f) : Shade(gold, -.1f * k));  // spikes
    Boulder(img, 75, 52, 32, 33, 3.4f, stone, 5);                                                // head
    for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 40; ++k) {                              // horns
        const float t = k / 39.0f, x = 75 + s * (28 + 26 * std::sin(t * 1.9f)), y = 40 - 34 * t - 4 * std::sin(t * 3), r = 7.5f * (1 - t) + 1;
        for (int b = static_cast<int>(-r); b <= r; ++b) for (int a = static_cast<int>(-r); a <= r; ++a) if (a * a + b * b <= r * r) Put(img, static_cast<int>(x) + a, static_cast<int>(y) + b, Shade({226, 214, 186, 255}, (k / 5 % 2 ? -.22f : 0) - b * .05f + t * .1f));
    }
    // Brow, burning eyes, nose and teeth.
    for (int s = -1; s <= 1; s += 2) {
        for (int k = 0; k < 22; ++k) Box(img, 75 + s * (5 + k) - (s < 0), 46 - k / 4, 1, 7, Shade(stone, k % 6 == 5 ? -.6f : -.42f));
        for (int y = 0; y < 9; ++y) for (int x = 0; x < 16 - y; ++x) Put(img, 75 + s * (7 + x + y / 3) - (s < 0), 52 + y - x / 5, y == 0 ? Color{60, 24, 30, 255} : x > 4 && x < 10 && y > 2 && y < 6 ? Color{255, 250, 200, 255} : y < 7 ? Color{255, 196, 70, 255} : fire);
    }
    Box(img, 72, 54, 6, 11, Shade(stone, -.2f)); Box(img, 72, 54, 2, 11, Shade(stone, .15f)); Box(img, 71, 64, 8, 2, Shade(stone, -.6f));
    Box(img, 54, 69, 42, 11, {44, 20, 30, 255}); Box(img, 56, 72, 38, 5, fire); Box(img, 58, 73, 34, 2, {255, 214, 100, 255});
    for (int k = 0; k < 7; ++k) { Box(img, 55 + k * 6, 69, 4, k % 3 == 1 ? 6 : 4, {236, 226, 198, 255}); Box(img, 57 + k * 6, 76, 4, 4, {206, 192, 164, 255}); }
    // Collar and the core it shoots from.
    for (int k = -34; k <= 34; ++k) { const int y = 84 + static_cast<int>(8 * (1 - (k * k) / 1156.0f)); Box(img, 75 + k, y, 1, 6, k % 8 == 0 ? Shade(gold, -.45f) : gold); Put(img, 75 + k, y, Shade(gold, .4f)); Put(img, 75 + k, y + 5, Shade(gold, -.4f)); }
    for (int y = -21; y <= 21; ++y) for (int x = -21; x <= 21; ++x) {
        const float d = std::sqrt(static_cast<float>(x * x + y * y)); if (d > 21) continue;
        const Color c = d > 18 ? Shade(gold, y < 0 ? .1f : -.35f) : d > 15.5f ? Color{48, 24, 34, 255} : Mix({255, 250, 210, 255}, {238, 82, 40, 255}, std::floor(d / 3) / 5);
        Put(img, 75 + x, 120 + y, c);
    }
    Outline(img, 0, 0, 150, 240);
    return img;
}
Image BuildFist() {
    Image img = GenImageColor(64, 60, BLANK);
    const Color stone{128, 122, 148, 255};
    Boulder(img, 32, 30, 28, 23, 3.4f, stone, 11);
    for (int k = 0; k < 4; ++k) Boulder(img, 12 + k * 13.5f, 43, 7.5f, 13, 2.8f, Shade(stone, .06f), 13 + k);
    for (int x = 7; x < 58; ++x) { Box(img, x, 10, 1, 7, x % 9 == 0 ? Color{150, 104, 44, 255} : Color{236, 180, 74, 255}); Put(img, x, 10, {255, 226, 150, 255}); }
    Outline(img, 0, 0, 64, 60);
    return img;
}

// Weapon silhouettes, pointing right. M/m main, A/a accent, K dark, G grey, W shine, C glow.
// The grip is the 'g' pixel (painted as dark).
const std::vector<const char*> kWeaponArt[19] = {
    {"MMMMMMMM", "mMWMMMMK", "aAKK....", "gA......", "AA......"},
    {"..GGGGGGGW", ".MMMGGGGGG", "AMKMK.....", "gAK.......", "AA........"},
    {"..MMMMMMM...", "AMMWMMMMMGGG", "AmmmmKmm....", "..gA.KM.....", "..AA.KM.....", ".....KM....."},
    {"...GGGGG....", "MMMMMMMMMGGG", "MMmmmmmmA...", "M.gAAAAA....", "...AaaaA....", "....AAA....."},
    {".....K..........", "MM.MMMMMMMM.....", "MMMMWMMMMMAAGGGK", "Mm.mmmKmmmaa....", "...gA.KK........", "...AA.KK........"},
    {"......AA........", "GG.GGGGGGGG.....", "GGGMMMMMMMMMMMMW", "G..mmmKmm.AA....", "...gA.KM........", "...AA.KM........"},
    {"....CC..........", "MM.MMMMMMMMAA...", "MMMMCCCCCMMACCCW", "Mm.mmmmmmmAA....", "...gA..CC.......", "...AA..........."},
    {"...............", "...GGGGGGGGGGGG", "MMMMKKGGGGGGGGK", "MMMgKMMMMM.....", "MM..KmmmmM.....", "..............."},
    {"....KKKKK...........", ".....K.K............", "MMMMMMMMMGGGGGGGGGGK", "MMMMWMMMMmmm........", "MM.gK.KK............", "...KK..............."},
    {".........A....", ".........AA...", "MMMMMMMMMMAAGW", "MMMmmmmmmAA...", ".MgK.....A....", "..KK.....A...."},
    {".AA..AA..AA.......", "MMMMMMMMMMMMMMMMAA", "MMKCCCCCCCCCCCCCCW", "MMMMMMMMMMMMMMMMAA", "..gA.AA..AA.......", "..AA.............."},
    {"....MMMMMMMMMMAA", "AAMMMWWMMMMMMMAA", "AAMMMMMMMMMMMMKK", "AAMMMMMMMMMMMMAA", "...gAmmmmmmmm...", "...AA..........."},
    {"....AAA...........", "MMMMMMMMGGGGGGGGGG", "MMMMMWMMAGKGKGKGKK", "MMmmmmmmGGGGGGGGGG", "..gA.AAA..........", "..AA.AAA.........."},
    {"......GGGG....", ".MMMMGWWWWG...", "AMMMGWWKKWWG..", "AMMMGWWKKWWG..", ".gA..GWWWWG...", ".AA...GGGG...."},
    {"....A...........", "MMMMMMMMMMMMMMAA", "MWWWWMMMMMMMMMAK", "MMMMMMMMMMMMMMAA", "..mgA...mm......", "...AA..........."},
    {"..AAAAAAAAAAAA..", "MMKKMMKKMMMMMMMK", "MMMMMMMMMMMMMMMM", "MMKKMMKKMMMMMMMK", "..gAAAAAAAAAAA..", "..AA............"},
    {"..AAAAA.........", ".AAWAAAAGGGGG...", ".AAAAAAGMMMMMMMW", "..KKKKKGG...MM..", "...gA..KK.......", "...AA..........."},
    {"............MM..", "...........MWWM.", "AAAAAAAAAAAMWMM.", "AaagaaaaaaaMMMM.", "............MM.."},
    {".....MMMM....", "AAAAMWWMMMAA.", "AAAAMWMMMMKKK", "AAAAMMMMMMAA.", ".gA..MMMM....", ".AA.........."}};

struct Grip { int x{2}, y{3}; };
Grip GripOf(const std::vector<const char*>& art) {
    for (int y = 0; y < static_cast<int>(art.size()); ++y) for (int x = 0; art[y][x]; ++x) if (art[y][x] == 'g') return {x, y};
    return {};
}
struct SkinInks { const char* name; Color main, accent; };
constexpr SkinInks kSkins[kSkinCount] = {{"Normal", {}, {}}, {"Oro", {250, 202, 84, 255}, {190, 128, 44, 255}}, {"Rubí", {222, 50, 76, 255}, {98, 22, 46, 255}}, {"Hielo", {176, 234, 255, 255}, {78, 136, 216, 255}},
    {"Neón", {64, 226, 234, 255}, {248, 70, 170, 255}}, {"Selva", {104, 150, 76, 255}, {132, 94, 56, 255}}, {"Galaxia", {92, 66, 188, 255}, {232, 124, 250, 255}}, {"Dulce", {250, 166, 206, 255}, {255, 246, 250, 255}}, {"Obsidiana", {64, 58, 86, 255}, {255, 116, 46, 255}}};
Texture2D BuildWeapon(WeaponDef w, int skin = 0) {
    if (skin) { w.main = kSkins[skin].main; w.accent = kSkins[skin].accent; }
    const auto& art = kWeaponArt[w.art];
    const int width = static_cast<int>(std::strlen(art[0])) + 2, height = static_cast<int>(art.size()) + 2;
    Image img = GenImageColor(width, height, BLANK);
    for (int y = 0; y < height - 2; ++y) for (int x = 0; art[y][x]; ++x) {
        Color c = BLANK;
        switch (art[y][x]) {
            case 'M': c = w.main; break; case 'm': c = Shade(w.main, -.32f); break;
            case 'A': c = w.accent; break; case 'a': c = Shade(w.accent, -.35f); break;
            case 'g': c = Shade(w.accent, -.2f); break; case 'K': c = {50, 48, 66, 255}; break;
            case 'G': c = {148, 154, 174, 255}; break; case 'W': c = Shade(w.main, .72f); break;
            case 'C': c = {150, 250, 255, 255}; break; default: break;
        }
        if (skin == 6 && c.a && (x * 7 + y * 5) % 11 == 0) c = {255, 240, 255, 255};           // stars
        if (skin == 5 && art[y][x] == 'M' && (x / 2 + y) % 3 == 0) c = Shade(w.main, -.3f);     // camouflage
        if (skin == 7 && art[y][x] == 'M' && (x + y) % 4 < 2) c = w.accent;                    // stripes
        if (skin == 8 && art[y][x] == 'M' && (x * 3 + y * 4) % 9 == 0) c = w.accent;           // embers
        if (c.a) Put(img, x + 1, y + 1, y == 0 || art[y - 1][x] == '.' ? Shade(c, .14f) : c);
    }
    Outline(img, 0, 0, width, height);
    return Upload(img);
}

// 11x11 icons: "#" main colour, "o" second colour.
const char* const kPerkArt[P_COUNT] = {  // rows separated by '/'
    /*FireRate*/ "/........##/oo.#####.##/......####/........##//..oo.####/oooo.#####/..oo.####",
    /*Damage*/ ".....#/....###/...#####/..##ooo##/..#ooooo#/..#ooooo#/..##ooo##/...#####/..#######/..#o#o#o#/..#######",
    /*Range*/ "/.......oo/........oo/##.......oo/###########/###########/##.......oo/........oo/.......oo",
    /*Bounce*/ "##........#/.##......##/..##....##/...##..##/....####/.....##//ooooooooooo/.o..o..o..o",
    /*Pierce*/ ".....oo/.....oo/.....oo..#/.....oo..##/###########/###########/.....oo..##/.....oo..#/.....oo/.....oo",
    /*Multishot*/ "......##/..oo.####/......##//......##/..oo.####/......##//......##/..oo.####/......##",
    /*Mag*/ "..#######/..#ooooo#/..#ooooo#/..#######/..#ooooo#/..#ooooo#/..#######/..#ooooo#/..#ooooo#/..#######",
    /*Reload*/ "...#####..o/..##...##oo/.##.....ooo/.#.....oooo/.#//.........#/oooo.....#/ooo.....##/oo##...##/o..#####",
    /*BigShots*/ "...#####/..#######/.##oo#####/.#oo######/.#o#######/.#########/.#########/.#########/..#######/...#####",
    /*Crit*/ ".....#/.....#/...#####/..#..o..#/..#..o..#/###ooooo###/..#..o..#/..#..o..#/...#####/.....#/.....#",
    /*CritDamage*/ "#....#....#/.#...#...#/..#.....#/....ooo/...ooooo/##.ooooo.##/...ooooo/....ooo/..#.....#/.#...#...#/#....#....#",
    /*Homing*/ ".......###/......#...#/oo...#..o..#/..o..#.ooo.#/...o.#..o..#/....o.#...#/.....o.###/......oo/.......ooo/.........o",
    /*Explosive*/ ".......oo/......o..o/......#/....#####/...#######/..##o######/..#o#######/..#########/..#########/...#######/....#####",
    /*Knock*/ "/...######/..#########/o.#########/oo#########/ooo########/oo#########/o.#########/..#########/...######",
    /*Accuracy*/ "...#####/..#.....#/.#...o...#/#....o....#/#.........#/#.oo.o.oo.#/#.........#/#....o....#/.#...o...#/..#.....#/...#####",
    /*Fire*/ ".....#/.....##/....###/...#####.#/.#.######/.########/.###oo####/.##oooo###/.##oooo###/..##oo###/...#####",
    /*Ice*/ ".....#/..#..#..#/...#.#.#/....#o#/.#..ooo..#/####ooo####/.#..ooo..#/....#o#/...#.#.#/..#..#..#/.....#",
    /*Shock*/ "......####/.....####/....####/...####/..########/.....#####/.....####/....###/....##/...##/...#",
    /*Poison*/ ".....#/.....#/....###/...#####/...#####/..#######/.###o####/.##o#####/.##o#####/..#######/...#####",
    /*Element*/ "....###/...#####/...#####/....###//.oo.....##/oooo...####/oooo...####/.oo.....##",
    /*Chain*/ ".##/####/####..oo/.##.oo..o/..o......o/.........##/..o.....####/...oo...####/.##..oo..##/####/.##",
    /*ShieldCap*/ "###########/#ooooooooo#/#oooo#oooo#/#oooo#oooo#/#oo#####oo#/#oooo#oooo#/#oooo#oooo#/.#ooooooo#/..#ooooo#/...#ooo#/....###",
    /*ShieldSize*/ "/...#####/...#ooo#/.#.#ooo#.#/##.#ooo#.##/##.#ooo#.##/##.#ooo#.##/.#.#ooo#.#/....#o#/.....#",
    /*ShieldRegen*/ "/.#########/.#.......#/.#...oo..##/.#..oo...##/.#.ooooo.##/.#...oo..##/.#..oo...##/.#.......#/.#########",
    /*Mirror*/ "..####/.#oooo#....o/#oo##oo#..o/#o#ooo#.o/#oooooo#o/#ooooo#o/#oooooo#o/#oooooo#.o/#oooooo#..o/.#oooo#....o/..####",
    /*ShieldSpikes*/ "o....o....o/.o.#####.o/..#######/..#######/oo#######oo/..#######/..#######/.o.#####.o/o...###...o/.....#/.....o",
    /*Jump*/ ".....#/....###/...#####/..#######/....###//.....o/....ooo/...ooooo/..ooooooo/....ooo",
    /*JumpHeight*/ "..####/..####/..####/..####/..####/..######/..########/..########/..oooooooo//..o..o..o",
    /*Speed*/ "/....###/....####/oo..####.##/....#######/ooo.#######/..#########/oo#########/..ooooooooo",
    /*DashCooldown*/ "....###/.....#/...#####/..#..o..#/.#...o...#/.#...o...#/.#...ooo.#/.#.......#/..#.....#/...#####",
    /*DashCharge*/ "/oo...##/.oo...##/..oo...##/...oo...##/....oo...##/...oo...##/..oo...##/.oo...##/oo...##",
    /*DashGhost*/ "...#####/..#######/.#########/.##oo#oo##/.##oo#oo##/.#########/.#########/.#########/.#########/.##.###.##/.#...#...#",
    /*DashFire*/ "/..o/.oo.o..###/ooo.oo#####/.oooo######/oooo#######/.oooo######/ooo.oo#####/.oo.o..###/..o",
    /*Glide*/ "...#####/.##ooo###/##ooooo####/###########/#...#....#/.#..#...#/..#.#..#/...###/....ooo/....ooo",
    /*Stomp*/ "...####/...####/...####/...######/...#######/...#######//.o..o..o..o/..o.o.o.o/...ooooo",
    /*Health*/ "/..##...##/.####.####/#oo########/#o#########/###########/.#########/..#######/...#####/....###/.....#",
    /*Regen*/ ".......ooo/........o/..##...ooo/.####.#/#######.##/####o######/.##ooo####/..##o####/...#####/....###/.....#",
    /*Vampire*/ "/###########/###########/.##.....##/.##.....##/.#.......#/..#.....#//....o.o/...oo.oo/...oo.oo",
    /*Armor*/ ".##.....##/####...####/###########/###########/.##ooooo##/.##ooooo##/.#########/.##ooooo##/.##ooooo##/.#########/..#######",
    /*Thorns*/ ".....#/.#...#...#/..#.ooo.#/...ooooo/..ooooooo/###ooooo###/..ooooooo/...ooooo/..#.ooo.#/.#...#...#/.....#",
    /*Revive*/ "...ooooo/..o.....o/...ooooo//....###/....###/.#########/.#########/....###/....###/....###",
    /*KillHeal*/ "..#######/###ooooo###/#.#ooooo#.#/#.#ooooo#.#/.##ooooo##/...#ooo#/....###/.....#/....###/...#####/...#####",
    /*Adrenaline*/ "........##/.......####/......#..##/.....#oo#/....#oo##/...#oo##/..#oo##/...###/..#/.#/#",
    /*Luck*/ "...##.##/...#####/.##.###.##/####.#.####/#####o#####/####.o.####/.##.#o#.##/....#o##/....##o##/.......o/........o",
    /*Looter*/ "/..#######/.#ooooooo#/#ooooooooo#/###########/#ooo###ooo#/#oooo#oooo#/#ooooooooo#/#ooooooooo#/###########",
    /*Drone*/ "###.....###/.#.......#/.#########/...#ooo#/..##o#o##/..##ooo##/...#####/....###/.....o/....o.o/...o...o",
    /*Fury*/ "#.........#/##.......##/.###...###/.#########/.#oo###oo#/.##oo#oo##/.#########/.##ooooo##/..#o#o#o#/...#####",
    /*LastBullet*/ ".....#/....###/....###/...#####/...#####/...ooooo/...ooooo/...ooooo/...ooooo/..#######/..#######",
    /*Beam*/ "/###/#o###/#oo########/#ooooooooo#/#oooooooooo/#ooooooooo#/#oo########/#o###/###",
    /*Dig*/ ".....##/....####/...##..##/...#....#/..oo/.ooo.#.#.#/ooo...###/oo..#######/...###.###/..###.#.###/.###########",
};

Image BuildPerkSheet() {
    Image img = GenImageColor(11 * P_COUNT, 22, BLANK);
    for (int p = 0; p < P_COUNT; ++p) {
        int x = 0, y = 0;
        for (const char* c = kPerkArt[p]; *c; ++c) {
            if (*c == '/') { x = 0; ++y; continue; }
            if (*c != '.' && x < 11) Put(img, p * 11 + x, y + (*c == 'o' ? 11 : 0), WHITE);
            ++x;
        }
    }
    return img;
}

Image BuildChestSheet() {
    Image img = GenImageColor(24 * 10, 22, BLANK);
    for (int r = 0; r < 5; ++r) for (int open = 0; open < 2; ++open) {
        const int x = (r * 2 + open) * 24 + 2;
        const Color trim = r == 0 ? Color{170, 178, 196, 255} : RarityColor(static_cast<Rarity>(r));
        const Color wood = r == 4 ? Color{122, 60, 74, 255} : r == 3 ? Color{88, 58, 116, 255} : r == 2 ? Color{70, 82, 128, 255} : Color{146, 92, 54, 255};
        Box(img, x, 12, 20, 9, wood); Box(img, x, 18, 20, 3, Shade(wood, -.3f));
        for (int i = 4; i < 20; i += 5) Box(img, x + i, 12, 1, 9, Shade(wood, -.25f));
        if (!open) {
            Box(img, x + 1, 5, 18, 7, Shade(wood, .12f)); Box(img, x + 2, 4, 16, 1, Shade(wood, .28f));
            Box(img, x, 11, 20, 2, trim); Box(img, x + 3, 4, 2, 17, trim); Box(img, x + 15, 4, 2, 17, trim);
            Box(img, x + 8, 9, 4, 6, Shade(trim, .35f)); Box(img, x + 9, 11, 2, 2, kOutline);
        } else {
            Box(img, x + 1, 1, 18, 4, Shade(wood, -.12f)); Box(img, x + 1, 5, 18, 1, trim);
            Box(img, x + 1, 8, 18, 4, Shade(trim, .55f)); Box(img, x + 1, 11, 18, 1, trim);
            Box(img, x + 3, 12, 2, 9, trim); Box(img, x + 15, 12, 2, 9, trim); Box(img, x, 12, 20, 1, trim);
        }
        Outline(img, x - 2, 0, 24, 22);
    }
    return img;
}

struct Palette { Color a, b, c, top, topLight, accent, platform, metal; };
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
    {{92, 104, 118, 255}, {70, 80, 94, 255}, {36, 42, 56, 255}, {148, 164, 174, 255}, {216, 234, 238, 255}, {70, 230, 214, 255}, {186, 118, 48, 255}, {255, 160, 66, 255}}};
bool Metal(Theme t) { return t == Theme::Neon || t == Theme::Orbital || t == Theme::Ship; }

float Noise(int x, int y, int seed) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + static_cast<uint32_t>(seed) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return static_cast<float>((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
}

Image BuildTiles(Theme theme) {
    const int t = static_cast<int>(theme);
    const Palette& p = kPalettes[t];
    Image img = GenImageColor(16 * TcCount, 16, BLANK);
    for (int v = 0; v < 4; ++v) {
        const int ox = v * 16;
        for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) {
            Color c = p.b;
            const float n = Noise(x, y, v * 7 + t);
            if (theme == Theme::Colosseum || theme == Theme::Jungle || theme == Theme::Desert || theme == Theme::Sky || theme == Theme::Haunted) {        // stone blocks
                const int row = y / 8, shift = (row + v) % 2 ? 8 : 0, bx = (x + shift) % 16, by = y % 8;
                c = (bx < 1 || by == 7) ? p.c : by == 0 || bx == 1 ? p.a : p.b;
                if (by > 1 && by < 6 && n > .93f) c = Shade(p.b, -.15f);
                if (theme == Theme::Jungle && v == 2 && n > .6f && y < 9) c = Mix(c, p.top, .6f);
                if (theme == Theme::Desert && v == 3 && y > 1 && y < 7 && x > 4 && x < 11) c = (x + y) % 3 == 0 || y == 2 ? Mix(p.accent, p.b, .35f) : p.c;  // glyphs
                if (theme == Theme::Haunted && v == 2 && std::abs(x - 8 - y / 4) < 1) c = p.c;
            } else if (theme == Theme::Candy) {                               // sponge cake with cream and sprinkles
                c = y % 8 == 7 ? p.c : y % 8 == 6 ? Shade(p.a, .5f) : n > .9f ? p.a : p.b;
                if (v == 1 && (x * 3 + y * 5) % 23 == 0) c = p.accent;
                if (v == 2 && (x * 5 + y * 3) % 19 == 0) c = {255, 226, 110, 255};
                if (v == 3 && (x - 8) * (x - 8) + (y - 3) * (y - 3) < 8) c = {214, 52, 84, 255};
            } else if (Metal(theme)) {     // bolted panels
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
                if (v == 3 && theme == Theme::Orbital && y > 10 && y < 14) c = ((x + y) / 3) % 2 ? p.accent : p.c;
            } else {                                                          // rough rock or ice
                const float big = Noise((x + v * 5) / 4, (y + v * 3) / 3, t + v);
                c = big > .66f ? p.a : big < .28f ? Mix(p.b, p.c, .6f) : p.b;
                if (n > .95f) c = p.a;
                if (theme == Theme::Volcano && v == 3 && (x == 7 + (y / 3) % 2 || (y == 8 && x > 7 && x < 13))) c = Mix(p.accent, p.b, .25f);
                if (theme == Theme::Ice && (x + y + v * 5) % 16 == 0 && big > .4f) c = Shade(p.a, .4f);
            }
            Put(img, ox + x, y, c);
        }
        // Walkable surface, drawn over the fill
        const int sx = (TcTop + v) * 16;
        for (int x = 0; x < 16; ++x) {
            const int depth = Metal(theme) ? 2 : 3 + static_cast<int>(Noise(x / 2, v, 40 + t) * (theme == Theme::Jungle || theme == Theme::Ice || theme == Theme::Candy || theme == Theme::Sky ? 5 : 2));
            for (int y = 0; y < depth; ++y) Put(img, sx + x, y, y == 0 ? p.topLight : p.top);
            Put(img, sx + x, depth, Mix(p.c, p.b, .3f));
        }
        if (theme == Theme::Jungle) for (int i = 0; i < 3; ++i) Put(img, sx + (v * 5 + i * 6) % 16, 0, Shade(p.topLight, .35f));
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
    }
    for (int i = 0; i < 8; ++i) Outline(img, D(i), 0, 16, 16, Shade(p.c, -.55f));
    return img;
}

constexpr int kLayerW = 480, kLayerH = 270;
// Repeating ridge used by hills and mountains.
float Ridge(int x, int seed, float rough) {
    float v = 0; const float a = static_cast<float>(x) / kLayerW * 2 * PI;
    for (int k = 1; k <= 7; ++k) v += std::sin(a * k * (1 + (seed + k) % 3) + seed * 1.7f * k) / k * (k > 3 ? rough : 1);
    return v;
}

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
        case Theme::Haunted:
            if (layer == 0) { stars(80, {210, 210, 255, 255}); disc(350, 78, 34, {244, 246, 222, 255}, {204, 208, 196, 255}); disc(338, 70, 6, {214, 216, 200, 255}, {200, 202, 190, 255}); disc(362, 90, 8, {214, 216, 200, 255}, {196, 198, 188, 255}); for (int i = 0; i < 9; ++i) { const int x = 40 + static_cast<int>(rnd() * 400), y = 40 + static_cast<int>(rnd() * 90); for (int k = 0; k < 5; ++k) { Put(img, x - k, y - k % 3, {24, 20, 44, 255}); Put(img, x + k, y - k % 3, {24, 20, 44, 255}); Put(img, x + k, y - k % 3 + 1, {24, 20, 44, 255}); Put(img, x - k, y - k % 3 + 1, {24, 20, 44, 255}); } } }
            if (layer == 1) { hills(206, 14, .8f, {66, 56, 96, 255}, {44, 38, 72, 255}); const Color wall{50, 42, 78, 255}; const std::array<int, 3> parts[5] = {{96, 26, 90}, {122, 44, 66}, {166, 20, 116}, {186, 40, 60}, {226, 24, 82}}; for (const auto& [x, w, h] : parts) { Box(img, x, 210 - h, w, h, wall); for (int k = 0; k <= w / 2 + 3; ++k) Box(img, x - 3 + k, 210 - h - k, w + 6 - k * 2, 1, {36, 30, 60, 255}); for (int wy = 210 - h + 8; wy < 200; wy += 16) for (int wx = x + 5; wx < x + w - 5; wx += 10) { const bool lit = rnd() > .45f; Box(img, wx, wy, 4, 7, lit ? Color{250, 206, 96, 255} : Color{32, 26, 54, 255}); } } }
            if (layer == 2) { hills(242, 7, .9f, {44, 40, 66, 255}, {24, 20, 42, 255}); for (int i = 0; i < 5; ++i) { const int x = 30 + i * 96 + static_cast<int>(rnd() * 24), h = 80 + static_cast<int>(rnd() * 50); for (int k = 0; k < h; ++k) Box(img, x + static_cast<int>(4 * std::sin(k * .07f + i)), 244 - k, 7 - k * 5 / h, 1, {28, 22, 44, 255}); for (int b = 0; b < 6; ++b) for (int k = 0; k < 24; ++k) Box(img, x + 2 + (b % 2 ? k : -k), 244 - h * (b + 4) / 10 - k * (b + 2) / 5 + static_cast<int>(2 * std::sin(k * .5f)), 2, 2, {28, 22, 44, 255}); } for (int i = 0; i < 8; ++i) { const int x = 12 + i * 60; Box(img, x, 230, 12, 16, {60, 56, 84, 255}); Box(img, x + 1, 228, 10, 2, {76, 72, 102, 255}); Box(img, x + 5, 233, 2, 7, {36, 32, 56, 255}); Box(img, x + 3, 235, 6, 2, {36, 32, 56, 255}); } }
            break;
    }
    return img;
}
}  // namespace

void Art::Load() {
    for (int i = 0; i < kWeaponCount; ++i) weapons_[i] = BuildWeapon(Weapon(i));
    Image p = BuildPerkSheet(); perks_ = Upload(p);
    Image c = BuildChestSheet(); chests_ = Upload(c);
    Image giant = BuildGiant(); giant_ = Upload(giant);
    Image fist = BuildFist(); fist_ = Upload(fist);
    Image g = GenImageColor(64, 64, BLANK);
    for (int y = 0; y < 64; ++y) for (int x = 0; x < 64; ++x) {
        const float d = std::sqrt((x - 31.5f) * (x - 31.5f) + (y - 31.5f) * (y - 31.5f)) / 32;
        const float v = std::max(0.0f, 1 - d);
        Put(g, x, y, {255, 255, 255, static_cast<unsigned char>(255 * std::floor(v * v * 8) / 8)});  // stepped: keeps the pixel look
    }
    glow_ = Upload(g);
}

void Art::Unload() {
    for (auto& [k, t] : characters_) UnloadTexture(t);
    for (auto& [k, t] : silhouettes_) UnloadTexture(t);
    characters_.clear(); silhouettes_.clear();
    for (auto& [k, t] : skins_) UnloadTexture(t);
    skins_.clear();
    for (auto& t : weapons_) { if (t.id) UnloadTexture(t); t = {}; }
    for (int i = 0; i < kThemeCount; ++i) if (themeReady_[i]) { UnloadTexture(themes_[i].tiles); for (auto& l : themes_[i].layers) UnloadTexture(l); themeReady_[i] = false; }
    for (Texture2D* t : {&perks_, &chests_, &glow_, &giant_, &fist_}) { if (t->id) UnloadTexture(*t); *t = {}; }
}

namespace {
std::string OutfitKey(const Outfit& o, int color) { return std::string{static_cast<char>(o.head), static_cast<char>(o.chest), static_cast<char>(o.legs), static_cast<char>(color)} + o.sprite; }
}
const char* SkinName(int skin) { return kSkins[std::clamp(skin, 0, kSkinCount - 1)].name; }
Color InkColor(char letter, int color) { return Key(letter, kTeamColors[std::clamp(color, 0, kColorCount - 1)]); }
std::string SpriteOf(const Outfit& o) {
    const bool drawn = o.sprite.size() == static_cast<size_t>(kSpriteLetters);
    std::string s;
    for (int y = 0; y < kSpriteH; ++y) for (int x = 0; x < kSpriteW; ++x) {
        const int part = y < kHeadRows ? o.head : o.chest;
        s += part == kOwnPart ? (drawn ? o.sprite[y * kSpriteW + x] : '.') : kLooks[std::min(part, kBasePart)].rows[y][x];
    }
    if (o.legs == kOwnPart && drawn) return s + o.sprite.substr(kSpriteW * kSpriteH);
    // The nearest letters to the colours of the trousers and the boots.
    for (Color want : {kLooks[std::min<int>(o.legs, kBasePart)].leg, kLooks[std::min<int>(o.legs, kBasePart)].boot}) {
        char best = 'K'; int distance = 1 << 30;
        for (const char* k = kSpriteInks + 1; *k; ++k) { if (*k == 'A' || *k == 'a' || *k == 'L') continue; const Color c = Key(*k, WHITE); const int d = (c.r - want.r) * (c.r - want.r) + (c.g - want.g) * (c.g - want.g) + (c.b - want.b) * (c.b - want.b); if (d < distance) { distance = d; best = *k; } }
        s += best;
    }
    return s;
}

Texture2D Art::Character(const Outfit& outfit, int color) {
    color = std::clamp(color, 0, kColorCount - 1);
    if (characters_.size() > 220) { rlDrawRenderBatchActive(); for (auto& [k, t] : characters_) UnloadTexture(t); characters_.clear(); }  // someone drawing leaves many behind
    auto [it, added] = characters_.try_emplace(OutfitKey(outfit, color));
    if (added) it->second = BuildCharacter(outfit, kTeamColors[color], false);
    return it->second;
}

void Art::DrawCharacter(const Outfit& outfit, int color, int frame, Vector2 feet, bool left, Color tint, float scale, bool silhouette) {
    Texture2D t;
    if (silhouette) {
        if (silhouettes_.size() > 220) { rlDrawRenderBatchActive(); for (auto& [k, old] : silhouettes_) UnloadTexture(old); silhouettes_.clear(); }
        auto [it, added] = silhouettes_.try_emplace(OutfitKey(outfit, 0));
        if (added) it->second = BuildCharacter(outfit, WHITE, true);
        t = it->second;
    } else t = Character(outfit, color);
    const float s = static_cast<float>(kFrameSize);
    DrawTexturePro(t, {frame * s, 0, left ? -s : s, s}, {feet.x - s * scale * .5f, feet.y - (s - 1) * scale, s * scale, s * scale}, {}, 0, tint);
}

int NeckRow(int frame) { return TopOf(std::clamp(frame, 0, PoseCount - 1)) + kHeadRows; }

void Art::DrawArm(const Outfit& o, int color, Vector2 shoulder, Vector2 hand, float scale, Color tint) {
    const bool own = o.chest == kOwnPart && o.sprite.size() == static_cast<size_t>(kSpriteLetters);
    const Look& chest = kLooks[o.chest < static_cast<int>(std::size(kLooks)) ? o.chest : kBasePart];
    const Color team = kTeamColors[std::clamp(color, 0, kColorCount - 1)];
    auto pixel = [&](int x, int y) { return Key(own ? o.sprite[y * kSpriteW + x] : chest.rows[y][x], team); };
    Color sleeve = BLANK; for (int x = 1; x < 6 && !sleeve.a; ++x) sleeve = pixel(x, kHeadRows + 1);
    Color palm = pixel(2, kHeadRows + 2); if (!palm.a) palm = sleeve;
    if (!sleeve.a) return;
    sleeve = Shade(sleeve, .1f);
    auto tinted = [&](Color c) { return ColorTint(c, tint); };
    // The elbow hangs a little below the straight line.
    const Vector2 elbow{(shoulder.x + hand.x) * .5f, (shoulder.y + hand.y) * .5f + 2 * scale};
    const float w = 3 * scale;
    for (int pass = 0; pass < 2; ++pass) {
        const float t = pass ? w : w + 2; const Color a = pass ? sleeve : kOutline, b = pass ? Shade(sleeve, -.12f) : kOutline;
        DrawLineEx(shoulder, elbow, t, tinted(a)); DrawLineEx(elbow, hand, t, tinted(b)); DrawRectangleRec({elbow.x - t * .5f, elbow.y - t * .5f, t, t}, tinted(b));
        DrawRectangleRec({hand.x - t * .5f, hand.y - t * .5f, t, t}, tinted(pass ? palm : kOutline));
    }
}

Texture2D Art::WeaponTexture(int weapon, int skin) {
    weapon = std::clamp(weapon, 0, kWeaponCount - 1);
    if (skin <= 0 || skin >= kSkinCount) return weapons_[weapon];
    auto [it, added] = skins_.try_emplace(skin * 256 + weapon);
    if (added) it->second = BuildWeapon(Weapon(weapon), skin);
    return it->second;
}

void Art::DrawWeapon(int weapon, Vector2 hand, float angle, float scale, Color tint, int skin) {
    const Texture2D t = WeaponTexture(weapon, skin);
    const Grip g = GripOf(kWeaponArt[Weapon(weapon).art]);
    const bool flip = std::cos(angle) < 0;
    const float w = static_cast<float>(t.width), h = static_cast<float>(t.height), gy = flip ? h - g.y - 1.5f : g.y + 1.5f;
    DrawTexturePro(t, {0, 0, w, flip ? -h : h}, {hand.x, hand.y, w * scale, h * scale}, {(g.x + 1.5f) * scale, gy * scale}, angle * RAD2DEG, tint);
}

void Art::DrawWeaponIcon(int weapon, Rectangle box, Color tint, int skin) {
    const Texture2D t = WeaponTexture(weapon, skin);
    const float s = std::max(1.0f, std::floor(std::min(box.width / t.width, box.height / t.height)));
    DrawTexturePro(t, {0, 0, static_cast<float>(t.width), static_cast<float>(t.height)},
        {std::floor(box.x + (box.width - t.width * s) * .5f), std::floor(box.y + (box.height - t.height * s) * .5f), t.width * s, t.height * s}, {}, 0, tint);
}

void Art::DrawPerkIcon(int perk, Vector2 at, float scale, Color main, Color second) {
    const Rectangle d{at.x, at.y, 11 * scale, 11 * scale};
    DrawTexturePro(perks_, {perk * 11.0f, 0, 11, 11}, {d.x + scale, d.y + scale, d.width, d.height}, {}, 0, ColorAlpha(BLACK, .5f * main.a / 255.0f));
    DrawTexturePro(perks_, {perk * 11.0f, 0, 11, 11}, d, {}, 0, main);
    DrawTexturePro(perks_, {perk * 11.0f, 11, 11, 11}, d, {}, 0, second);
}

const ThemeArt& Art::Theme(royale::Theme theme) {
    const int i = static_cast<int>(theme);
    if (!themeReady_[i]) {
        static const Color sky[kThemeCount][3] = {{{92, 98, 168, 255}, {250, 178, 124, 255}, {255, 226, 170, 255}}, {{18, 12, 46, 255}, {92, 38, 116, 255}, {150, 200, 255, 255}},
            {{120, 200, 206, 255}, {214, 236, 190, 255}, {210, 255, 160, 255}}, {{32, 14, 34, 255}, {146, 44, 42, 255}, {255, 150, 70, 255}},
            {{24, 36, 92, 255}, {128, 176, 226, 255}, {240, 250, 255, 255}}, {{8, 8, 24, 255}, {30, 30, 66, 255}, {170, 200, 255, 255}},
            {{74, 128, 196, 255}, {255, 214, 146, 255}, {255, 232, 170, 255}}, {{70, 140, 236, 255}, {198, 232, 255, 255}, {255, 255, 255, 255}},
            {{16, 14, 40, 255}, {70, 58, 104, 255}, {160, 255, 140, 255}}, {{134, 178, 250, 255}, {255, 206, 228, 255}, {255, 255, 255, 255}},
            {{12, 8, 30, 255}, {52, 26, 66, 255}, {150, 230, 224, 255}}};
        ThemeArt& t = themes_[i];
        t.skyTop = sky[i][0]; t.skyBottom = sky[i][1]; t.dust = sky[i][2];
        const bool toxic = Metal(theme) || theme == Theme::Haunted, water = theme == Theme::Ice;
        t.lavaA = toxic ? Color{90, 230, 110, 255} : water ? Color{120, 214, 255, 255} : Color{255, 118, 36, 255};
        t.lavaB = toxic ? Color{28, 130, 84, 255} : water ? Color{50, 110, 200, 255} : Color{196, 44, 32, 255};
        t.lavaLight = toxic ? Color{214, 255, 170, 255} : water ? Color{236, 252, 255, 255} : Color{255, 224, 110, 255};
        if (theme == Theme::Candy) { t.lavaA = {140, 80, 52, 255}; t.lavaB = {88, 46, 36, 255}; t.lavaLight = {214, 156, 110, 255}; }
        Image tiles = BuildTiles(theme); t.tiles = Upload(tiles);
        for (int l = 0; l < 3; ++l) { Image layer = BuildLayer(theme, l); t.layers[l] = Upload(layer); SetTextureWrap(t.layers[l], TEXTURE_WRAP_REPEAT); }
        themeReady_[i] = true;
    }
    return themes_[i];
}

void Art::DrawChest(Rarity rarity, bool open, Vector2 ground, float scale, Color tint) {
    DrawTexturePro(chests_, {(static_cast<int>(rarity) * 2 + open) * 24.0f, 0, 24, 22}, {ground.x - 12 * scale, ground.y - 21 * scale, 24 * scale, 22 * scale}, {}, 0, tint);
}

void Art::DrawGlow(Vector2 at, float radius, Color color) {
    DrawTexturePro(glow_, {0, 0, 64, 64}, {at.x - radius, at.y - radius, radius * 2, radius * 2}, {}, 0, color);
}

RenderTexture2D Art::BakeMap(const world::Map& map, royale::Theme theme) {
    const int w = world::MapWidth(map), h = world::MapHeight(map);
    RenderTexture2D rt = LoadRenderTexture(w * 16, h * 16);
    SetTextureFilter(rt.texture, TEXTURE_FILTER_POINT);
    PaintMap(rt, map, theme, 0, 0, w, h);
    return rt;
}

void Art::RepaintMap(RenderTexture2D& baked, const world::Map& map, royale::Theme theme, int x, int y) {
    PaintMap(baked, map, theme, std::max(0, x - 7), std::max(0, y - 7), std::min(world::MapWidth(map), x + 8), std::min(world::MapHeight(map), y + 20));
}

void Art::PaintMap(const RenderTexture2D& rt, const world::Map& map, royale::Theme theme, int x0, int y0, int x1, int y1) {
    const ThemeArt& art = Theme(theme);
    const Palette& p = kPalettes[static_cast<int>(theme)];
    const int w = world::MapWidth(map), h = world::MapHeight(map);
    auto solid = [&](int x, int y) { return x < 0 || y < 0 || x >= w || y >= h || world::IsSolid(map, x, y); };
    auto cell = [&](int c, int x, int y, Color tint = WHITE) { DrawTextureRec(art.tiles, {c * 16.0f, 0, 16, 16}, {x * 16.0f, y * 16.0f}, tint); };
    BeginTextureMode(rt);
    BeginScissorMode(x0 * 16, y0 * 16, (x1 - x0) * 16, (y1 - y0) * 16);
    ClearBackground(BLANK);
    // Translucent shading must darken the colour without punching holes in the texture alpha.
    rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ONE, RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    // Rooms get a back wall: somewhere with walls at both sides and a roof.
    const int room = theme == Theme::Sky ? 14 : theme == Theme::Candy ? 18 : 22;  // widest indoor space
    auto wall = [&](int x, int y, int dir) { for (int d = 1; d <= room; ++d) for (int k = -4; k <= 4; ++k) { const int a = x + d * dir, b = y + k; if (a < 0 || a >= w) return false; if (b > 0 && b < h - 1 && world::IsSolid(map, a, b)) return true; } return false; };
    for (int y = std::max(1, y0); y < y1; ++y) for (int x = std::max(1, x0); x < std::min(w - 1, x1); ++x) {
        if (solid(x, y) || !wall(x, y, -1) || !wall(x, y, 1)) continue;
        bool roof = false; for (int k = 1; k < 26 && y - k > 0 && !roof; ++k) roof = world::IsSolid(map, x, y - k);
        if (!roof) continue;
        DrawRectangle(x * 16, y * 16, 16, 16, ColorAlpha(Shade(p.c, -.38f), .62f));
        DrawRectangle(x * 16, y * 16 + 15, 16, 1, ColorAlpha(Shade(p.c, -.6f), .4f));
        if ((x * 7 + y * 3) % 4 == 0) DrawRectangle(x * 16, y * 16, 1, 16, ColorAlpha(Shade(p.c, -.6f), .4f));
        if (theme == Theme::Neon && y % 4 == 2 && x % 3 == 0 && Noise(x, y, 5) > .35f) DrawRectangle(x * 16 + 3, y * 16 + 2, 10, 8, ColorAlpha(Noise(x, y, 9) > .5f ? Color{250, 190, 110, 255} : Color{90, 220, 240, 255}, .2f));
    }
    // Posts behind the platforms, so they look built instead of floating.
    auto platform = [&](int x, int y) { return y >= 0 && y < h && x >= 0 && x < w && world::IsPlatform(map, x, y); };
    const Color post = Shade(p.c, Metal(theme) ? .06f : -.18f);
    for (int y = std::max(0, y0 - 16); y < y1; ++y) for (int x = x0; x < x1; ++x) {
        if (!platform(x, y)) continue;
        int run = 0; while (platform(x - run - 1, y)) ++run;
        const bool last = !platform(x + 1, y);
        if (!(run == 1 || (last && run > 2) || (run % 9 == 5 && run > 2)) || (last && run % 9 < 3 && run > 5)) continue;
        int end = y + 1; while (end < h && !solid(x, end) && !platform(x, end) && end - y < 16) ++end;
        if (end >= h || end - y >= 16) continue;
        DrawRectangle(x * 16 + 6, y * 16 + 4, 4, (end - y) * 16 - 4, post);
        DrawRectangle(x * 16 + 6, y * 16 + 4, 1, (end - y) * 16 - 4, Shade(post, .18f));
        DrawRectangle(x * 16 + 4, end * 16 - 3, 8, 3, post);
        for (int k = 0; k < 5; ++k) { DrawRectangle(x * 16 + 1 + k, y * 16 + 5 + k, 2, 2, post); DrawRectangle(x * 16 + 13 - k, y * 16 + 5 + k, 2, 2, post); }
    }
    for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) {
        const char t = map.rows[y][x];
        const float n = Noise(x, y, 77);
        const float X = x * 16.0f, Y = y * 16.0f;
        if (solid(x, y)) {
            cell(TcFill + (n < .72f ? 0 : n < .84f ? 1 : n < .94f ? 2 : 3), x, y);
            // Deep rock gets darker, so the playable space stands out.
            int depth = 4;
            for (int dy = -3; dy <= 3; ++dy) for (int dx = -3; dx <= 3; ++dx) if (!solid(x + dx, y + dy)) depth = std::min(depth, std::max(std::abs(dx), std::abs(dy)));
            if (depth > 1) DrawRectangle(x * 16, y * 16, 16, 16, ColorAlpha(Shade(p.c, -.55f), .24f * (depth - 1)));
            if (!solid(x, y - 1)) cell(TcTop + static_cast<int>(n * 3.99f), x, y);
            if (!solid(x, y + 1)) { DrawRectangleRec({X, Y + 13, 16, 3}, ColorAlpha(Shade(p.c, -.5f), .75f)); }
            if (!solid(x - 1, y)) DrawRectangleRec({X, Y, 1, 16}, Shade(p.a, .25f));
            if (!solid(x + 1, y)) DrawRectangleRec({X + 14, Y, 2, 16}, Shade(p.c, -.3f));
        } else {
            const bool floor = solid(x, y + 1), roof = solid(x, y - 1) && y > 0;
            if (t == '.' && floor && n < .10f) cell(TcDecor + static_cast<int>(n * 29.9f), x, y);
            if (t == '.' && roof && !floor && n > .90f) cell(TcDecor + 4, x, y);
            if (t == '.' && floor) DrawRectangleRec({X, Y + 14, 16, 2}, ColorAlpha(BLACK, .16f));
            if (t == '.' && roof) DrawRectangleGradientV(x * 16, y * 16, 16, 10, ColorAlpha(BLACK, .28f), BLANK);
            if (t == '=' || t == '-') cell(TcPlatform, x, y);
            if (world::IsLadder(map, x, y)) cell(TcLadder, x, y);
        }
    }
    EndBlendMode();
    EndScissorMode();
    EndTextureMode();
}

}  // namespace ac::royale

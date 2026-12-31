#include "royale/ArtKit.h"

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

struct SetArt { const char* rows[13]; Color leg, boot; };
// 14x13 upper bodies facing right. A/a/L team colour, S/s skin, M/m metal, K dark,
// W white, R red, Y/y gold, B/b leather, C glow, O/o orange fur, G grey, D visor.
const SetArt kSets[kCharacterCount + 1 + 4] = {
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

struct Clothes { const char* head; const char* chest; Color cloth, leg, boot; int cut; };
const Clothes kClothes[] = {
#include "royale/ArtClothes.inc"
};
static_assert(sizeof(kClothes) / sizeof(Clothes) == kPartCount - kBasePart - 1, "every piece needs a drawing");
struct Beast { const char* art; Color leg, boot; int cut; };
const Beast kBeasts[] = {
#include "royale/ArtBeasts.inc"
};
// Any set, ready to paint. Without a cloth colour it takes the one of whoever wears it.
struct Look { std::array<std::string, kSpriteH> rows; Color cloth{}, leg{}, boot{}; int cut{0}; };
const Look& LookOf(int id) {
    static const std::map<int, Look> all = [] {
        constexpr Color cloth[kBasePart + 1] = {{190, 48, 56, 255}, {206, 50, 66, 255}, {240, 150, 50, 255}, {112, 78, 206, 255}, {64, 110, 180, 255}, {240, 130, 50, 255}, {214, 60, 140, 255}, {60, 146, 112, 255},
            {44, 100, 220, 255}, {70, 190, 190, 255}, {60, 80, 166, 255}, {176, 40, 54, 255}, {40, 160, 170, 255}, {90, 180, 90, 255}, {230, 170, 60, 255}, {84, 44, 70, 255}, {62, 160, 122, 255}};
        constexpr int cut[kBasePart + 1] = {8, 0, 8, 6, 9, 2, 0, 9, 4, 9, 4, 8, 4, 9, 9, 9, 0};
        std::map<int, Look> m;
        auto split = [](Look& l, const char* art, int row) { for (const char* c = art; *c; ++c) { if (*c == '/') ++row; else l.rows[row] += *c; } };
        for (int i = 0; i < static_cast<int>(std::size(kSets)); ++i) {
            Look l; for (int y = 0; y < kSpriteH; ++y) l.rows[y] = kSets[i].rows[y];
            l.leg = kSets[i].leg; l.boot = kSets[i].boot;
            if (i <= kBasePart) { l.cloth = cloth[i]; l.cut = cut[i]; }
            m[i <= kBasePart ? i : kFirstCreatureLook + i - kBasePart - 1] = l;
        }
        for (int i = 0; i < static_cast<int>(std::size(kClothes)); ++i) { Look l{{}, kClothes[i].cloth, kClothes[i].leg, kClothes[i].boot, kClothes[i].cut}; split(l, kClothes[i].head, 0); split(l, kClothes[i].chest, kHeadRows); m[kBasePart + 1 + i] = l; }
        for (int i = 0; i < static_cast<int>(std::size(kBeasts)); ++i) { Look l{{}, {118, 70, 172, 255}, kBeasts[i].leg, kBeasts[i].boot, kBeasts[i].cut}; split(l, kBeasts[i].art, 0); m[kFirstCreatureLook + 4 + i] = l; }
        return m;
    }();
    const auto it = all.find(id);
    return it == all.end() ? all.at(kBasePart) : it->second;
}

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
// cut: 0 plain, 1 side stripe, 2 knee pads, 3 shorts, 4 high boots, 5 hoops, 7 torn, 8 armour, 9 paws.
void DrawLeg(Image& img, int hipX, int hipY, int floorY, Leg leg, Color skin, Color boot, int cut = 0) {
    const float hx = static_cast<float>(hipX), hy = static_cast<float>(hipY), fx = hx + leg.foot, fy = floorY - leg.lift;
    const float dx = fx - hx, dy = fy - hy, d = std::max(.5f, std::sqrt(dx * dx + dy * dy)), bone = std::max(leg.lift > 0 ? 3.4f : 2.7f, d * .5f + .01f);
    const float out = std::sqrt(std::max(0.0f, bone * bone - d * d * .25f));
    const float kx = (hx + fx) * .5f + dy / d * out, ky = (hy + fy) * .5f - dx / d * out;
    auto limb = [&](float ax, float ay, float bx, float by, Color c) {
        for (int i = 0; i <= 8; ++i) { const float t = i / 8.0f; Box(img, static_cast<int>(std::lround(ax + (bx - ax) * t)), static_cast<int>(std::lround(ay + (by - ay) * t)), 3, 1, c); }
    };
    limb(hx, hy, kx, ky, skin); limb(kx, ky, fx, fy, cut == 3 ? Color{226, 172, 130, 255} : Shade(skin, -.1f));
    const float high = cut == 4 ? .85f : cut == 9 ? .2f : .5f;
    limb(fx + (kx - fx) * high, fy + (ky - fy) * high + .5f, fx, fy, boot);
    const int footX = static_cast<int>(std::lround(fx)), footY = static_cast<int>(std::lround(fy)), kneeX = static_cast<int>(std::lround(kx)), kneeY = static_cast<int>(std::lround(ky));
    if (cut == 1) for (int i = 0; i <= 8; ++i) { const float t = i / 8.0f; Put(img, static_cast<int>(std::lround(hx + (kx - hx) * t)) + 1, static_cast<int>(std::lround(hy + (ky - hy) * t)), Shade(skin, .55f)); }
    if (cut == 2) Box(img, kneeX + 1, kneeY - 1, 2, 2, Shade(boot, .35f));
    if (cut == 5) for (int i = 0; i <= 8; i += 4) { const float t = i / 8.0f; Box(img, static_cast<int>(std::lround(hx + (kx - hx) * t)), static_cast<int>(std::lround(hy + (ky - hy) * t)), 3, 1, boot); }
    if (cut == 7) Box(img, kneeX + 1, kneeY, 2, 1, Shade(skin, .5f));
    if (cut == 8) { Box(img, kneeX, kneeY - 1, 3, 1, Shade(skin, .5f)); Put(img, static_cast<int>(std::lround(hx)) + 1, static_cast<int>(std::lround(hy)) + 1, Shade(skin, .35f)); }
    Box(img, footX, footY - 1, 3, 1, Shade(boot, .12f)); Box(img, footX, footY, 4, 1, boot);
}

constexpr int kTorsoRows = 7, kTorsoW = 16;
constexpr int kTorsoFrom[kTorsoRows] = {0, 0, 1, 1, 2, 2, 3};  // rows of the drawing, stretched
int TopOf(int frame) { return kFrameSize - 23 + FrameOf(frame).bob; }

// What somebody carries behind. x, y: where the shoulders are; lift: the body flies or runs.
void DrawBack(Image& img, int id, int x, int y, bool flying, int sway) {
    auto cape = [&](Color c, Color edge) { for (int i = 0; i < 12; ++i) { const int at = x - 1 - (flying ? i / 2 + sway * (i > 5) : i / 5); Box(img, at, y + i - (flying ? i / 3 : 0), 5, 1, Shade(c, i % 3 == 2 ? -.2f : 0)); Put(img, at, y + i - (flying ? i / 3 : 0), edge); if (i == 11) Box(img, at, y + i - (flying ? i / 3 : 0), 5, 1, edge); } };
    auto wing = [&](Color c, Color edge, bool bat) {
        const int up = flying ? 3 + sway * 2 : 0;
        for (int i = 0; i < 9; ++i) {
            const int h = bat ? 7 - (i % 3 == 2 ? 3 : 0) - i / 4 : 8 - i / 2, top = y - (i * up) / 5 + (i > 6 ? 1 : 0) - 2;
            Box(img, x + 2 - i, top, 1, h, i % 3 == 2 ? edge : c); Put(img, x + 2 - i, top, Shade(edge, .3f));
        }
    };
    switch (id) {
        case 1: cape({206, 44, 56, 255}, {150, 26, 44, 255}); break;
        case 2: cape({96, 52, 170, 255}, {250, 202, 84, 255}); break;
        case 3: wing({246, 246, 252, 255}, {200, 212, 236, 255}, false); break;
        case 4: wing({92, 40, 84, 255}, {42, 24, 50, 255}, true); break;
        case 5: Box(img, x - 3, y, 6, 8, {58, 130, 96, 255}); Box(img, x - 3, y, 6, 2, {84, 166, 122, 255}); Box(img, x - 4, y + 4, 4, 4, {44, 100, 78, 255}); Box(img, x - 3, y + 5, 2, 1, {250, 202, 84, 255}); break;
        case 6: Box(img, x - 3, y - 1, 3, 8, {190, 198, 216, 255}); Box(img, x + 1, y - 1, 2, 8, {150, 158, 182, 255}); Box(img, x - 3, y - 2, 3, 1, {230, 70, 60, 255}); Box(img, x - 2, y + 7, 2, flying ? 5 : 2, {255, 170, 60, 255}); if (flying) Box(img, x - 2, y + 7, 1, 3, {255, 240, 170, 255}); break;
        case 7: Disc(img, x + .0f, y + 4.0f, 5, 5.4f, {70, 146, 78, 255}); Disc(img, x - .5f, y + 3.5f, 3, 3.2f, {110, 186, 96, 255}); Put(img, x - 1, y + 3, {70, 146, 78, 255}); Put(img, x + 1, y + 5, {70, 146, 78, 255}); break;
        case 8: for (int i = 0; i < 8; ++i) Box(img, x + 1 - i, y + 7 - i / 2 - sway * (i > 3), 3, 4 - (i > 6), i > 5 ? Color{244, 244, 250, 255} : Color{236, 126, 52, 255}); break;
        case 9: for (int i = 0; i < 15; ++i) Box(img, x - 5 + i / 2, y + 9 - i, 2, 1, i < 10 ? Color{206, 214, 232, 255} : i == 10 ? Color{250, 202, 84, 255} : Color{94, 58, 40, 255}); Box(img, x - 2, y - 1, 5, 1, {250, 202, 84, 255}); break;
        case 10: for (int i = 0; i < 6; ++i) Put(img, x - 2 - i / 3 - (flying ? i / 3 : 0), y + 3 - i, {220, 220, 232, 255}); Disc(img, x - 4.0f - (flying ? 1 : 0), y - 5.0f, 3.4f, 4, {240, 70, 90, 255}); Put(img, x - 5 - flying, y - 7, {255, 200, 210, 255}); break;
        case 11: wing({90, 180, 250, 255}, {40, 60, 130, 255}, false); for (int i = 0; i < 3; ++i) Box(img, x - 1 - i * 2, y + 1 + i % 2, 1, 2, {255, 220, 110, 255}); break;
        case 12: Box(img, x, y - 10, 1, 17, {150, 104, 66, 255}); for (int i = 0; i < 7; ++i) Box(img, x - 1 - i, y - 10 + (i + sway) % 3 / 2, 1, 5, i % 4 < 2 ? Color{250, 202, 84, 255} : Color{214, 50, 60, 255}); break;
        case 13: for (int i = 0; i < 9; ++i) { Box(img, x + 1 - i, y + 5 + i / 2 - sway * (i > 5), 2, 4 - i / 3, {84, 172, 96, 255}); if (i % 3 == 0) Put(img, x + 1 - i, y + 4 + i / 2 - sway * (i > 5), {250, 202, 84, 255}); } break;
        case 14: Box(img, x - 3, y - 3, 4, 10, {240, 240, 246, 255}); Box(img, x - 2, y - 5, 2, 2, {230, 60, 60, 255}); Box(img, x - 4, y + 4, 1, 4, {230, 60, 60, 255}); Box(img, x + 1, y + 4, 1, 4, {230, 60, 60, 255}); Box(img, x - 2, y, 2, 2, {112, 240, 255, 255}); if (flying) Box(img, x - 2, y + 7, 2, 4, {255, 170, 60, 255}); break;
        case 15: for (int i = 0; i < 9; ++i) Box(img, x - 3 + i / 3, y + 7 - i, 3, 1, {140, 88, 52, 255}); for (int i = 0; i < 3; ++i) { Box(img, x - 1 + i, y - 4 - i % 2, 1, 3, {220, 220, 232, 255}); Put(img, x - 1 + i, y - 4 - i % 2, {230, 60, 70, 255}); } break;
        case 16: Disc(img, x - 1.0f, y + 5.0f, 3, 3.4f, {176, 120, 74, 255}); Disc(img, x - 1.0f, y + .5f, 2.8f, 2.6f, {190, 132, 84, 255}); Put(img, x - 4, y - 2, {176, 120, 74, 255}); Put(img, x + 1, y - 2, {176, 120, 74, 255}); Put(img, x - 2, y, kOutline); Put(img, x, y, kOutline); Box(img, x - 2, y + 3, 3, 1, {214, 50, 60, 255}); break;
        default: break;
    }
}

Texture2D BuildCharacter(const Outfit& o, Color team, bool white) {
    Image img = GenImageColor(kFrameSize * PoseCount, kFrameSize, BLANK);
    const bool drawn = o.sprite.size() == static_cast<size_t>(kSpriteLetters);
    const Look &head = LookOf(o.head), &chest = LookOf(o.chest), &legs = LookOf(o.legs);
    const int id = o.back ? -1 : o.chest;  // some chests bring their own tail or cape
    const Color cloth = chest.cloth.a && !(drawn && o.chest == kOwnPart) ? chest.cloth : team;
    const int cut = drawn && o.legs == kOwnPart ? 0 : legs.cut;
    Color leg = legs.leg, boot = legs.boot;
    if (drawn && o.legs == kOwnPart) { const Color a = Key(o.sprite[kSpriteW * kSpriteH], team), b = Key(o.sprite[kSpriteW * kSpriteH + 1], team); if (a.a) leg = a; if (b.a) boot = b; }
    for (int f = 0; f < PoseCount; ++f) {
        const FrameSpec s = FrameOf(f);
        const int cell = f * kFrameSize, ox = cell + 2, top = TopOf(f), floor = kFrameSize - 2;
        const int hip = top + kHeadRows + kTorsoRows, sway = f >= PoseRun && f < PoseJump && f % 4 < 2 ? 1 : 0;
        const bool flying = f >= PoseRun && f <= PoseDash;
        // Behind the body
        if (o.back) DrawBack(img, o.back, ox + 6, top + kHeadRows, flying, sway);
        if (id == 7) {  // bushy tail
            for (int i = 0; i < 7; ++i) Box(img, ox + 5 - i + (i > 4 ? 1 : 0), hip - 1 - i / 2 - sway * (i > 3), 3, 4 - (i > 5), i > 4 ? Key('W', team) : Key('O', team));
        }
        if (id == 9 || id == 15) {  // long tail
            const Color tail = Key(id == 9 ? 'P' : 'R', team);
            for (int i = 0; i < 6; ++i) Box(img, ox + 7 - i, hip - 1 + (i < 4 ? i / 2 : 3 - i) - sway * (i > 2), 2, id == 9 ? 3 - i / 3 : 1 + (i == 5), tail);
        }
        if (id == 8) for (int i = 0; i < 9; ++i) Box(img, ox + 6 - (flying ? i / 2 : i / 6), hip - 7 + i, 4, 1, Shade(cloth, .1f - i * .05f));
        if (id == 0 || id == 3 || id == 11)  // cape
            for (int i = 0; i < 11; ++i) Box(img, ox + 6 - (flying ? i / 2 + sway * (i > 5) : i / 5), hip - 7 + i - (flying ? i / 3 : 0), 5, 1, Shade(cloth, i % 3 == 2 ? -.45f : -.32f));
        // The arm behind swings against its leg.
        Color sleeve = BLANK, hand = BLANK;
        auto pixel = [&](int x, int y) { const bool top9 = y < kHeadRows, own = drawn && (top9 ? o.head : o.chest) == kOwnPart;             const Look& l = top9 ? head : chest;
            char c = own ? o.sprite[y * kSpriteW + x] : l.rows[y][x];
            if (f == 1 && !own && top9 && y > 2) {  // the blink
                auto eye = [&](int a, int b) { return b < kHeadRows && l.rows[b][a] == 'W' && a + 1 < kSpriteW && l.rows[b][a + 1] == 'K'; };
                const int at = eye(x, y) ? x : x > 0 && eye(x - 1, y) ? x - 1 : -1;
                if (at > 0) c = eye(at, y + 1) ? l.rows[y][at - 1] : 'K';
            }
            return Key(c, own || !l.cloth.a ? team : l.cloth); };
        for (int x = 1; x < 6 && !sleeve.a; ++x) sleeve = pixel(x, kHeadRows + 1);
        hand = pixel(2, kHeadRows + 2); if (!hand.a) hand = sleeve;
        const float swing = f >= PoseRun && f < PoseJump ? -s.back.foot * .9f : f == PoseJump ? 4 : f == PoseFall ? -4 : f == PoseDash ? -5 : -1;
        if (sleeve.a) for (int i = 0; i < 6; ++i) Box(img, ox + 9 + static_cast<int>(std::lround(swing * i / 5.0f)), top + kHeadRows + 1 + i - (std::fabs(swing) > 3 && i > 3), 3, 1, Shade(i < 4 ? sleeve : hand, -.35f));
        DrawLeg(img, ox + 9, hip, floor, s.back, Shade(leg, -.3f), Shade(boot, -.3f), cut);
        DrawLeg(img, ox + 14, hip, floor, s.front, leg, boot, cut);
        if (cut == 6) for (int y = 0; y < 5; ++y) Box(img, ox + 8 - y / 2 - (flying ? y / 2 : 0), hip + y, 11 + y, 1, y == 4 ? boot : Shade(leg, y % 2 ? -.08f : 0));  // robe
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

// Weapon silhouettes, pointing right. M/m main, A/a accent, K dark, G grey, W shine, C glow.
// The grip is the 'g' pixel (painted as dark).
const std::vector<const char*> kWeaponArt[] = {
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
    {".....MMMM....", "AAAAMWWMMMAA.", "AAAAMWMMMMKKK", "AAAAMMMMMMAA.", ".gA..MMMM....", ".AA.........."},
#include "royale/ArtWeapons.inc"
};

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
const char* const kPerkArt[P_Dig + 1] = {  // rows separated by '/'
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

#include "royale/ArtIcons.inc"
#include "royale/ArtItems.inc"
Image BuildItems() {
    Image img = GenImageColor(I_COUNT * 12, 12, BLANK);
    for (int i = 1; i < I_COUNT; ++i) {
        const Color m = ItemInfo(i).main;
        std::vector<std::string> rows(1);
        for (const char* c = kItemArt[i]; *c; ++c) { if (*c == '/') rows.emplace_back(); else rows.back() += *c; }
        const int top = std::max(0, (11 - static_cast<int>(rows.size())) / 2);
        for (size_t y = 0; y < rows.size(); ++y) for (size_t x = 0; x < rows[y].size(); ++x) {
            Color c = BLANK;
            switch (rows[y][x]) { case 'm': c = m; break; case 'l': c = Shade(m, .4f); break; case 'd': c = Shade(m, -.35f); break; case 'w': c = {250, 248, 255, 255}; break; case 'k': c = {24, 18, 36, 255}; break;
                case 'r': c = {232, 70, 70, 255}; break; case 'g': c = {255, 208, 90, 255}; break; case 'b': c = {150, 104, 66, 255}; break; default: break; }
            if (c.a) ImageDrawPixel(&img, i * 12 + (11 - static_cast<int>(rows[y].size())) / 2 + static_cast<int>(x), top + static_cast<int>(y), c);
        }
    }
    return img;
}

Image BuildPerkSheet() {
    Image img = GenImageColor(11 * P_COUNT, 22, BLANK);
    auto draw = [&](int perk, const char* art, int x0, int y0) {
        int x = 0, y = 0;
        for (const char* c = art; *c; ++c) {
            if (*c == '/') { x = 0; ++y; continue; }
            if (*c != '.' && x0 + x < 11 && y0 + y < 11) Put(img, perk * 11 + x0 + x, y0 + y + (*c == 'o' ? 11 : 0), WHITE);
            ++x;
        }
    };
    for (int p = 0; p < P_COUNT; ++p) {
        const PerkIcon icon = p <= P_Dig ? PerkIcon{p, 0} : kNewIcons[p - P_ShotSpeed];
        draw(p, icon.base < P_COUNT ? kPerkArt[icon.base] : kGlyphs[icon.base - P_COUNT], 0, 0);
        if (!icon.mark) continue;
        for (int y = 5; y < 11; ++y) for (int x = 5; x < 11; ++x) for (int s = 0; s < 2; ++s) Put(img, p * 11 + x, y + s * 11, BLANK);  // room for the mark
        draw(p, MarkArt(icon.mark), 6, 6);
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
}  // namespace

void Art::Load() {
    for (int i = 0; i < kWeaponCount; ++i) weapons_[i] = BuildWeapon(Weapon(i));
    Image p = BuildPerkSheet(); perks_ = Upload(p);
    Image c = BuildChestSheet(); chests_ = Upload(c);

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
    for (auto& [k, t] : giants_) UnloadTexture(t);
    giants_.clear();
    for (auto& t : weapons_) { if (t.id) UnloadTexture(t); t = {}; }
    for (int i = 0; i < kThemeCount; ++i) if (themeReady_[i]) { UnloadTexture(themes_[i].tiles); for (auto& l : themes_[i].layers) UnloadTexture(l); themeReady_[i] = false; }
    for (Texture2D* t : {&perks_, &items_, &chests_, &glow_}) { if (t->id) UnloadTexture(*t); *t = {}; }
}

namespace {
std::string OutfitKey(const Outfit& o, int color) {
    if (o.sprite.empty() && o.chest < kFirstCreatureLook) color = 0;  // clothes have their own colours
    return std::string{static_cast<char>(o.head), static_cast<char>(o.chest), static_cast<char>(o.legs), static_cast<char>(o.back), static_cast<char>(color)} + o.sprite;
}
}
const char* SkinName(int skin) { return kSkins[std::clamp(skin, 0, kSkinCount - 1)].name; }
Color InkColor(char letter, int color) { return Key(letter, kTeamColors[std::clamp(color, 0, kColorCount - 1)]); }
std::string SpriteOf(const Outfit& o) {
    const bool drawn = o.sprite.size() == static_cast<size_t>(kSpriteLetters);
    std::string s;
    for (int y = 0; y < kSpriteH; ++y) for (int x = 0; x < kSpriteW; ++x) {
        const int part = y < kHeadRows ? o.head : o.chest;
        s += part == kOwnPart ? (drawn ? o.sprite[y * kSpriteW + x] : '.') : LookOf(part).rows[y][x];
    }
    if (o.legs == kOwnPart && drawn) return s + o.sprite.substr(kSpriteW * kSpriteH);
    // The nearest letters to the colours of the trousers and the boots.
    for (Color want : {LookOf(o.legs).leg, LookOf(o.legs).boot}) {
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
    const Look& chest = LookOf(o.chest);
    const Color team = own || !chest.cloth.a ? kTeamColors[std::clamp(color, 0, kColorCount - 1)] : chest.cloth;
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

void Art::DrawItem(int item, Vector2 at, float scale, Color tint) {
    if (!items_.id) { Image img = BuildItems(); items_ = Upload(img); }
    DrawTexturePro(items_, {item * 12.0f, 0, 12, 12}, {at.x, at.y, 12 * scale, 12 * scale}, {}, 0, tint);
}

const ThemeArt& Art::Theme(royale::Theme theme) {
    const int i = static_cast<int>(theme);
    if (!themeReady_[i]) {
        ThemeArt& t = themes_[i];
        const SkyLook sky = ThemeSky(theme);
        t.skyTop = sky.top; t.skyBottom = sky.bottom; t.dust = sky.dust; t.lavaA = sky.lavaA; t.lavaB = sky.lavaB; t.lavaLight = sky.lavaLight;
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

Texture2D Art::Giant(int kind, bool part) {
    auto [it, added] = giants_.try_emplace(kind * 2 + part);
    if (added) { Image img = part ? BuildGiantPart(kind) : BuildGiantSheet(kind); it->second = Upload(img); }
    return it->second;
}

RenderTexture2D Art::BakeMap(const world::Map& map, royale::Theme theme, int x, int y, int w, int h) {
    RenderTexture2D rt = LoadRenderTexture(w * 16, h * 16);
    SetTextureFilter(rt.texture, TEXTURE_FILTER_POINT);
    BeginTextureMode(rt); ClearBackground(BLANK); EndTextureMode();
    PaintMap(rt, x, y, map, theme, std::max(0, x), std::max(0, y), std::min(world::MapWidth(map), x + w), std::min(world::MapHeight(map), y + h));
    return rt;
}

void Art::RepaintMap(const RenderTexture2D& baked, int left, int top, const world::Map& map, royale::Theme theme, int x, int y) {
    const int w = baked.texture.width / 16, h = baked.texture.height / 16;
    const int x0 = std::max({0, left, x - 7}), y0 = std::max({0, top, y - 7}), x1 = std::min({world::MapWidth(map), left + w, x + 8}), y1 = std::min({world::MapHeight(map), top + h, y + 20});
    if (x0 < x1 && y0 < y1) PaintMap(baked, left, top, map, theme, x0, y0, x1, y1);
}

void Art::PaintMap(const RenderTexture2D& rt, int left, int top, const world::Map& map, royale::Theme theme, int x0, int y0, int x1, int y1) {
    const ThemeArt& art = Theme(theme);
    const Palette& p = ThemePalette(theme);
    const int w = world::MapWidth(map), h = world::MapHeight(map);
    auto solid = [&](int x, int y) { return x < 0 || y < 0 || x >= w || y >= h || world::IsSolid(map, x, y); };
    auto cell = [&](int c, int x, int y, Color tint = WHITE) { DrawTextureRec(art.tiles, {c * 16.0f, 0, 16, 16}, {x * 16.0f, y * 16.0f}, tint); };
    BeginTextureMode(rt);
    BeginScissorMode((x0 - left) * 16, (y0 - top) * 16, (x1 - x0) * 16, (y1 - y0) * 16);
    ClearBackground(BLANK);
    rlPushMatrix(); rlTranslatef(left * -16.0f, top * -16.0f, 0);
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
    rlPopMatrix();
    EndBlendMode();
    EndScissorMode();
    EndTextureMode();
}

}  // namespace ac::royale

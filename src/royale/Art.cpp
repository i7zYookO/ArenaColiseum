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

// ---- From letters to pixels ----------------------------------------------
// The drawings are small grids of letters. Each letter becomes 2x2 pixels, the
// steps of the curves are rounded, and then every material gets its own light.
using Letters = std::vector<std::string>;
Letters Doubled(const Letters& in) {
    const int h = static_cast<int>(in.size()); int w = 0; for (const auto& r : in) w = std::max(w, static_cast<int>(r.size()));
    auto at = [&](int x, int y) { return x < 0 || y < 0 || y >= h || x >= static_cast<int>(in[static_cast<size_t>(y)].size()) ? '.' : in[static_cast<size_t>(y)][static_cast<size_t>(x)]; };
    Letters out(static_cast<size_t>(h * 2), std::string(static_cast<size_t>(w * 2), '.'));
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) for (int k = 0; k < 4; ++k) {
        const int right = k % 2, low = k / 2; const char side = at(x + (right ? 1 : -1), y), far = at(x - (right ? 1 : -1), y), near = at(x, y + (low ? 1 : -1)), under = at(x, y - (low ? 1 : -1));
        out[static_cast<size_t>(y * 2 + low)][static_cast<size_t>(x * 2 + right)] = side == near && side != far && near != under ? side : at(x, y);
    }
    return out;
}
char Stuff(char c) {  // tones of the same material
    switch (c) { case 'a': case 'L': return 'A'; case 's': return 'S'; case 'm': case 'G': return 'M'; case 'y': return 'Y'; case 'b': return 'B'; case 'o': return 'O'; case 'p': return 'P'; case 'v': return 'V'; case 'r': return 'R'; default: return c; }
}
template <class Colour, class Light> void PaintLetters(Image& img, int X, int Y, const Letters& g, Colour&& colour, Light&& light) {
    const int h = static_cast<int>(g.size());
    auto at = [&](int x, int y) { return x < 0 || y < 0 || y >= h || x >= static_cast<int>(g[static_cast<size_t>(y)].size()) ? '.' : Stuff(g[static_cast<size_t>(y)][static_cast<size_t>(x)]); };
    for (int y = 0; y < h; ++y) for (int x = 0; x < static_cast<int>(g[static_cast<size_t>(y)].size()); ++x) {
        const char c = g[static_cast<size_t>(y)][static_cast<size_t>(x)]; const Color base = colour(c); if (!base.a) continue;
        const char me = Stuff(c), up = at(x, y - 1), down = at(x, y + 1), left = at(x - 1, y), right = at(x + 1, y);
        float l = light(x, y);
        if (up != me) l += up == '.' ? .17f : .09f; else if (down != me) l -= down == '.' ? .15f : .13f;
        if (left == '.') l -= .12f; else if (right == '.') l += .05f;
        if (up == me && down == me) {  // what each material is made of
            if (me == 'M' && (x - y + 52) % 13 == 0) l += .3f;
            if (me == 'B' && (x + y / 2) % 4 == 0) l -= .13f;
            if (me == 'V' && (x * 3 + y * 5) % 11 == 0) l -= .12f;
            if (me == 'Y' && (x + y) % 9 == 0) l += .25f;
        }
        Put(img, X + x, Y + y, Shade(base, l));
    }
}

// Thigh and shin with a knee that bends forward.
// cut: 0 plain, 1 side stripe, 2 knee pads, 3 shorts, 4 high boots, 5 hoops, 7 torn, 8 armour, 9 paws.
void DrawLeg(Image& img, int hipX, int hipY, int floorY, Leg leg, Color skin, Color boot, int cut = 0) {
    const float hx = hipX + 1.0f, hy = static_cast<float>(hipY), fx = hx + leg.foot, fy = floorY - leg.lift;
    const float dx = fx - hx, dy = fy - hy, d = std::max(.5f, std::sqrt(dx * dx + dy * dy)), bone = std::max(leg.lift > 0 ? 3.4f : 2.7f, d * .5f + .01f);
    const float out = std::sqrt(std::max(0.0f, bone * bone - d * d * .25f));
    const float kx = (hx + fx) * .5f + dy / d * out, ky = (hy + fy) * .5f - dx / d * out;
    const Color shin = cut == 3 ? Color{226, 172, 130, 255} : Shade(skin, -.08f);
    x2::Tube(img, kx, ky, fx, fy - .6f, 1.3f, 1.15f, shin); x2::Tube(img, hx, hy, kx, ky, 1.55f, 1.35f, skin);
    if (cut == 3) x2::Tube(img, hx + (kx - hx) * .5f, hy + (ky - hy) * .5f, kx, ky, 1.6f, 1.6f, skin);
    const float high = cut == 4 ? .85f : cut == 9 ? .2f : .5f, bx = fx + (kx - fx) * high, by = fy + (ky - fy) * high;
    x2::Tube(img, bx, by, fx, fy - .5f, 1.4f, 1.3f, boot);
    if (cut != 9) x2::Tube(img, bx - .9f, by, bx + .9f, by, .3f, .3f, Shade(boot, .4f), 0);                       // the edge of the boot
    auto on = [&](float t) { return Vector2{hx + (kx - hx) * t, hy + (ky - hy) * t}; };
    if (cut == 1) { x2::Tube(img, hx, hy, kx, ky, .15f, .15f, Shade(skin, .6f), 0); x2::Tube(img, kx, ky, bx, by, .15f, .15f, Shade(skin, .5f), 0); }
    if (cut == 2) { x2::Ball(img, kx + .5f, ky, 1.2f, 1.2f, Shade(boot, .35f)); }
    if (cut == 5) for (float t : {.1f, .5f, .9f}) { const Vector2 p = on(t); x2::Tube(img, p.x - 1.1f, p.y, p.x + 1.1f, p.y, .25f, .25f, boot, 0); }
    if (cut == 7) { x2::Box(img, kx, ky - .5f, 1.5f, 1, Color{226, 172, 130, 255}); x2::Box(img, kx - .5f, ky + .5f, 1.5f, .5f, Shade(skin, .5f)); }
    if (cut == 8) { x2::Ball(img, kx + .3f, ky - .2f, 1.5f, 1.1f, Shade(skin, .45f)); const Vector2 p = on(.35f); x2::Box(img, p.x - .5f, p.y - .5f, 1.5f, .5f, Shade(skin, .5f)); }
    // The foot: heel, instep and a round toe over its sole.
    const float left = fx - 1.5f;
    x2::Box(img, left, fy - 1, 3.5f, 1, Shade(boot, .1f)); x2::Box(img, left, fy, 4.5f, .5f, boot); x2::Box(img, left + 1.5f, fy - 1, 1.5f, .5f, Shade(boot, .38f));
    x2::Box(img, left, fy + .5f, 4.5f, .5f, cut == 9 ? Shade(boot, -.2f) : Shade(boot, -.5f));
    if (cut == 9) for (int i = 0; i < 3; ++i) x2::Box(img, left + 2 + i, fy, .5f, .5f, {250, 246, 226, 255});
    else if (cut == 8) x2::Box(img, left + 2.5f, fy - .5f, 1, .5f, Shade(boot, .6f));
}

constexpr int kTorsoRows = 7, kTorsoW = 16;
constexpr int kTorsoFrom[kTorsoRows] = {0, 0, 1, 1, 2, 2, 3};  // rows of the drawing, stretched
int TopOf(int frame) { return kFrameSize - 23 + FrameOf(frame).bob; }

// What somebody carries behind. x, y: where the shoulders are; lift: the body flies or runs.
void DrawBack(Image& img, int id, int x, int y, bool flying, int sway) {
    using x2::Box; using x2::Put; using x2::Disc; using x2::Tube; using x2::Ball;
    auto cape = [&](Color c, Color edge) {
        for (int i = 0; i < 26; ++i) {
            const float t = i * .5f, back = flying ? t * .55f + sway * (t > 5 ? (t - 5) * .25f : 0) : t * .2f, lift = flying ? t * .36f : 0, wide = 5 + t * .1f;
            for (int k = 0; k < static_cast<int>(wide * 2); ++k) {
                const float fold = std::sin(k * 1.25f + t * .22f) * .16f - t * .012f;
                Box(img, x - 1 - back + k * .5f, y + t - lift, .5f, .5f, i > 23 ? edge : k == 0 ? Shade(c, -.3f) : Shade(c, std::floor(fold * 12) / 12));
            }
        }
        Box(img, x - 1, y - .5f, 5, 1, edge); Box(img, x - 1, y - .5f, 5, .5f, Shade(edge, .35f));
    };
    auto feathers = [&](Color c, Color edge) {
        const float up = flying ? 3.0f + sway * 2 : 0;
        for (int row = 0; row < 2; ++row) for (int k = 0; k < 6 - row; ++k) {  // long ones first, short ones over them
            const float t = k / 5.0f, px = x + 2 - t * 7.5f, py = y - 1.5f - t * up, len = (row ? 3.6f : 7.0f) * (1 - t * .28f), lean = .6f + t * 2.2f;
            Tube(img, px, py, px - lean, py + len, 1.0f, .45f, Shade(edge, row ? .12f : -.06f), .1f); Tube(img, px + .3f, py, px - lean + .4f, py + len - .9f, .75f, .25f, c, .08f);
        }
        Tube(img, x + 2.0f, y - 1.5f, x - 5.5f, y - 2.0f - up, .9f, .6f, c, .2f);
    };
    auto bat = [&](Color c, Color edge) {
        const float up = flying ? 3.0f + sway * 2 : 0; const Vector2 tip{x - 6.5f, y - 3.0f - up};
        for (int i = 0; i < 17; ++i) { const float t = i / 16.0f, px = x + 2 - t * 8.5f, top = y - 1 - t * (2 + up), drop = 7.5f - 3.2f * std::fabs(std::sin(t * PI * 2.5f)) - t * 2; Box(img, px, top, .5f, drop, Shade(c, i % 7 == 3 ? .1f : -.04f * (i % 3))); }
        Tube(img, x + 2.0f, y - 1.0f, tip.x, tip.y, .5f, .35f, edge, .3f); for (int k = 1; k < 4; ++k) { const float t = k / 3.4f, px = x + 2 - t * 8.5f, top = y - 1 - t * (2 + up); Tube(img, px, top, px - .8f, top + 6.0f - k, .2f, .15f, edge, 0); }
        Box(img, tip.x - .5f, tip.y - 1, 1, 1, {240, 230, 214, 255});
    };
    switch (id) {
        case 1: cape({206, 44, 56, 255}, {150, 26, 44, 255}); return;
        case 2: cape({96, 52, 170, 255}, {250, 202, 84, 255}); return;
        case 3: feathers({246, 246, 252, 255}, {188, 202, 232, 255}); return;
        case 4: bat({112, 46, 100, 255}, {50, 28, 60, 255}); return;
        case 5:  // backpack with its roll, a pocket and a strap
            Box(img, x - 3, y, 6, 8, {58, 130, 96, 255}); Box(img, x - 3, y, 6, 2.5f, {84, 166, 122, 255}); Box(img, x - 3, y + 2.5f, 6, .5f, {40, 92, 70, 255}); Box(img, x - 4, y + 4, 4, 4, {44, 100, 78, 255}); Box(img, x - 4, y + 4, 4, .5f, {96, 176, 132, 255});
            Tube(img, x - 3.0f, y - 1.0f, x + 2.0f, y - 1.0f, 1.0f, 1.0f, {206, 170, 110, 255}); Box(img, x - 2, y - 2, .5f, 2.5f, {120, 84, 52, 255}); Box(img, x + 1, y - 2, .5f, 2.5f, {120, 84, 52, 255}); Box(img, x - 2.5f, y + 5, 1, 1, {250, 202, 84, 255}); break;
        case 6:  // two tanks that burn
            Tube(img, x - 2.0f, y - .5f, x - 2.0f, y + 6.0f, 1.2f, 1.2f, {190, 198, 216, 255}); Tube(img, x + 1.0f, y - .5f, x + 1.0f, y + 6.0f, 1, 1, {150, 158, 182, 255}); Ball(img, x - 2.0f, y - 1.5f, 1.2f, 1, {230, 70, 60, 255}); Ball(img, x + 1.0f, y - 1.5f, 1, 1, {230, 70, 60, 255});
            Box(img, x - 3.5f, y + 2, 6, 1, {70, 74, 98, 255}); Box(img, x - 3, y + 7, 2, .5f, {60, 62, 84, 255});
            Tube(img, x - 2.0f, y + 8.0f, x - 2.4f, y + (flying ? 12.5f : 9.0f), 1, .3f, {255, 150, 50, 255}, .1f); Tube(img, x - 2.0f, y + 8.0f, x - 2.2f, y + (flying ? 10.5f : 8.5f), .5f, .2f, {255, 244, 180, 255}, 0); break;
        case 7:  // the shell, with its plates
            Ball(img, x + .0f, y + 4.0f, 5, 5.4f, {78, 156, 84, 255}); for (int k = 0; k < 6; ++k) { const float a = k * PI / 3 + .3f; Tube(img, x + 2 * std::cos(a), y + 4 + 2.2f * std::sin(a), x + 4.6f * std::cos(a), y + 4 + 5 * std::sin(a), .15f, .15f, {44, 100, 58, 255}, 0); }
            Ball(img, x + .0f, y + 4.0f, 2.1f, 2.3f, {128, 200, 106, 255}); break;
        case 8:  // fox tail
            for (int i = 0; i < 16; ++i) { const float t = i * .5f, w = .9f + 1.5f * std::sin(std::min(1.0f, t / 6.5f) * 2.5f); Disc(img, x + 1.5f - t, y + 8.0f - t * .5f - sway * (t > 3) * .8f, w, w, i > 11 ? Color{248, 246, 250, 255} : Shade({236, 126, 52, 255}, .1f - .2f * (i % 3 == 1))); } break;
        case 9:  // a sword across the back
            Tube(img, x - 4.0f, y + 9.0f, x + 1.0f, y - 1.0f, .8f, .8f, {206, 214, 232, 255}, .3f); Tube(img, x - 4.0f, y + 9.0f, x + .9f, y - .8f, .15f, .15f, {128, 138, 168, 255}, 0); Tube(img, x + 1.4f, y - 1.6f, x + 2.6f, y - 4.4f, .6f, .6f, {94, 58, 40, 255}); Tube(img, x - 1.0f, y - 2.2f, x + 3.4f, y - .2f, .5f, .5f, {250, 202, 84, 255}, .3f); Disc(img, x + 2.9f, y - 5.0f, .8f, .8f, {230, 60, 80, 255}); break;
        case 10: {  // a balloon
            const float bx = x - 4.0f - flying, by = y - 5.0f; Tube(img, x - 1.5f, y + 3.0f, bx + .2f, by + 4, .15f, .15f, {226, 226, 238, 255}, 0); Ball(img, bx, by, 3.4f, 4, {240, 70, 90, 255}); Disc(img, bx - 1.2f, by - 1.8f, .7f, 1, {255, 220, 226, 255}); Box(img, bx - .5f, by + 4, 1, .5f, {180, 40, 64, 255}); break;
        }
        case 11: feathers({104, 196, 255, 255}, {44, 72, 160, 255}); for (int i = 0; i < 3; ++i) { Disc(img, x - .5f - i * 2.2f, y + 1.5f + i % 2 - (flying ? i : 0), .8f, .9f, {255, 220, 110, 255}); Box(img, x - .5f - i * 2.2f, y + 1.5f + i % 2 - (flying ? i : 0), .5f, .5f, {220, 80, 120, 255}); } return;
        case 12:  // a flag that waves
            Tube(img, x + .5f, y - 10.0f, x + .5f, y + 7.0f, .35f, .35f, {158, 110, 70, 255}, .3f); Disc(img, x + .5f, y - 11.0f, .9f, .9f, {250, 202, 84, 255});
            for (int i = 0; i < 15; ++i) { const float t = i * .5f, wave = std::sin(t * 1.1f + sway * 2.2f) * .7f; Box(img, x - .5f - t, y - 10 + wave, .5f, 5, Shade(i / 4 % 2 ? Color{214, 50, 60, 255} : Color{250, 202, 84, 255}, wave * .2f)); } break;
        case 13:  // dragon tail
            for (int i = 0; i < 18; ++i) { const float t = i * .5f, r = 1.9f - t * .17f; Disc(img, x + 1.5f - t, y + 7 + t * .35f - sway * (t > 5) * .8f, r, r, Shade({84, 172, 96, 255}, i % 2 ? .05f : -.08f)); if (i % 4 == 0) Tube(img, x + 1.5f - t, y + 7 + t * .35f - r - sway * (t > 5), x + 1 - t, y + 5.6f + t * .35f - r - sway * (t > 5), .5f, .2f, {250, 202, 84, 255}, 0); } break;
        case 14:  // a rocket
            Tube(img, x - 1.5f, y - 2.0f, x - 1.5f, y + 5.5f, 1.8f, 1.8f, {240, 240, 246, 255}, .2f); Tube(img, x - 1.5f, y - 5.0f, x - 1.5f, y - 3.0f, .2f, 1.5f, {230, 60, 60, 255}); Tube(img, x - 3.4f, y + 4.5f, x - 4.2f, y + 7.5f, .6f, .5f, {230, 60, 60, 255}); Tube(img, x + .6f, y + 4.5f, x + 1.4f, y + 7.5f, .6f, .5f, {230, 60, 60, 255}); Disc(img, x - 1.5f, y + .5f, 1.1f, 1.1f, {60, 76, 120, 255}); Disc(img, x - 1.7f, y + .3f, .6f, .6f, {150, 240, 255, 255});
            if (flying) { Tube(img, x - 1.5f, y + 8.0f, x - 1.8f, y + 11.5f, 1, .3f, {255, 150, 50, 255}, .1f); Tube(img, x - 1.5f, y + 8.0f, x - 1.6f, y + 9.5f, .5f, .2f, {255, 244, 180, 255}, 0); } break;
        case 15:  // a quiver with arrows
            for (int i = 0; i < 3; ++i) { const float ax = x + .2f + i * 1.1f, ay = y - 2.5f - i % 2; Tube(img, ax - 1, ay + 3, ax, ay, .2f, .2f, {214, 180, 130, 255}, 0); Tube(img, ax - .2f, ay + .6f, ax + .3f, ay - 1, .5f, .4f, i == 1 ? Color{240, 240, 248, 255} : Color{230, 60, 70, 255}, .15f); }
            Tube(img, x - 2.0f, y + 7.0f, x + .6f, y - .2f, 1.4f, 1.6f, {140, 88, 52, 255}); Tube(img, x - 1.0f, y - .4f, x + 2.0f, y + .5f, .4f, .4f, {196, 138, 84, 255}, 0); Tube(img, x - 3.0f, y + 5.0f, x - .4f, y + 5.9f, .3f, .3f, {250, 202, 84, 255}, 0); break;
        case 16:  // a teddy bear
            Disc(img, x - 3.3f, y - 1.6f, 1.1f, 1.1f, {150, 98, 58, 255}); Disc(img, x + 1.3f, y - 1.6f, 1.1f, 1.1f, {150, 98, 58, 255}); Ball(img, x - 1.0f, y + 5.0f, 3, 3.4f, {176, 120, 74, 255}); Disc(img, x - 1.0f, y + 5.5f, 1.6f, 2, {220, 176, 126, 255}); Ball(img, x - 1.0f, y + .5f, 2.8f, 2.6f, {196, 138, 88, 255}); Disc(img, x - .8f, y + 1.3f, 1.2f, .9f, {232, 196, 150, 255});
            Box(img, x - 2.5f, y, .5f, 1, kOutline); Box(img, x, y, .5f, 1, kOutline); Box(img, x - 1, y + .5f, 1, .5f, kOutline); Tube(img, x - 2.6f, y + 3.0f, x + .8f, y + 3.0f, .4f, .4f, {224, 56, 66, 255}); break;
        default: break;
    }
}

Texture2D BuildCharacter(const Outfit& o, Color team, bool white) {
    constexpr int S = kArtScale, kCell = kFrameSize * S;
    Image img = x2::Sheet(kFrameSize * PoseCount, kFrameSize);
    const bool drawn = o.sprite.size() == static_cast<size_t>(kSpriteLetters);
    const Look &head = LookOf(o.head), &chest = LookOf(o.chest), &legs = LookOf(o.legs);
    const int id = o.back ? -1 : o.chest;  // some chests bring their own tail or cape
    const bool ownHead = drawn && o.head == kOwnPart, ownChest = drawn && o.chest == kOwnPart;
    const Color cloth = chest.cloth.a && !ownChest ? chest.cloth : team, hat = ownHead || !head.cloth.a ? team : head.cloth;
    const int cut = drawn && o.legs == kOwnPart ? 0 : legs.cut;
    Color leg = legs.leg, boot = legs.boot;
    if (drawn && o.legs == kOwnPart) { const Color a = Key(o.sprite[kSpriteW * kSpriteH], team), b = Key(o.sprite[kSpriteW * kSpriteH + 1], team); if (a.a) leg = a; if (b.a) boot = b; }
    auto headAt = [&](int x, int y) { return ownHead ? o.sprite[static_cast<size_t>(y * kSpriteW + x)] : head.rows[static_cast<size_t>(y)][static_cast<size_t>(x)]; };
    auto chestAt = [&](int x, int y) { return ownChest ? o.sprite[static_cast<size_t>(y * kSpriteW + x)] : chest.rows[static_cast<size_t>(y)][static_cast<size_t>(x)]; };
    auto chestInk = [&](int x, int y) { return Key(chestAt(x, y), cloth); };

    // The eyes: a white next to a dark one. They are painted apart, with their shine.
    Letters face, lids; struct Eye { int x, y; bool first; }; std::vector<Eye> eyes;
    for (int y = 0; y < kHeadRows; ++y) { face.emplace_back(); for (int x = 0; x < kSpriteW; ++x) face.back() += headAt(x, y); }
    lids = face;
    for (int y = 3; y < kHeadRows; ++y) for (int x = 1; x + 1 < kSpriteW; ++x) if (headAt(x, y) == 'W' && headAt(x + 1, y) == 'K') {
        eyes.push_back({x, y, headAt(x, y - 1) != 'W' || headAt(x + 1, y - 1) != 'K'});
        lids[static_cast<size_t>(y)][static_cast<size_t>(x)] = lids[static_cast<size_t>(y)][static_cast<size_t>(x + 1)] = headAt(x - 1, y);
    }
    const Letters open = Doubled(face), shut = Doubled(lids);
    Letters trunk;
    for (int y = 0; y < kTorsoRows; ++y) { trunk.emplace_back(); for (int x = 0; x < kTorsoW; ++x) {
        char c = chestAt((x * (kSpriteW - 1) + (kTorsoW - 1) / 2) / (kTorsoW - 1), kHeadRows + kTorsoFrom[y]);
        if (y == 0 && (x < 2 || x > kTorsoW - 3) && !chestInk(x < 2 ? 0 : kSpriteW - 1, kHeadRows).a) c = '.';
        trunk.back() += c;
    } }
    trunk = Doubled(trunk);
    Color sleeve = BLANK; for (int x = 1; x < 6 && !sleeve.a; ++x) sleeve = chestInk(x, kHeadRows + 1);
    Color hand = chestInk(2, kHeadRows + 2); if (!hand.a) hand = sleeve;

    for (int f = 0; f < PoseCount; ++f) {
        const FrameSpec s = FrameOf(f);
        const int cell = f * kFrameSize, ox = cell + 2, top = TopOf(f), floor = kFrameSize - 2;
        const int hip = top + kHeadRows + kTorsoRows, sway = f >= PoseRun && f < PoseJump && f % 4 < 2 ? 1 : 0;
        const bool flying = f >= PoseRun && f <= PoseDash;
        // Behind the body
        if (o.back) DrawBack(img, o.back, ox + 6, top + kHeadRows, flying, sway);
        if (id == 7) for (int i = 0; i < 14; ++i) { const float t = i * .5f, w = 1 + 1.3f * std::sin(std::min(1.0f, t / 6) * 2.5f); x2::Disc(img, ox + 6.5f - t, hip + .5f - t * .5f - sway * (t > 3), w, w, Shade(i > 9 ? Key('W', team) : Key('O', team), i % 3 == 1 ? -.12f : .06f)); }  // bushy tail
        if (id == 9 || id == 15) {  // long tail
            const Color tail = Key(id == 9 ? 'P' : 'R', team); Vector2 was{ox + 8.0f, hip - .5f};
            for (int i = 1; i <= 12; ++i) { const float t = i * .5f; const Vector2 p{ox + 8 - t * 1.1f, hip - .5f + (t < 4 ? t * .5f : 2 - (t - 4)) - sway * (t > 2)}; const float r = id == 9 ? 1.3f - t * .12f : .5f; x2::Tube(img, was.x, was.y, p.x, p.y, r, r, tail); was = p; }
            if (id == 15) x2::Tube(img, was.x - .8f, was.y + .6f, was.x + .5f, was.y - 1.2f, 1, .2f, tail);
        }
        if (id == 0 || id == 3 || id == 8 || id == 11) for (int i = 0; i < 23; ++i) {  // cape
            const float t = i * .5f, back = flying ? t * .5f + sway * (t > 5) * .8f : t * .2f, lift = flying && id != 8 ? t * .33f : 0;
            for (int k = 0; k < (id == 8 ? 8 : 10); ++k) x2::Box(img, ox + 6 - back + k * .5f, hip - 7 + t - lift, .5f, .5f, Shade(cloth, (id == 8 ? .06f - t * .04f : -.3f) + std::floor(std::sin(k * 1.2f + t * .25f) * 3) * .04f - (k == 0 ? .12f : 0)));
        }
        // The arm behind swings against its leg.
        const float swing = f >= PoseRun && f < PoseJump ? -s.back.foot * .9f : f == PoseJump ? 4 : f == PoseFall ? -4 : f == PoseDash ? -5 : -1;
        if (sleeve.a) {
            const Vector2 a{ox + 10.0f, top + kHeadRows + 1.5f}, b{a.x + swing * .45f - .5f, a.y + 2.6f}, c{a.x + swing, a.y + 4.8f - (std::fabs(swing) > 3 ? 1 : 0)};
            x2::Tube(img, a.x, a.y, b.x, b.y, 1.35f, 1.2f, Shade(sleeve, -.32f)); x2::Tube(img, b.x, b.y, c.x, c.y, 1.2f, 1.05f, Shade(sleeve, -.38f)); x2::Ball(img, c.x, c.y + .3f, 1.15f, 1.15f, Shade(hand, -.28f));
        }
        DrawLeg(img, ox + 9, hip, floor, s.back, Shade(leg, -.3f), Shade(boot, -.3f), cut);
        DrawLeg(img, ox + 14, hip, floor, s.front, leg, boot, cut);
        if (cut == 6) for (int i = 0; i < 11; ++i) {  // robe
            const float y = i * .5f, x0 = ox + 8 - y * .5f - (flying ? y * .5f : 0), w = 11 + y;
            for (int k = 0; k < static_cast<int>(w * 2); ++k) x2::Box(img, x0 + k * .5f, hip + y, .5f, .5f, i > 8 ? boot : Shade(leg, std::floor(std::sin(k / (w * 2) * 19 + .6f) * 2.5f) * .07f - y * .02f + (k > w * 1.2f ? .06f : 0)));
        }
        const int lean = s.lean > 0 ? S : 0;
        for (int part = 0; part < 3; ++part) {  // the chest goes in three bands, each one a little further ahead
            const int from = part == 0 ? 0 : part == 1 ? 4 : 7, to = part == 0 ? 4 : part == 1 ? 7 : kTorsoRows * S;
            Image band = GenImageColor(kTorsoW * S, kTorsoRows * S, BLANK);
            PaintLetters(band, 0, 0, trunk, [&](char c) { return Key(c, cloth); }, [&](int x, int y) {
                // Shadow of the head, light on the chest, a darker back and the folds of the cloth.
                return (y < 2 ? -.2f : y < 6 ? .07f : y > 9 ? -.08f : 0) + (x < 9 ? -.15f : x < 11 ? -.06f : x > 19 && x < 26 ? .07f : 0) + ((x == 12 && y > 7) || (x == 27 && y > 4 && y < 11) || (x - y == 14 && y > 8) ? -.1f : 0); });
            for (int y = from; y < to; ++y) for (int x = 0; x < band.width; ++x) if (const Color c = Get(band, x, y); c.a) Put(img, (ox + 6) * S + x + (part == 0 ? lean : part == 1 ? lean / 2 : 0), (top + kHeadRows) * S + y, c);
            UnloadImage(band);
        }
        const bool closed = f == 1 || f == PoseHurt; const int hx = (ox + 7 + s.lean) * S, hy = top * S;
        PaintLetters(img, hx, hy, closed ? shut : open, [&](char c) { return Key(c, hat); }, [&](int x, int y) { return (x < 7 ? -.1f : x > 17 ? .03f : 0) + (y > kHeadRows * S - 3 ? -.09f : 0); });
        for (const Eye& e : eyes) {
            const int x = hx + e.x * S, y = hy + e.y * S; const Color dark = Key('K', team);
            if (closed) { if (e.first) { Box(img, x, y + 1, 4, 1, dark); if (f == PoseHurt) { Put(img, x, y, dark); Put(img, x + 3, y + 2, dark); } else Put(img, x + 3, y + 1, Get(img, x + 3, y)); } continue; }
            Box(img, x, y, 2, 2, {250, 250, 255, 255}); Box(img, x + 2, y, 2, 2, {34, 30, 54, 255});
            if (e.first) { Put(img, x, y, {206, 210, 232, 255}); Put(img, x + 1, y, {206, 210, 232, 255}); Put(img, x + 2, y, WHITE); Put(img, x + 3, y + 1, {84, 96, 168, 255}); for (int k = 0; k < 4; ++k) if (const char over = headAt(e.x + k / 2, e.y - 1); Stuff(over) == 'S') Put(img, x + k, y - 1, Shade(Key(over, team), -.42f)); }
            else { Put(img, x + 2, y + 1, {84, 96, 168, 255}); Put(img, x + 3, y + 1, {84, 96, 168, 255}); }
            if (e.y + 1 < kHeadRows && Stuff(headAt(e.x, e.y + 1)) == 'S') Put(img, x, y + 2, Mix(Get(img, x, y + 2), {246, 118, 118, 255}, .35f));  // cheek
        }
        Outline(img, cell * S, 0, kCell, kCell);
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
    Image img = x2::Sheet(width, height);
    const Letters g = Doubled(Letters(art.begin(), art.end())); const int h = static_cast<int>(g.size()), wide = (width - 2) * 2;
    auto at = [&](int x, int y) { return x < 0 || y < 0 || x >= wide || y >= h ? '.' : g[static_cast<size_t>(y)][static_cast<size_t>(x)]; };
    auto stuff = [](char c) { return c == 'm' || c == 'W' ? 'M' : c == 'a' || c == 'g' ? 'A' : c; };
    for (int y = 0; y < h; ++y) for (int x = 0; x < wide; ++x) {
        const char k = at(x, y); Color c = BLANK; if (k == '.') continue;
        switch (k) {
            case 'M': c = w.main; break; case 'm': c = Shade(w.main, -.32f); break;
            case 'A': c = w.accent; break; case 'a': c = Shade(w.accent, -.35f); break;
            case 'g': c = Shade(w.accent, -.2f); break; case 'K': c = {50, 48, 66, 255}; break;
            case 'G': c = {148, 154, 174, 255}; break; case 'W': c = Shade(w.main, .62f); break;
            case 'C': c = {120, 236, 255, 255}; break; default: break;
        }
        if (!c.a) continue;
        if (skin == 5 && k == 'M' && Noise(x / 3, y / 2, 4) > .62f) c = Shade(w.main, -.3f);     // camouflage
        if (skin == 7 && k == 'M' && (x + y) % 8 < 4) c = w.accent;                             // stripes
        if (skin == 8 && k == 'M' && Noise(x / 2, y, 9) > .84f) c = w.accent;                   // embers
        const char me = stuff(k), up = stuff(at(x, y - 1)), down = stuff(at(x, y + 1)), left = stuff(at(x - 1, y)), right = stuff(at(x + 1, y));
        float l = 0;
        if (k == 'C') l = up == 'C' && down == 'C' ? .75f : left == 'C' && right == 'C' ? .2f : 0;
        else {
            if (up != me) l += up == '.' ? .24f : .1f; else if (down != me) l -= down == '.' ? .22f : .14f;
            if (left != me && left == '.') l += .05f; if (right != me && right != '.') l -= .1f;
            if (up == me && down == me) {
                if (me == 'M' && (x + y) % 17 < 2) l += .16f;                                   // polished metal
                if (me == 'A' && k != 'g' && (y + x / 5) % 3 == 0) l -= .1f;                    // grain of the wood
                if (k == 'g' && (x + y) % 3 == 0) l -= .2f;                                     // the grip
                if (me == 'G' && x % 6 == 0) l -= .14f;
            }
        }
        c = Shade(c, l);
        if (skin == 6 && Noise(x, y, 31) > .9f) c = {255, 240, 255, 255};                       // stars
        Put(img, x + 2, y + 2, c);
    }
    Outline(img, 0, 0, img.width, img.height);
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
    Image img = x2::Sheet(I_COUNT * 12, 12);
    for (int i = 1; i < I_COUNT; ++i) {
        const Color m = ItemInfo(i).main;
        std::vector<std::string> rows(1);
        for (const char* c = kItemArt[i]; *c; ++c) { if (*c == '/') rows.emplace_back(); else rows.back() += *c; }
        const int top = std::max(0, (11 - static_cast<int>(rows.size())) / 2);
        for (auto& r : rows) { const size_t pad = (11 - r.size()) / 2; r = std::string(pad, '.') + r; r.resize(11, '.'); }
        const int left = i * 24; const Letters g = Doubled(rows);
        auto at = [&](int x, int y) { return x < 0 || y < 0 || y >= static_cast<int>(g.size()) || x >= static_cast<int>(g[0].size()) ? '.' : g[static_cast<size_t>(y)][static_cast<size_t>(x)]; };
        auto flat = [](char c) { return c == 'l' || c == 'd' ? 'm' : c; };
        for (int y = 0; y < static_cast<int>(g.size()); ++y) for (int x = 0; x < static_cast<int>(g[0].size()); ++x) {
            Color c = BLANK;
            switch (at(x, y)) { case 'm': c = m; break; case 'l': c = Shade(m, .4f); break; case 'd': c = Shade(m, -.35f); break; case 'w': c = {250, 248, 255, 255}; break; case 'k': c = {24, 18, 36, 255}; break;
                case 'r': c = {232, 70, 70, 255}; break; case 'g': c = {255, 208, 90, 255}; break; case 'b': c = {150, 104, 66, 255}; break; default: break; }
            if (!c.a) continue;
            const char me = flat(at(x, y)), up = flat(at(x, y - 1)), down = flat(at(x, y + 1));
            if (me == 'k') { if (up != 'k' && up != '.' && down != 'k') c = {44, 34, 62, 255}; }
            else c = Shade(c, up != me ? .2f : down != me ? -.18f : me == 'm' && (x - y + 24) % 9 == 0 ? .2f : 0);
            Put(img, left + x, top * 2 + y, c);
        }
    }
    return img;
}

Image BuildPerkSheet() {
    Image img = x2::Sheet(11 * P_COUNT, 22);
    Letters g;
    auto draw = [&](const char* art, int x0, int y0) {
        int x = 0, y = 0;
        for (const char* c = art; *c; ++c) {
            if (*c == '/') { x = 0; ++y; continue; }
            if (*c != '.' && x0 + x < 11 && y0 + y < 11) g[static_cast<size_t>(y0 + y)][static_cast<size_t>(x0 + x)] = *c;
            ++x;
        }
    };
    for (int p = 0; p < P_COUNT; ++p) {
        const PerkIcon icon = p <= P_Dig ? PerkIcon{p, 0} : kNewIcons[p - P_ShotSpeed];
        g.assign(11, std::string(11, '.'));
        draw(icon.base < P_COUNT ? kPerkArt[icon.base] : kGlyphs[icon.base - P_COUNT], 0, 0);
        if (icon.mark) {
            for (size_t y = 5; y < 11; ++y) for (size_t x = 5; x < 11; ++x) g[y][x] = '.';  // room for the mark
            draw(MarkArt(icon.mark), 6, 6);
        }
        // Greys: the colour of the group tints them, so the relief stays.
        const Letters d = Doubled(g); auto at = [&](int x, int y) { return x < 0 || y < 0 || x > 21 || y > 21 ? '.' : d[static_cast<size_t>(y)][static_cast<size_t>(x)]; };
        for (int y = 0; y < 22; ++y) for (int x = 0; x < 22; ++x) if (const char c = at(x, y); c != '.') {
            const unsigned char v = at(x, y + 1) != c ? 176 : at(x + 1, y) != c ? 206 : at(x, y - 1) != c || at(x - 1, y) != c ? 255 : 232;
            Put(img, p * 22 + x, y + (c == 'o' ? 22 : 0), {v, v, v, 255});
        }
    }
    return img;
}

Image BuildChestSheet() {
    using x2::Box; using x2::Ball; using x2::Disc;
    Image img = x2::Sheet(24 * 10, 22);
    for (int r = 0; r < 5; ++r) for (int open = 0; open < 2; ++open) {
        const int x = (r * 2 + open) * 24 + 2;
        const Color trim = r == 0 ? Color{170, 178, 196, 255} : RarityColor(static_cast<Rarity>(r));
        const Color wood = r == 4 ? Color{122, 60, 74, 255} : r == 3 ? Color{88, 58, 116, 255} : r == 2 ? Color{70, 82, 128, 255} : Color{146, 92, 54, 255};
        // Planks with their grain and nails; the metal has a light edge and rivets.
        auto planks = [&](float y0, float h, Color c) {
            for (int j = 0; j < static_cast<int>(h * 2); ++j) for (int i = 0; i < 40; ++i) { const int q = j % 6; Box(img, x + i * .5f, y0 + j * .5f, .5f, .5f, Shade(c, q == 5 ? -.34f : q == 0 ? .16f : Noise(i / 4, j / 6 * 5 + q, r + open * 7) > .72f ? -.1f : -.01f * j)); }
        };
        auto band = [&](float bx, float by, float w, float h) {
            Box(img, bx, by, w, h, trim); Box(img, bx, by, w, .5f, Shade(trim, .45f)); Box(img, bx, by, .5f, h, Shade(trim, .3f)); Box(img, bx + w - .5f, by, .5f, h, Shade(trim, -.35f)); Box(img, bx, by + h - .5f, w, .5f, Shade(trim, -.35f));
            for (float q = 1; q < std::max(w, h); q += 3) { const float rx = w > h ? bx + q : bx + w * .5f - .5f, ry = w > h ? by + h * .5f - .5f : by + q; Box(img, rx, ry, .5f, .5f, Shade(trim, .7f)); Box(img, rx + .5f, ry + .5f, .5f, .5f, Shade(trim, -.45f)); }
        };
        planks(12, 9, wood); Box(img, x, 20.5f, 20, .5f, Shade(wood, -.5f));
        if (!open) {
            for (int j = 0; j < 16; ++j) { const float y = 4 + j * .5f, in = j < 2 ? 2 - j * .5f : j < 5 ? 1 - j * .1f : .5f; Box(img, x + in, y, 20 - in * 2, .5f, Shade(wood, j == 0 ? .42f : j < 3 ? .26f : j % 6 == 5 ? -.18f : .12f - j * .008f)); }
            band(x + 3, 4, 2, 17); band(x + 15, 4, 2, 17); band(x, 11, 20, 2);
            Box(img, x + 7.5f, 8.5f, 5, 7, kOutline); Box(img, x + 8, 9, 4, 6, Shade(trim, .3f)); Box(img, x + 8, 9, 4, .5f, Shade(trim, .8f)); Box(img, x + 8, 14.5f, 4, .5f, Shade(trim, -.3f)); Box(img, x + 9.5f, 10.5f, 1, 1.5f, kOutline); Box(img, x + 9.5f, 12, 1, 1.5f, {60, 48, 76, 255});
            if (r >= 3) for (int s = 0; s < 2; ++s) { Ball(img, x + 3.5f + s * 12, 7.5f, 1, 1, r == 4 ? Color{255, 96, 84, 255} : Color{120, 240, 255, 255}); Box(img, x + 3 + s * 12, 7, .5f, .5f, WHITE); }
        } else {
            planks(1, 4, Shade(wood, -.12f)); band(x + 1, 4.5f, 18, 1.5f); Box(img, x + 1, 6, 18, 2, Shade(wood, -.72f));
            // What is inside shines: coins, a gem and sparks.
            for (int i = 0; i < 36; ++i) { const float top = 8.5f - 1.3f * std::sin(i / 35.0f * PI) - (i * 7 % 5) * .2f; Box(img, x + 1 + i * .5f, top, .5f, 12 - top, Shade(trim, .5f - (i * 5 % 7) * .07f)); }
            for (int k = 0; k < 7; ++k) Ball(img, x + 2.5f + k * 2.5f, 9.5f + k % 2 * .8f, 1.2f, 1, Shade({255, 214, 96, 255}, k % 3 * .12f)); Ball(img, x + 10.0f, 8, 1.6f, 1.5f, r == 4 ? Color{255, 84, 96, 255} : Color{96, 226, 255, 255}); Box(img, x + 9, 7, 1, .5f, WHITE);
            planks(12, 9, wood); Box(img, x, 20.5f, 20, .5f, Shade(wood, -.5f)); band(x + 3, 12, 2, 9); band(x + 15, 12, 2, 9); band(x, 11.5f, 20, 1.5f);
        }
        Outline(img, (x - 2) * 2, 0, 48, 44);
    }
    return img;
}
}  // namespace

void Art::Load() {
    for (int i = 0; i < kWeaponCount; ++i) weapons_[i] = BuildWeapon(Weapon(i));
    Image p = BuildPerkSheet(); perks_ = Upload(p);
    Image c = BuildChestSheet(); chests_ = Upload(c);

    Image g = GenImageColor(128, 128, BLANK);
    for (int y = 0; y < 128; ++y) for (int x = 0; x < 128; ++x) {
        const float d = std::sqrt((x - 63.5f) * (x - 63.5f) + (y - 63.5f) * (y - 63.5f)) / 64;
        const float v = std::max(0.0f, 1 - d);
        Put(g, x, y, {255, 255, 255, static_cast<unsigned char>(255 * std::floor(v * v * 20) / 20)});  // stepped: keeps the pixel look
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
    DrawTexturePro(t, Art2(frame * s, 0, left ? -s : s, s), {feet.x - s * scale * .5f, feet.y - (s - 1) * scale, s * scale, s * scale}, {}, 0, tint);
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
        DrawLineEx(shoulder, elbow, t, tinted(a)); DrawLineEx(elbow, hand, t, tinted(b)); DrawCircleV(elbow, t * .5f, tinted(b)); DrawCircleV(shoulder, t * .5f, tinted(a));
        DrawCircleV(hand, t * .5f + .2f * scale, tinted(pass ? palm : kOutline));
    }
    // A line of light along the sleeve, the cuff and the knuckles.
    const float up = .7f * scale, thin = std::max(.5f, .5f * scale);
    DrawLineEx({shoulder.x, shoulder.y - up}, {elbow.x, elbow.y - up}, thin, tinted(Shade(sleeve, .25f))); DrawLineEx({elbow.x, elbow.y - up}, {hand.x, hand.y - up}, thin, tinted(Shade(sleeve, .16f)));
    const float fx = hand.x - elbow.x, fy = hand.y - elbow.y, fl = std::max(.01f, std::sqrt(fx * fx + fy * fy)); const Vector2 cuff{hand.x - fx / fl * 1.8f * scale, hand.y - fy / fl * 1.8f * scale};
    DrawLineEx({cuff.x - fy / fl * w * .5f, cuff.y + fx / fl * w * .5f}, {cuff.x + fy / fl * w * .5f, cuff.y - fx / fl * w * .5f}, thin, tinted(Shade(sleeve, -.4f)));
    DrawRectangleRec({hand.x - .5f * scale, hand.y - 1 * scale, scale, .5f * scale}, tinted(Shade(palm, .3f)));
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
    const float w = WideOf(t), h = TallOf(t), gy = flip ? h - g.y - 1.5f : g.y + 1.5f;
    DrawTexturePro(t, Art2(0, 0, w, flip ? -h : h), {hand.x, hand.y, w * scale, h * scale}, {(g.x + 1.5f) * scale, gy * scale}, angle * RAD2DEG, tint);
}

void Art::DrawWeaponIcon(int weapon, Rectangle box, Color tint, int skin) {
    const Texture2D t = WeaponTexture(weapon, skin);
    const float w = WideOf(t), h = TallOf(t), s = std::max(1.0f, std::floor(std::min(box.width / w, box.height / h) * kArtScale) / kArtScale);
    DrawTexturePro(t, Art2(0, 0, w, h), {std::floor(box.x + (box.width - w * s) * .5f), std::floor(box.y + (box.height - h * s) * .5f), w * s, h * s}, {}, 0, tint);
}

void Art::DrawPerkIcon(int perk, Vector2 at, float scale, Color main, Color second) {
    const Rectangle d{at.x, at.y, 11 * scale, 11 * scale};
    const Rectangle body = Art2(perk * 11.0f, 0, 11, 11), more = Art2(perk * 11.0f, 11, 11, 11); const Color shade = ColorAlpha(BLACK, .5f * main.a / 255.0f);
    DrawTexturePro(perks_, body, {d.x + scale * .5f, d.y + scale, d.width, d.height}, {}, 0, shade); DrawTexturePro(perks_, more, {d.x + scale * .5f, d.y + scale, d.width, d.height}, {}, 0, shade);
    DrawTexturePro(perks_, body, d, {}, 0, main);
    DrawTexturePro(perks_, more, d, {}, 0, second);
}

void Art::DrawItem(int item, Vector2 at, float scale, Color tint) {
    if (!items_.id) { Image img = BuildItems(); items_ = Upload(img); }
    DrawTexturePro(items_, Art2(item * 12.0f, 0, 12, 12), {at.x, at.y, 12 * scale, 12 * scale}, {}, 0, tint);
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
    DrawTexturePro(chests_, Art2((static_cast<int>(rarity) * 2 + open) * 24.0f, 0, 24, 22), {ground.x - 12 * scale, ground.y - 21 * scale, 24 * scale, 22 * scale}, {}, 0, tint);
}

void Art::DrawGlow(Vector2 at, float radius, Color color) {
    DrawTexturePro(glow_, {0, 0, 128, 128}, {at.x - radius, at.y - radius, radius * 2, radius * 2}, {}, 0, color);
}

Texture2D Art::Giant(int kind, bool part) {
    auto [it, added] = giants_.try_emplace(kind * 2 + part);
    if (added) { Image img = part ? BuildGiantPart(kind) : BuildGiantSheet(kind); it->second = Upload(img); }
    return it->second;
}

RenderTexture2D Art::BakeMap(const world::Map& map, royale::Theme theme, int x, int y, int w, int h) {
    RenderTexture2D rt = LoadRenderTexture(w * 16 * canvasScale, h * 16 * canvasScale);
    SetTextureFilter(rt.texture, TEXTURE_FILTER_POINT);
    BeginTextureMode(rt); ClearBackground(BLANK); EndTextureMode();
    PaintMap(rt, x, y, map, theme, std::max(0, x), std::max(0, y), std::min(world::MapWidth(map), x + w), std::min(world::MapHeight(map), y + h));
    return rt;
}

void Art::RepaintMap(const RenderTexture2D& baked, int left, int top, const world::Map& map, royale::Theme theme, int x, int y) {
    const int w = baked.texture.width / (16 * canvasScale), h = baked.texture.height / (16 * canvasScale);
    const int x0 = std::max({0, left, x - 7}), y0 = std::max({0, top, y - 7}), x1 = std::min({world::MapWidth(map), left + w, x + 8}), y1 = std::min({world::MapHeight(map), top + h, y + 20});
    if (x0 < x1 && y0 < y1) PaintMap(baked, left, top, map, theme, x0, y0, x1, y1);
}

void Art::PaintMap(const RenderTexture2D& rt, int left, int top, const world::Map& map, royale::Theme theme, int x0, int y0, int x1, int y1) {
    const ThemeArt& art = Theme(theme);
    const Palette& p = ThemePalette(theme);
    const int w = world::MapWidth(map), h = world::MapHeight(map);
    auto solid = [&](int x, int y) { return x < 0 || y < 0 || x >= w || y >= h || world::IsSolid(map, x, y); };
    auto cell = [&](int c, int x, int y, Color tint = WHITE) { DrawTexturePro(art.tiles, Art2(c * 16.0f, 0, 16, 16), {x * 16.0f, y * 16.0f, 16, 16}, {}, 0, tint); };
    auto box = [](float x, float y, float w, float h, Color c) { DrawRectangleRec({x, y, w, h}, c); };
    const int unit = canvasScale;
    BeginTextureMode(rt);
    BeginScissorMode((x0 - left) * 16 * unit, (y0 - top) * 16 * unit, (x1 - x0) * 16 * unit, (y1 - y0) * 16 * unit);
    ClearBackground(BLANK);
    rlPushMatrix(); rlScalef(static_cast<float>(unit), static_cast<float>(unit), 1); rlTranslatef(left * -16.0f, top * -16.0f, 0);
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
        const float X = x * 16.0f, Y = y * 16.0f; const Color joint = ColorAlpha(Shade(p.c, -.62f), .45f), lit = ColorAlpha(Shade(p.b, -.1f), .28f);
        if (Metal(theme)) {  // plates with a light edge and screws
            box(X, Y + 15.5f, 16, .5f, joint); box(X, Y, 16, .5f, lit);
            if ((x * 7 + y * 3) % 4 == 0) { box(X, Y, .5f, 16, joint); box(X + .5f, Y, .5f, 16, lit); for (float q : {2.0f, 13.0f}) { box(X + 2, Y + q, 1, 1, lit); box(X + 2.5f, Y + q + .5f, .5f, .5f, joint); } }
            if (Noise(x, y, 21) > .86f) for (int k = 0; k < 4; ++k) { box(X + 4, Y + 4 + k * 2, 8, 1, joint); box(X + 4, Y + 5 + k * 2, 8, .5f, lit); }
        } else for (int k = 0; k < 2; ++k) {  // courses of stones, some of them missing a corner
            const float by = Y + k * 8, shift = (y * 2 + k) % 2 ? 8.0f : 0.0f; box(X, by + 7.5f, 16, .5f, joint); box(X + shift, by, .5f, 7.5f, joint); box(X + shift + .5f, by, .5f, 7.5f, lit); box(X, by, 16, .5f, lit);
            if (const float n = Noise(x * 2 + k, y, 23); n > .8f) { box(X + 3 + n * 6, by + 3, 2, .5f, joint); box(X + 4 + n * 6, by + 3.5f, 1.5f, .5f, joint); }
        }
        if (theme == Theme::Neon && y % 4 == 2 && x % 3 == 0 && Noise(x, y, 5) > .35f) { const Color light = Noise(x, y, 9) > .5f ? Color{250, 190, 110, 255} : Color{90, 220, 240, 255}; box(X + 3, Y + 2, 10, 8, ColorAlpha(light, .2f)); box(X + 3.5f, Y + 2.5f, 4, 3, ColorAlpha(light, .2f)); box(X + 7.5f, Y + 2, 1, 8, joint); }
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
        const float X = x * 16.0f, Y = y * 16.0f + 4, tall = (end - y) * 16.0f - 4, foot = end * 16.0f - 3; const Color light = Shade(post, .22f), dark = Shade(post, -.3f);
        for (int k = 0; k < 10; ++k) { box(X + 1 + k * .5f, Y + 1 + k * .5f, 2, 1.5f, k % 2 ? post : Shade(post, -.08f)); box(X + 13 - k * .5f, Y + 1 + k * .5f, 2, 1.5f, k % 2 ? post : Shade(post, -.08f)); box(X + 1 + k * .5f, Y + 1 + k * .5f, .5f, .5f, light); }
        box(X + 6, Y, 4, tall, post); box(X + 6, Y, .5f, tall, light); box(X + 6.5f, Y, .5f, tall, Shade(post, .1f)); box(X + 9.5f, Y, .5f, tall, dark);
        for (float q = 5; q < tall - 4; q += 11) { if (Metal(theme)) { box(X + 7.5f, Y + q, 1, 1, light); box(X + 8, Y + q + .5f, .5f, .5f, dark); } else box(X + 7 + Noise(x, static_cast<int>(q), 6) * 1.5f, Y + q, .5f, 4, dark); }
        box(X + 4, foot, 8, 3, post); box(X + 4, foot, 8, .5f, light); box(X + 4, foot + 2.5f, 8, .5f, dark); box(X + 5, Y + 6, 6, 1.5f, Shade(post, -.12f)); box(X + 5, Y + 6, 6, .5f, light);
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
            if (!solid(x, y + 1)) { box(X, Y + 12.5f, 16, 3.5f, ColorAlpha(Shade(p.c, -.5f), .6f)); box(X, Y + 15, 16, 1, Shade(p.c, -.55f)); }
            if (!solid(x - 1, y)) { box(X, Y, .5f, 16, Shade(p.a, .4f)); box(X + .5f, Y, 1, 16, ColorAlpha(Shade(p.a, .2f), .7f)); }
            if (!solid(x + 1, y)) { box(X + 13.5f, Y, 2.5f, 16, ColorAlpha(Shade(p.c, -.3f), .7f)); box(X + 15.5f, Y, .5f, 16, Shade(p.c, -.55f)); }
            // A chipped corner here and there.
            if (!solid(x - 1, y) && !solid(x, y + 1)) { box(X, Y + 15, 1, 1, Shade(p.c, -.55f)); } if (!solid(x + 1, y) && !solid(x, y + 1)) box(X + 15, Y + 14, 1, 1, Shade(p.c, -.6f));
        } else {
            const bool floor = solid(x, y + 1), roof = solid(x, y - 1) && y > 0;
            if (t == '.' && floor && n < .10f) cell(TcDecor + static_cast<int>(n * 29.9f), x, y);
            if (t == '.' && roof && !floor && n > .90f) cell(TcDecor + 4, x, y);
            if (t == '.' && floor) { box(X, Y + 13.5f, 16, 2.5f, ColorAlpha(BLACK, .1f)); box(X, Y + 15, 16, 1, ColorAlpha(BLACK, .14f)); }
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

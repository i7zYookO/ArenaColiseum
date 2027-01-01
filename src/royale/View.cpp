#include "royale/View.h"
#include "royale/Lang.h"

#include "core/Config.h"
#include "raymath.h"
#include "rlgl.h"
#include "world/Collision.h"

#include <algorithm>
#include <cmath>

namespace ac::royale {
namespace {
constexpr Color kElement[] = {{255, 236, 150, 255}, {255, 132, 44, 255}, {150, 232, 255, 255}, {120, 176, 255, 255}, {142, 230, 74, 255}};
Color Dim(Color c, float a) { c.a = static_cast<unsigned char>(c.a * std::clamp(a, 0.0f, 1.0f)); return c; }
Color TeamColor(const Fighter& f) { return kTeamColors[f.color % kColorCount]; }
void Pixel(Vector2 p, float s, Color c) { DrawRectangleRec({std::floor(p.x - s * .5f), std::floor(p.y - s * .5f), std::ceil(s), std::ceil(s)}, c); }
Snd FireSound(const WeaponDef& w) {
    switch (w.cls) {
        case WeaponClass::Pistol: return Snd::Pistol; case WeaponClass::Smg: return Snd::Smg; case WeaponClass::Rifle: return Snd::Rifle;
        case WeaponClass::Shotgun: return Snd::Shotgun; case WeaponClass::Precision: return Snd::Sniper; case WeaponClass::Heavy: return Snd::Heavy;
        case WeaponClass::Explosive: return Snd::Launcher; case WeaponClass::MachineGun: return Snd::Rifle;
        case WeaponClass::Grenade: case WeaponClass::Thrown: return Snd::Throw; case WeaponClass::Energy: return Snd::Laser2; default: return Snd::Magic;
    }
}
// What bosses and extras throw. False: it looks like any other bullet.
bool DrawOddShot(const Shot& s, float r, Vector2 d, float time) {
    const WeaponDef& w = Weapon(s.weapon); const Vector2 p = s.pos; const Color ink{22, 16, 32, 255};
    const float a = std::atan2(d.y, d.x) * RAD2DEG, spin = time * 700 + s.id * 40; const float side = d.x < 0 ? -1.0f : 1.0f;
    switch (s.weapon) {
        case W_Skull:
            DrawCircleV(p, r + 3, ink); DrawCircleV(p, r + 2, w.main); DrawRectangleRec({p.x - r * .6f, p.y + r * .7f, r * 1.2f, 4}, w.main);
            for (int k = -1; k <= 1; k += 2) DrawCircleV({p.x + k * (r * .42f) + side, p.y}, r * .32f, {30, 110, 66, 255});
            Pixel({p.x - r * .42f + side, p.y}, 1.5f, w.accent); Pixel({p.x + r * .42f + side, p.y}, 1.5f, w.accent); return true;
        case W_Bat: {
            const float flap = std::sin(time * 26 + s.id) * 5;
            for (int k = -1; k <= 1; k += 2) { DrawLineEx({p.x, p.y}, {p.x + k * 8.0f, p.y - flap}, 3, ink); DrawLineEx({p.x + k * 8.0f, p.y - flap}, {p.x + k * 11.0f, p.y + 2 - flap * .4f}, 2, w.main); }
            DrawCircleV(p, 3.4f, ink); DrawCircleV(p, 2.6f, w.main); Pixel({p.x + side, p.y - 1}, 1, {255, 80, 80, 255}); return true;
        }
        case W_Bubble: DrawCircleV(p, r + 2, Dim({170, 226, 255, 255}, .25f)); DrawRing(p, r + 1, r + 2.4f, 0, 360, 24, Dim({214, 244, 255, 255}, .85f)); DrawCircleV({p.x - r * .4f, p.y - r * .4f}, 1.6f, WHITE); return true;
        case W_Crescent: for (int k = 0; k < 9; ++k) { const float t = (a + (k - 4) * 19) * DEG2RAD, z = 3.4f - std::fabs(k - 4.0f) * .6f; DrawCircleV({p.x + std::cos(t) * (r + 5) - d.x * 5, p.y + std::sin(t) * (r + 5) - d.y * 5}, z, k % 2 ? Mix(w.main, WHITE, .5f) : w.main); } return true;
        case W_Bone: DrawRectanglePro({p.x, p.y, 12, 4}, {6, 2}, spin, ink); DrawRectanglePro({p.x, p.y, 11, 2.4f}, {5.5f, 1.2f}, spin, w.main);
            for (int k = -1; k <= 1; k += 2) DrawCircleV({p.x + k * 5.5f * std::cos(spin * DEG2RAD), p.y + k * 5.5f * std::sin(spin * DEG2RAD)}, 2.4f, w.main); return true;
        case W_Feather: DrawRectanglePro({p.x, p.y, 13, 4}, {6, 2}, a, w.main); DrawRectanglePro({p.x, p.y, 11, 1}, {5, .5f}, a, Mix(w.accent, WHITE, .4f)); return true;
        case W_Snowball: case W_Cannon: DrawCircleV(p, r + 1.2f, ink); DrawCircleV(p, r, w.main); DrawCircleV({p.x - r * .3f, p.y - r * .3f}, r * .42f, Mix(w.accent, WHITE, .4f)); return true;
        case W_Ball: DrawCircleV(p, r + 1.2f, ink); DrawCircleSector(p, r, spin * .3f, spin * .3f + 180, 16, w.main); DrawCircleSector(p, r, spin * .3f + 180, spin * .3f + 360, 16, w.accent); DrawCircleV(p, r * .35f, WHITE); return true;
        case W_Sting: DrawLineEx({p.x - d.x * 7, p.y - d.y * 7}, {p.x + d.x * 5, p.y + d.y * 5}, 3.4f, ink); DrawLineEx({p.x - d.x * 6, p.y - d.y * 6}, {p.x + d.x * 5, p.y + d.y * 5}, 2, w.main); return true;
        case W_Flame: case W_Ember: { const float t = std::clamp(s.age / .9f, 0.0f, 1.0f), z = r * (.8f + .3f * std::sin(time * 30 + s.id));
            DrawCircleV({p.x - d.x * 4, p.y - d.y * 4 - 2}, z, Dim({230, 70, 40, 255}, .8f)); DrawCircleV(p, z, Mix({255, 210, 90, 255}, {255, 120, 40, 255}, t)); DrawCircleV(p, z * .5f, {255, 246, 190, 255}); return true; }
        case W_Light: { for (int k = 0; k < 4; ++k) { const float t = time * 5 + k * PI / 2; DrawLineEx(p, {p.x + std::cos(t) * (r + 4), p.y + std::sin(t) * (r + 4)}, 1.6f, w.accent); } DrawCircleV(p, r, w.main); DrawCircleV(p, r * .5f, WHITE); return true; }
        case W_Ink: case W_Slime: DrawCircleV({p.x - d.x * r, p.y - d.y * r}, r * .6f, w.main); DrawCircleV(p, r + 1, ink); DrawCircleV(p, r, w.main); DrawCircleV({p.x - r * .3f, p.y - r * .35f}, r * .3f, Mix(w.accent, WHITE, .5f)); return true;
        case W_Web: for (int k = 0; k < 4; ++k) { const float t = k * PI / 4 + s.id; DrawLineEx({p.x - std::cos(t) * (r + 2), p.y - std::sin(t) * (r + 2)}, {p.x + std::cos(t) * (r + 2), p.y + std::sin(t) * (r + 2)}, 1, w.main); } DrawRing(p, r - 1, r, 0, 360, 8, w.main); DrawRing(p, r * .5f - .6f, r * .5f + .4f, 0, 360, 8, w.main); return true;
        case W_Moon: DrawRectanglePro({p.x, p.y, r * 3, r * 1.2f}, {r * 1.5f, r * .6f}, a, ink); DrawRectanglePro({p.x, p.y, r * 2.7f, r * .8f}, {r * 1.35f, r * .4f}, a, w.main); DrawRectanglePro({p.x, p.y, r * 1.5f, 1}, {0, .5f}, a, WHITE); return true;
        case W_Pearl: DrawCircleV(p, r + 1.6f, ink); DrawCircleV(p, r + .6f, w.main); Pixel({p.x - 1, p.y - 1}, 2, WHITE); return true;
        case W_Molotov: DrawRectanglePro({p.x, p.y, 9, 5}, {4, 2.5f}, spin, ink); DrawRectanglePro({p.x, p.y, 7, 3}, {3, 1.5f}, spin, w.main); Pixel({p.x + std::cos(spin * DEG2RAD) * 6, p.y + std::sin(spin * DEG2RAD) * 6}, 3, {255, 190, 80, 255}); return true;
        default: return false;
    }
}
}  // namespace

void BeginLayer(const RenderTexture2D& target, bool transparent) {
    BeginTextureMode(target);
    ClearBackground(transparent ? BLANK : BLACK);
    // The scale goes in the projection: cameras replace the other matrix.
    layerScale = canvasScale;
    rlMatrixMode(RL_PROJECTION); rlLoadIdentity(); rlOrtho(0, static_cast<double>(target.texture.width) / layerScale, static_cast<double>(target.texture.height) / layerScale, 0, 0, 1); rlMatrixMode(RL_MODELVIEW);
    if (!transparent) return;
    rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ONE, RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);
}
void EndLayer(bool transparent) { if (transparent) EndBlendMode(); EndTextureMode(); layerScale = 1; }
namespace {
// Enlarges by any amount with every pixel of the same size: only the line
// between two of them is blended.
const char* const kSharp =
#if defined(PLATFORM_ANDROID) || defined(GRAPHICS_API_OPENGL_ES2)
    "#version 100\nprecision highp float;\nvarying vec2 fragTexCoord;\nvarying vec4 fragColor;\n#define OUT gl_FragColor\n#define TEX texture2D\n"
#else
    "#version 330\nin vec2 fragTexCoord;\nin vec4 fragColor;\nout vec4 finalColor;\n#define OUT finalColor\n#define TEX texture\n"
#endif
    "uniform sampler2D texture0;\nuniform vec4 colDiffuse;\nuniform vec2 size;\nuniform vec2 step1;\nuniform vec4 inside;\n"
    "void main() {\n vec2 p = fragTexCoord * size; vec2 seam = floor(p + 0.5); p = seam + clamp((p - seam) / step1, -0.5, 0.5);\n"
    " OUT = TEX(texture0, clamp(p, inside.xy, inside.zw) / size) * colDiffuse * fragColor;\n}\n";
struct Sharp { Shader shader{}; int size{-1}, step{-1}, inside{-1}; };
const Sharp& SharpShader() {
    static Sharp s;
    if (!s.shader.id) { s.shader = LoadShaderFromMemory(nullptr, kSharp); s.size = GetShaderLocation(s.shader, "size"); s.step = GetShaderLocation(s.shader, "step1"); s.inside = GetShaderLocation(s.shader, "inside"); }
    return s;
}
}  // namespace
void PresentLayer(const RenderTexture2D& layer, Rectangle dest, bool transparent, float alpha, Vector2 used) {
    const float W = static_cast<float>(layer.texture.width), H = static_cast<float>(layer.texture.height), w = used.x > 0 ? used.x * canvasScale : W, h = used.y > 0 ? used.y * canvasScale : H;
    const Sharp& sharp = SharpShader(); const float size[2] = {W, H}, step[2] = {std::min(1.0f, w / std::max(1.0f, dest.width)), std::min(1.0f, h / std::max(1.0f, dest.height))}, inside[4] = {.5f, H - h + .5f, w - .5f, H - .5f};
    SetShaderValue(sharp.shader, sharp.size, size, SHADER_UNIFORM_VEC2); SetShaderValue(sharp.shader, sharp.step, step, SHADER_UNIFORM_VEC2); SetShaderValue(sharp.shader, sharp.inside, inside, SHADER_UNIFORM_VEC4);
    BeginShaderMode(sharp.shader);
    const unsigned char a = static_cast<unsigned char>(255 * std::clamp(alpha, 0.0f, 1.0f));
    if (transparent) BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
    else { rlSetBlendFactors(RL_ONE, RL_ZERO, RL_FUNC_ADD); BeginBlendMode(BLEND_CUSTOM); }  // ignore leftover alpha
    DrawTexturePro(layer.texture, {0, H - h, w, -h}, dest, {}, 0, {a, a, a, a});
    EndBlendMode(); EndShaderMode();
}

std::string ZoneText(const Zone& z) {
    if (z.phase >= 6) return "MUERTE SÚBITA";
    const int s = std::max(0, static_cast<int>(std::ceil(z.timer)));
    return (z.shrinking ? "La zona se cierra: " : z.phase ? "Descanso: " : "Se cierra en: ") + std::to_string(s) + " s";
}

// A little skull, the sign of a kill. Painted by hand, two dots per unit.
static void DrawSkull(Vector2 at, float k, Color bone, Color eyes) {
    static const char* const rows[] = {"...#######...", "..#ooooooo#..", ".#ooooooooo#.", "#ooooooooooo#", "#ooooooooooo#", "#oxxxoooxxxo#", "#oxxxoooxxxo#", "#oxxoooooxxo#", ".#ooooxoooo#.", "..#ooooooo#..", "...#o#o#o#...", "...#o#o#o#...", "....#####...."};
    const float s = .5f * k; const Color line{14, 9, 26, bone.a};
    for (int y = 0; y < 13; ++y) for (int x = 0; x < 13; ++x) if (const char c = rows[y][x]; c != '.')
        DrawRectangleRec({at.x + (x - 6.5f) * s, at.y + (y - 6.5f) * s, s + .02f, s + .02f}, c == '#' ? line : c == 'x' ? eyes : y > 7 || x > 9 ? Mix(bone, {150, 140, 176, bone.a}, .45f) : bone);
}
// A column of light over something worth walking to. The sway needs no clock of its own.
static void Beacon(Vector2 at, Color c) {  // inside an additive block
    DrawRectangleGradientV(static_cast<int>(at.x) - 5, static_cast<int>(at.y) - 58, 10, 56, Dim(c, 0), Dim(c, .4f));
    DrawRectangleGradientV(static_cast<int>(at.x) - 1, static_cast<int>(at.y) - 66, 3, 64, Dim(WHITE, 0), Dim(Mix(c, WHITE, .5f), .55f));
}

std::vector<int> View::Around(const Match& m, int me) const {
    std::vector<int> all; if (me < 0 || !m.fighters[me].alive || m.over) return all;
    if (m.NearChest(me) >= 0) all.push_back(-1);
    for (int i : m.Reach(me)) if (static_cast<int>(all.size()) < kRows) all.push_back(i);
    return all;
}
int View::Chosen(const Match& m, const std::vector<int>& around) {
    for (size_t i = 0; i < around.size(); ++i) if (chosen_ == (around[i] < 0 ? 0 : m.drops[static_cast<size_t>(around[i])].id)) return static_cast<int>(i);
    chosen_ = -1; return 0;
}
void View::Choose(const Match& m, int step) {
    const std::vector<int> around = Around(m, anchorMe_); if (around.empty()) return;
    const int n = static_cast<int>(around.size()), at = around[static_cast<size_t>(((Chosen(m, around) + step) % n + n) % n)];
    chosen_ = at < 0 ? 0 : m.drops[static_cast<size_t>(at)].id;
}
uint16_t View::ChosenId(const Match& m, int me) {
    const std::vector<int> around = Around(m, me); if (around.empty()) return 0;
    const int at = around[static_cast<size_t>(Chosen(m, around))]; return at < 0 ? 0 : m.drops[static_cast<size_t>(at)].id;
}

void View::Unload() {
    for (const Chunk& c : chunks_) UnloadRenderTexture(c.rt);
    chunks_.clear();
    if (mini_.id) UnloadTexture(mini_);
    if (veil_.id) UnloadTexture(veil_);
    mini_ = {}; veil_ = {};
}

// Only the pieces that can be seen are painted; the ones left behind go away.
void View::BakeAround(const Match& m) {
    constexpr int side = kChunk * 16;
    const int w = world::MapWidth(m.map), h = world::MapHeight(m.map);
    const int x0 = std::max(0, static_cast<int>((camera_.x - vw_ * .5f - 12) / side)), x1 = std::min((w - 1) / kChunk, static_cast<int>((camera_.x + vw_ * .5f + 12) / side));
    const int y0 = std::max(0, static_cast<int>((camera_.y - vh_ * .5f - 12) / side)), y1 = std::min((h - 1) / kChunk, static_cast<int>((camera_.y + vh_ * .5f + 12) / side));
    auto have = [&](int x, int y) { for (Chunk& c : chunks_) if (c.x == x && c.y == y) { c.used = time_; return true; } return false; };
    auto bake = [&](int x, int y) {
        if (chunks_.size() >= 20) {
            auto old = std::min_element(chunks_.begin(), chunks_.end(), [](const Chunk& a, const Chunk& b) { return a.used < b.used; });
            UnloadRenderTexture(old->rt); chunks_.erase(old);
        }
        chunks_.push_back({x, y, time_, art_.BakeMap(m.map, m.theme, x * kChunk, y * kChunk, kChunk, kChunk)});
    };
    for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) if (!have(x, y)) bake(x, y);
    // One neighbour per frame, before it is needed.
    for (int y = y0 - 1; y <= y1 + 1; ++y) for (int x = x0 - 1; x <= x1 + 1; ++x) {
        if (x < 0 || y < 0 || x > (w - 1) / kChunk || y > (h - 1) / kChunk) continue;
        const float dx = std::max({x * side - camera_.x, camera_.x - (x + 1) * side, 0.0f}) - vw_ * .5f, dy = std::max({y * side - camera_.y, camera_.y - (y + 1) * side, 0.0f}) - vh_ * .5f;
        if (dx < 110 && dy < 80 && !have(x, y)) { bake(x, y); return; }
    }
}

void View::Begin(const Match& m, int me) {
    Unload();
    const int w = world::MapWidth(m.map), h = world::MapHeight(m.map);
    Image img = GenImageColor(w, h, {14, 11, 28, 170});
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        const char t = m.map.rows[y][x];
        if (world::IsSolid(m.map, x, y)) ImageDrawPixel(&img, x, y, {122, 112, 170, 255});
        else if (world::IsPlatform(m.map, x, y)) ImageDrawPixel(&img, x, y, {78, 70, 122, 255});
        else if (t == '~') ImageDrawPixel(&img, x, y, art_.Theme(m.theme).lavaA);
    }
    mini_ = LoadTextureFromImage(img); UnloadImage(img); SetTextureFilter(mini_, TEXTURE_FILTER_POINT);
    particles_.clear(); floating_.clear(); flashes_.clear(); bolts_.clear(); feed_.clear(); banners_.clear(); beams_.clear(); warnings_.clear(); rocks_.clear(); strikes_.clear(); sky_ = veilT_ = 0; zoom_ = 1; links.clear();
    introN_ = 0; landT_ = introAt_ = 0; anim_ = {}; time_ = shake_ = hurtFlash_ = offerT_ = 0; watching = -1; offersSeen_ = 0;
    streakT_ = heartT_ = hitT_ = killT_ = countT_ = 0; skulls_.clear(); streak_ = tick_ = 0; held_ = -1; duel_ = false;
    camera_ = m.fighters[std::max(0, me)].Center(); star = -1; hurry = 1;
    const char* goals[] = {"Entra desde la orilla, junta mejoras y sé el último en pie", "Elige cualquier arma. Gana quien llegue a 20 kills", "", "Cada kill te da otra arma y otro poder. Termina la escalera", "", "", "Cien luchadores y un mapa enorme. Cada lugar cuenta para tu rango", "Haz lo que quieras: abre el panel con F1"};
    if (IsSmall(m.config.mode) && me >= 0 && !m.fighters[me].active) { Say(ModeName(m.config.mode), "Esta la ves desde la grada. Te toca en las siguientes", ink::Gold, 5); return; }
    if (m.config.mode == GameMode::Duel) { Say(ModeName(m.config.mode), TextFormat("Gana quien llegue a %d kills", m.TeamGoal()), ink::Gold, 4); return; }
    if (HasTeams(m.config.mode) && me >= 0) { const int t = m.fighters[me].team; Say(std::string("Eres de los ") + kTeamNames[t], TextFormat("Ganan los primeros en juntar %d kills entre todos", m.TeamGoal()), kTeamColors[kTeamInk[t]], 5); return; }
    if (!m.config.intro || !IsChaos(m.config.mode)) Say(IsChaos(m.config.mode) ? m.map.name : ModeName(m.config.mode), goals[static_cast<int>(m.config.mode)], ink::Gold, 4);
}

// A block broke: repaint that part of the arena and of the minimap.
void View::Repaint(const Match& m, Vector2 at) {
    const int tx = static_cast<int>(std::floor(at.x / 16)), ty = static_cast<int>(std::floor(at.y / 16));
    for (const Chunk& c : chunks_) art_.RepaintMap(c.rt, c.x * kChunk, c.y * kChunk, m.map, m.theme, tx, ty);
    if (!mini_.id) return;
    for (int y = ty - 2; y <= ty + 2; ++y) for (int x = tx - 2; x <= tx + 2; ++x) {
        if (x < 1 || y < 1 || x >= mini_.width - 1 || y >= mini_.height - 1 || (m.map.rows[y][x] != '.' && m.map.rows[y][x] != '#')) continue;
        const Color clear = m.map.rows[y][x] == '#' ? Color{122, 112, 170, 255} : Color{14, 11, 28, 170};
        UpdateTextureRec(mini_, {static_cast<float>(x), static_cast<float>(y), 1, 1}, &clear);
    }
}

void View::Say(const std::string& title, const std::string& detail, Color color, float seconds) {
    if (banners_.size() > 3) banners_.pop_front();
    banners_.push_back({title, detail, color, seconds, seconds});
}

void View::Burst(Vector2 at, int n, Color color, float speed, float life, float gravity, float size, bool glow) {
    n = std::max(1, Few(n));
    for (int i = 0; i < n && particles_.size() < static_cast<size_t>(Few(900)); ++i) {
        const float a = rng_.Unit() * 2 * PI, s = speed * (.25f + rng_.Unit() * .75f), l = life * (.5f + rng_.Unit() * .5f);
        particles_.push_back({at, {std::cos(a) * s, std::sin(a) * s}, Mix(color, WHITE, rng_.Unit() * .3f), l, l, size * (.6f + rng_.Unit() * .7f), gravity, glow});
    }
}

float View::Hear(Vector2 at, float& pan) const {
    const float d = Vector2Distance(at, camera_);
    pan = std::clamp(.5f - (at.x - camera_.x) / 900, .15f, .85f);  // raylib: 1 = left
    return std::clamp(1.15f - d / 460, 0.0f, 1.0f);
}

void View::Consume(const Match& m, const std::vector<Event>& events, int me) {
    for (const Event& e : events) {
        float pan = .5f; const float ear = Hear(e.pos, pan);
        const bool near = Visible(e.pos, 80);
        const float vary = .93f + rng_.Unit() * .14f;
        auto name = [&](int i) { return i < 0 || i >= kMaxFighters ? std::string("La zona") : m.fighters[i].kind ? m.fighters[i].name : Own(m.fighters[i].name); };
        const Fighter& actor = m.fighters[std::min<int>(e.a, kMaxFighters - 1)];
        const bool giant = IsGiant(actor.kind);
        switch (e.type) {
            case EventType::ShotSpawn: {
                if (e.c & 3) { if (e.c & 2) sfx_.Play(Snd::Smg, .25f * ear, 1.6f, pan); break; }
                const WeaponDef& w = Weapon(e.b);
                sfx_.Play(FireSound(w), (e.a == me ? .75f : .5f) * ear, vary * std::clamp(1.25f - w.damage / 160, .7f, 1.3f), pan);
                if (near) {
                    flashes_.push_back({e.pos, 9 + std::min(10.0f, w.damage * .12f), .06f, .06f, Mix(w.main, {255, 230, 150, 255}, .6f), false});
                    if (e.a == me) shake_ = std::max(shake_, std::min(2.6f, w.damage * w.pellets * .018f));
                    if (w.cls != WeaponClass::Exotic && rng_.Chance(.7f)) particles_.push_back({e.pos, {-e.vel.x * .08f + rng_.Signed() * 20, -90 - rng_.Unit() * 50}, {240, 196, 90, 255}, .5f, .5f, 1.6f, 520, false});
                }
                break;
            }
            case EventType::ShotEnd: if (near) Burst(e.pos, 4, {255, 230, 160, 255}, 90, .2f); break;
            case EventType::Blast: {
                const bool pull = e.b == 1;
                if (giant && e.value > 100) shake_ = std::max(shake_, 9 * ear);
                sfx_.Play(Snd::Blast, std::min(1.0f, .45f + e.value / 90) * ear, vary * std::clamp(1.5f - e.value / 90, .7f, 1.4f), pan);
                if (!near) break;
                const Color c = pull ? Color{160, 100, 250, 255} : Color{255, 166, 60, 255};
                flashes_.push_back({e.pos, e.value * 1.15f, .16f, .16f, Mix(c, WHITE, .5f), false});
                flashes_.push_back({e.pos, e.value, .32f, .32f, c, true});
                Burst(e.pos, static_cast<int>(10 + e.value * .4f), c, e.value * 4.2f, .45f, 120, 3, true);
                Burst(e.pos, static_cast<int>(6 + e.value * .2f), {90, 80, 96, 255}, e.value * 2, .8f, -60, 4);
                shake_ = std::max(shake_, std::min(6.0f, e.value * .08f * ear));
                break;
            }
            case EventType::Hit: {
                if (near) {
                    Burst(e.pos, e.c ? 9 : 5, Mix(TeamColor(actor), {255, 70, 80, 255}, .5f), 130, .35f);
                    if (e.value >= 1 && (e.b == me || e.a == me)) floating_.push_back({{e.pos.x + rng_.Signed() * 7, e.pos.y - 14}, std::to_string(static_cast<int>(std::lround(e.value))) + (e.c ? "!" : ""), e.a == me ? ink::Bad : e.c ? ink::Gold : WHITE, .7f, e.c ? 20 : 10});
                }
                if (e.a == me) { hurtFlash_ = std::min(1.0f, hurtFlash_ + .25f + e.value * .015f); shake_ = std::max(shake_, std::min(4.0f, 1 + e.value * .06f)); sfx_.Play(Snd::Hurt, .55f, vary); }
                else if (e.b == me) { sfx_.Play(e.c ? Snd::Crit : Snd::Hit, .55f, vary); hitT_ = .16f; }
                break;
            }
            case EventType::Block: if (near) { Burst(e.pos, 6, {140, 220, 255, 255}, 120, .25f, 100, 2, true); sfx_.Play(Snd::Block, .5f * ear, vary, pan); } anim_[e.a].shield = .15f; break;
            case EventType::Spikes: sfx_.Play(Snd::Whoosh, .5f * ear, vary, pan); if (near) { flashes_.push_back({e.pos, e.value, .22f, .22f, {140, 220, 255, 255}, true}); Burst(e.pos, 14, {190, 236, 255, 255}, 220, .3f, 0, 2, true); } break;
            case EventType::ShieldBreak: sfx_.Play(Snd::Break, .6f * ear, vary, pan); if (near) Burst(e.pos, 16, {140, 220, 255, 255}, 170, .5f); if (e.a == me) floating_.push_back({{e.pos.x, e.pos.y - 22}, "¡Escudo roto!", ink::Sky, 1.1f, 10}); break;
            case EventType::Kill: {
                const int killer = e.b == 255 ? -1 : e.b;
                if (killer == me && e.a != me) { killT_ = .7f; countT_ = .9f; if (skulls_.size() > 11) skulls_.erase(skulls_.begin()); skulls_.push_back({e.pos, 2.2f, IsBoss(actor.kind)}); }
                if (e.a >= kContestants && actor.kind == K_Guard) { if (near) { Burst(e.pos, 22, {120, 118, 146, 255}, 200, .7f, 380, 3); flashes_.push_back({e.pos, 22, .22f, .22f, WHITE, true}); } sfx_.Play(killer == me ? Snd::Hit : Snd::Death, .5f * ear, .8f, pan); break; }
                if (killer != me && e.a != me && m.InPlay() > 30 && !feed_.empty() && feed_.front().life > 5.6f && !IsBoss(actor.kind)) { if (near) Burst(e.pos, 20, TeamColor(actor), 230, .8f, 380, 3); break; }  // a crowd falls too fast to read
                feed_.push_front({name(killer), name(e.a), killer >= 0 ? TeamColor(m.fighters[killer]) : Color{196, 120, 255, 255}, TeamColor(actor), e.c == 255 ? -1 : e.c, 6, killer == me || e.a == me});
                if (feed_.size() > 5) feed_.pop_back();
                if (near) { Burst(e.pos, 34, TeamColor(actor), 230, .8f, 380, 3); Burst(e.pos, 12, WHITE, 120, .5f, 0, 2, true); flashes_.push_back({e.pos, 26, .25f, .25f, WHITE, true}); }
                if (e.a >= kContestants) {
                    if (!IsBoss(actor.kind)) { sfx_.Play(Snd::Death, .4f * ear, 1.2f, pan); break; }
                    Burst(e.pos, 60, RarityColor(Creature(actor.kind).reward), 300, 1.1f, 300, 4, true); flashes_.push_back({e.pos, 90, .5f, .5f, {255, 220, 140, 255}, true}); shake_ = std::max(shake_, 6 * ear);
                    if (giant) for (int k = 0; k < 6; ++k) { const Vector2 at{e.pos.x + rng_.Signed() * 80, e.pos.y - 60 + rng_.Signed() * 80}; flashes_.push_back({at, 70 + 60 * rng_.Unit(), .4f + .1f * k, .4f + .1f * k, {255, 230, 170, 255}, k % 2 == 0}); Burst(at, 24, {255, 200, 110, 255}, 340, 1.3f, 200, 4, true); }
                    sfx_.Play(Snd::Roar, .8f * ear, giant ? .45f : .7f, pan);
                    if (killer == me) { Say("¡Derrotaste a " + actor.name + "!", "Elige tu recompensa", RarityColor(Creature(actor.kind).reward), 3); sfx_.Play(Snd::Kill, .9f); }
                    else if (killer >= 0) Say(name(killer) + " derrotó a " + actor.name, "", RarityColor(Creature(actor.kind).reward), 2.4f);
                }
                else if (killer == me && e.a != me) { Say("¡Eliminaste a " + name(e.a) + "!", e.value > 0 ? "Fuera de la arena" : "", ink::Gold, 1.9f); sfx_.Play(Snd::Kill, .8f); shake_ = std::max(shake_, 3.0f);
                    streak_ = streakT_ > 0 ? streak_ + 1 : 1; streakT_ = 6;
                    if (streak_ > 1) { banners_.pop_back(); Say(streak_ == 2 ? "¡DOBLE!" : streak_ == 3 ? "¡TRIPLE!" : streak_ == 4 ? "¡CUÁDRUPLE!" : "¡IMPARABLE!", "Eliminaste a " + name(e.a), {255, 120, 90, 255}, 2.2f); sfx_.Play(Snd::Streak, .8f, .9f + .1f * std::min(streak_, 6)); sfx_.Play(streak_ > 2 ? Snd::Wow : Snd::Cheer, streak_ > 2 ? .8f : .5f); sfx_.Speak(streak_ == 2 ? "doble" : streak_ == 3 ? "triple" : streak_ == 4 ? "cuadruple" : "imparable", 1); }
                }
                else if (e.a == me) { sfx_.Play(Snd::Death, .8f); if (IsChaos(m.config.mode)) sfx_.Play(Snd::Ooh, .7f); shake_ = 6; }
                else sfx_.Play(Snd::Death, .35f * ear, 1.3f, pan);
                break;
            }
            case EventType::ChestOpen: {
                const Color c = RarityColor(static_cast<Rarity>(std::min<int>(e.c, 4)));
                if (e.a == me) lootedT_ = 1.2f;  // the next power came from here
                sfx_.Play(Snd::Chest, .7f * ear, 1 + e.c * .06f, pan);
                if (near) { Burst(e.pos, 24, c, 170, .8f, 160, 2.4f, true); flashes_.push_back({e.pos, 30, .3f, .3f, c, false}); }
                break;
            }
            case EventType::Pickup: sfx_.Play(Snd::Pickup, .6f * ear, 1, pan); if (near) Burst(e.pos, 8, RarityColor(Weapon(e.b).rarity), 90, .4f, 0, 2, true); break;
            case EventType::PerkTaken: if (e.a == me) { sfx_.Play(Snd::Perk, .7f); gained_.push_back({e.b, 3.4f}); if (gained_.size() > 3) gained_.erase(gained_.begin()); } if (near) Burst(e.pos, 14, RarityColor(PerkInfo(e.b).rarity), 100, .7f, -90, 2.2f, true); break;
            case EventType::ComboUnlocked:
                if (e.a == me) { Say(std::string("¡COMBO! ") + ComboInfo(e.b).name, ComboInfo(e.b).effect, {255, 120, 220, 255}, 4); sfx_.Play(Snd::Combo, .9f); }
                if (near) { flashes_.push_back({e.pos, 60, .5f, .5f, {255, 120, 220, 255}, true}); Burst(e.pos, 40, {255, 150, 230, 255}, 200, 1, -40, 2.6f, true); }
                break;
            case EventType::Chain: if (near) bolts_.push_back({e.pos, e.vel, .18f}); sfx_.Play(Snd::Zap, .4f * ear, vary, pan); break;
            case EventType::Hazard: {
                const int k = std::min<int>(e.a, static_cast<int>(HazardKind::Count) - 1); const HazardKind kind = static_cast<HazardKind>(k);
                if (kind == HazardKind::HotPotato && e.value <= 0) {  // the bomb changed hands
                    sfx_.Play(Snd::Tick, .7f, 1.4f);
                    if (e.b == me) { Say("¡Tienes la bomba!", "Toca a alguien para pasársela", {255, 90, 70, 255}, 1.8f); sfx_.Play(Snd::Alarm, .5f, 1.3f); }
                    break;
                }
                const HazardGroup group = HazardGroupOf(kind); const std::string who = e.b < kContestants ? Own(m.fighters[e.b].name) : std::string();
                std::string tip = touch && kind == HazardKind::ZeroGravity ? "Nada con la palanca hacia donde quieras ir" : HazardHint(kind);
                if (!who.empty() && kind == HazardKind::HotPotato) tip = e.b == me ? "¡Tú tienes la bomba! Toca a alguien para pasársela" : who + " tiene la bomba. No dejes que te toque";
                if (!who.empty() && kind == HazardKind::Bounty) tip = e.b == me ? "¡Eres tú! Aguanta y te llevas un premio" : "Quien elimine a " + who + " gana un poder épico";
                Say(HazardName(kind), tip, group == HazardGroup::Good ? ink::Gold : group == HazardGroup::Map ? Color{190, 130, 255, 255} : group == HazardGroup::Weather ? Color{255, 120, 90, 255} : Color{255, 96, 140, 255}, group == HazardGroup::Map ? 4.4f : 3.8f);
                if (group == HazardGroup::Map) sfx_.Play(Snd::Gong, .8f, 1.2f);
                sfx_.Play(group == HazardGroup::Good ? Snd::Fanfare : Snd::Alarm, .7f); if (kind == HazardKind::Tsunami) sfx_.Play(Snd::Wave, .7f);
                sfx_.Speak("evento_" + std::to_string(k), 2);
                break;
            }
            case EventType::Meteor: rocks_.push_back({e.pos, e.value, e.value, e.b}); if (e.b == 0 || e.b == 5) sfx_.Play(Snd::Whoosh, .4f * ear, .6f, pan); break;
            case EventType::Dig:
                Repaint(m, e.pos);
                if (e.a) { if (near) Burst(e.pos, 8, Mix(art_.Theme(m.theme).dust, WHITE, .4f), 40, .5f, -30, 2.4f); break; }  // it grew back
                if (near) { Burst(e.pos, 6 + static_cast<int>(e.value) * 3, Mix(art_.Theme(m.theme).dust, {120, 100, 96, 255}, .5f), 150, .8f, 420, 3.4f); sfx_.Play(Snd::Crumble, .45f * ear, vary, pan); }
                break;
            case EventType::Beam: {
                const Color c = e.a == 255 ? Color{255, 90, 90, 255} : actor.kind == K_Eye ? Color{120, 180, 255, 255} : e.a >= kContestants ? Color{255, 120, 60, 255} : e.b < kShotKinds ? Weapon(e.b).main : Mix(TeamColor(actor), {255, 60, 80, 255}, .5f);
                beams_.push_back({e.pos, e.vel, e.value, .3f, c}); sfx_.Play(Snd::Laser, .75f * ear, vary, pan);
                if (near) { shake_ = std::max(shake_, 3.5f * ear); for (int k = 0; k < 14; ++k) Burst(Vector2Lerp(e.pos, e.vel, rng_.Unit()), 2, c, 90, .5f, -40, 2.4f, true); }
                break;
            }
            case EventType::Warn: warnings_.push_back({e.a, e.b, e.vel, e.value, e.value, giant}); sfx_.Play(Snd::Roar, .6f * ear, giant ? .7f : 1.1f, pan); break;
            case EventType::UseItem: {
                const ItemDef& item = ItemInfo(e.b);
                sfx_.Play(item.group == ItemGroup::Healing ? Snd::Heal : item.group == ItemGroup::Grenade ? Snd::Throw : item.group == ItemGroup::Mobility ? Snd::Whoosh : Snd::Perk, .6f * ear, vary, pan);
                if (near) Burst(e.pos, item.group == ItemGroup::Grenade ? 5 : 18, item.main, 110, .6f, item.group == ItemGroup::Healing ? -90.0f : 60.0f, 2.2f, true);
                if (e.a == me) floating_.push_back({{e.pos.x, e.pos.y - 20}, item.name, item.main, 1, 10});
                break;
            }
            case EventType::Attack: {
                if (!near) break;
                const Color c = e.a >= kContestants ? Color{255, 130, 80, 255} : Color{190, 120, 255, 255};
                switch (e.b) {
                    case S_Blink: for (Vector2 p : {e.pos, e.vel}) { flashes_.push_back({p, 34, .3f, .3f, {190, 120, 255, 255}, true}); Burst(p, 14, {190, 120, 255, 255}, 120, .5f, -40, 2.4f, true); } sfx_.Play(Snd::Portal, .6f * ear, vary, pan); break;
                    case S_Charge: case S_Dive: sfx_.Play(Snd::Whoosh, .8f * ear, .6f, pan); Burst(e.pos, 16, {230, 220, 210, 255}, 120, .5f, 60, 3); break;
                    case S_Summon: case S_Clones: case S_Eggs: case S_Skulls: case S_Bats: sfx_.Play(Snd::Magic, .8f * ear, .6f, pan); flashes_.push_back({e.pos, 60, .4f, .4f, {170, 255, 160, 255}, true}); break;
                    case S_Slow: case S_Nova: case S_Shards: sfx_.Play(Snd::Ice, .8f * ear, vary, pan); break;
                    case S_Tentacles: case S_Ink: case S_Puddles: sfx_.Play(Snd::Splash, .8f * ear, .6f, pan); break;
                    case S_Breath: case S_Flares: sfx_.Play(Snd::Wave, .5f * ear, 1.3f, pan); break;
                    case S_Storm: sfx_.Play(Snd::Zap, .8f * ear, .6f, pan); break;
                    case S_Drain: case S_Pull: case S_Abduct: sfx_.Play(Snd::Portal, .8f * ear, .5f, pan); break;
                    default: sfx_.Play(Snd::Launcher, .5f * ear, .7f, pan); break;
                }
                flashes_.push_back({e.pos, 40, .25f, .25f, c, false});
                break;
            }
            case EventType::Announce: {
                const News news = static_cast<News>(e.a); const std::string who = e.b < kContestants ? Own(m.fighters[e.b].name) : std::string();
                switch (news) {
                    case News::BossDown: sfx_.Play(Snd::Fanfare, .7f); sfx_.Play(Snd::Goal, e.b == me ? .75f : .4f); sfx_.Speak(e.b == me ? "derrotaste" : "cayo", 2); sfx_.Speak("jefe_" + std::to_string(e.c), 2); break;
                    case News::EventBoss:
                        Say("¡" + std::string(Creature(e.c).name) + "!", std::string("Jefe de evento: ") + Creature(e.c).hint, {255, 110, 60, 255}, 4.5f);
                        sfx_.Play(Snd::Gong, .9f); sfx_.Speak("llega", 3); sfx_.Speak("jefe_" + std::to_string(e.c), 3); break;
                    case News::Left50: Say("¡Quedan 50!", m.config.totalFighters >= 90 ? "La mitad ya está fuera" : "Esto apenas empieza", ink::Gold, 2.4f); sfx_.Play(Snd::Gong, .7f); sfx_.Play(Snd::Cheer, .5f); if (m.config.totalFighters >= 90) sfx_.Speak("quedan_50", 2); break;
                    case News::Left25: Say("¡Quedan 25!", "Esto se pone bueno", ink::Gold, 2.4f); sfx_.Play(Snd::Gong, .7f); sfx_.Play(Snd::Cheer, .5f); sfx_.Speak("quedan_25", 2); break;
                    case News::Left10: Say("¡Quedan 10!", "Aquí empieza lo bueno", {255, 150, 80, 255}, 2.8f); sfx_.Play(Snd::Gong, .8f); sfx_.Play(Snd::Wow, .6f); sfx_.Speak("quedan_10", 2); break;
                    case News::Left3: Say("¡Quedan 3!", "Nadie parpadee", {255, 120, 90, 255}, 2.8f); sfx_.Play(Snd::Gong, .8f); sfx_.Speak("quedan_3", 2); break;
                    case News::FirstBlood: Say(e.b == me ? "¡La primera es tuya!" : "¡Primera eliminación!", e.b == me ? "" : who, {255, 96, 96, 255}, 2); sfx_.Play(Snd::Fanfare, .5f); sfx_.Speak("primera", 1); break;
                    case News::ChestsBack: Say("¡Los cofres se cerraron!", "Todos tienen un poder nuevo. Ábrelos otra vez", ink::Gold, 3); sfx_.Play(Snd::Chest, .7f); sfx_.Speak("cofres", 1); break;
                    case News::Streak: Say("¡" + (e.b == me ? std::string("Llevas ") : who + " lleva ") + std::to_string(e.c) + " seguidos!", e.b == me ? "" : "Que alguien lo detenga", {255, 120, 90, 255}, 2.4f); sfx_.Play(Snd::Streak, .6f); sfx_.Play(Snd::Wow, e.b == me ? .7f : .4f); sfx_.Speak("racha_" + std::to_string(e.c), 1); break;
                    case News::Champion: {  // the stadium explodes; the logo and the chant follow in the application
                        const bool teams = HasTeams(m.config.mode);
                        sfx_.Play(Snd::Goal, 1);
                        if (teams && m.config.mode != GameMode::Duel && e.b < kContestants) sfx_.Speak(m.fighters[e.b].team ? "gana_azul" : "gana_rojo", 4); else sfx_.Speak(e.b == me ? "ganaste" : "campeon", 4);
                        break;
                    }
                    default: break;
                }
                break;
            }
            case EventType::Step:
                if (e.a == me) Say(std::string(Weapon(e.b).name), "Arma " + std::to_string(e.c + 1) + " de " + std::to_string(kLadder), RarityColor(Weapon(e.b).rarity), 1.8f);
                else if (e.c == kLadder - 1) Say("¡" + actor.name + " va por la última arma!", "Detenlo", {255, 120, 90, 255}, 2.6f);
                break;
            case EventType::Heal: if (e.b == 1) { sfx_.Play(Snd::Ammo, .6f * ear, 1, pan); if (e.a == me) floating_.push_back({{e.pos.x, e.pos.y - 14}, "+ balas", ink::Gold, .9f, 10}); break; } sfx_.Play(Snd::Heal, .5f * ear, 1, pan); if (near) Burst(e.pos, 10, ink::Good, 70, .6f, -120, 2, true); if (e.a == me) floating_.push_back({{e.pos.x, e.pos.y - 14}, "+ vida", ink::Good, .9f, 10}); break;
            case EventType::Revive: sfx_.Play(Snd::Combo, .6f * ear, 1.3f, pan); if (near) { flashes_.push_back({e.pos, 50, .5f, .5f, {255, 240, 180, 255}, true}); Burst(e.pos, 30, {255, 240, 180, 255}, 160, .9f, -60, 2.5f, true); } if (e.a == me) Say("¡Segundo aliento!", "Volviste de la muerte", {255, 240, 180, 255}); break;
            case EventType::Respawn:
                if (giant) { sfx_.Play(Snd::Roar, 1, .45f); shake_ = std::max(shake_, 8.0f); anim_[e.a].hands[0] = anim_[e.a].hands[1] = actor.Heart(); break; }
                if (IsBoss(actor.kind) && m.time > 8 && IsChaos(m.config.mode)) { Say("Llegó " + actor.name, Creature(actor.kind).hint, RarityColor(Creature(actor.kind).reward), 2.4f); sfx_.Play(Snd::Roar, .5f, .8f); sfx_.Speak("aparece", 1); sfx_.Speak("jefe_" + std::to_string(actor.kind), 1); }
                if (near) { flashes_.push_back({e.pos, 40, .4f, .4f, TeamColor(actor), true}); Burst(e.pos, 20, TeamColor(actor), 130, .7f, -80, 2, true); } if (e.a == me) sfx_.Play(Snd::Pad, .5f); break;
            case EventType::Reload: if (e.a == me) sfx_.Play(Snd::Reload, .45f); break;
            case EventType::ZonePhase:
                if (e.b) { Say("Un minuto de calma", "La zona se queda quieta. Busca cofres y prepárate", {150, 220, 255, 255}, 3); sfx_.Play(Snd::Applause, .3f); sfx_.Speak("descanso", 1); break; }
                Say(e.a >= 5 ? "¡Círculo final!" : e.a >= 2 ? "¡La zona se mueve!" : "¡La zona se cierra!", e.a >= 5 ? "Ya nadie puede regresar" : e.a >= 4 ? "Corre al círculo" : "Corre al círculo. Cayó un cofre dorado adentro", {204, 130, 255, 255}, 3); sfx_.Play(Snd::Zone, .7f); sfx_.Speak(e.a >= 5 ? "circulo_final" : "zona", 1); break;
            case EventType::Body: {
                Anim& a = anim_[e.a]; const Vector2 feet{e.pos.x, e.pos.y + 8};
                const float v = (e.a == me ? .5f : .3f) * ear;
                if (e.b & (BE_Jump | BE_WallJump)) { sfx_.Play(Snd::Jump, v, vary, pan); a.squash = -1; if (near) Burst(feet, 4, {220, 210, 200, 255}, 50, .3f, 40); }
                if (e.b & BE_AirJump) { sfx_.Play(Snd::AirJump, v, vary, pan); a.squash = -1; if (near) Burst(feet, 9, {190, 230, 255, 255}, 80, .35f, 60, 2, true); }
                if (e.b & BE_Dash) { sfx_.Play(Snd::Dash, v, vary, pan); if (near) Burst(e.pos, 10, TeamColor(actor), 110, .3f, 0); }
                if (e.b & BE_Land) { sfx_.Play(Snd::Land, v * .7f, vary, pan); a.squash = 1; if (near) Burst(feet, 5, {214, 200, 184, 255}, 60, .3f, 30); }
                if (e.b & BE_Pad) { sfx_.Play(Snd::Pad, v + .1f, vary, pan); a.squash = -1.6f; if (near) Burst(feet, 14, {255, 220, 110, 255}, 130, .4f, 0, 2, true); }
                if (e.b & BE_Lava) { sfx_.Play(Snd::Splash, v + .15f, vary, pan); if (near) Burst(feet, 16, art_.Theme(m.theme).lavaA, 150, .5f, 300, 2.6f, true); }
                break;
            }
            default: break;
        }
    }
}

void View::Update(const Match& m, int me, Vector2 mouse, float dt) {
    time_ += dt; anchor_ = m.fighters.data(); anchorMe_ = me;
    if (m.intro > 0 || introN_ == 1) HearIntro(m, me, dt);
    int focus = me;
    if (me < 0 || !m.fighters[me].active || (!m.fighters[me].alive && m.fighters[me].respawn <= 0)) {
        if (watching < 0 || !m.fighters[watching].active || !m.fighters[watching].alive) { watching = -1; for (int i = 0; i < kContestants && watching < 0; ++i) if (m.fighters[i].active && m.fighters[i].alive) watching = i; }
        if (watching >= 0) focus = watching;
    } else watching = -1;
    if (star >= 0) focus = star;
    if (focus >= 0) {
        Vector2 want = m.fighters[focus].Center(); want.x -= lean;
        if (star >= 0) want.y -= vh_ * .31f;  // the logo goes above
        if (focus == me && star < 0 && m.fighters[me].alive) want = Vector2Add(want, {(mouse.x / kViewW - .5f) * vw_ * .24f, (mouse.y / kViewH - .5f) * vh_ * .24f});
        const Fighter& eyes = m.fighters[focus];
        // The picture opens a little when an event boss is close, so it fits.
        const bool huge = std::any_of(m.fighters.begin() + kContestants, m.fighters.end(), [&](const Fighter& g) { return g.active && g.alive && IsGiant(g.kind) && Vector2Distance(g.Center(), eyes.Center()) < 520; });
        const float see = star >= 0 ? .62f : std::clamp((eyes.kind ? 1 : eyes.stats.view) * (eyes.view > 0 ? 1.4f : 1.0f) * (huge ? 1.22f : 1.0f), .8f, 1.65f);
        zoom_ += (see - zoom_) * (1 - std::exp(-3 * dt * hurry)); if (std::fabs(see - zoom_) < .004f) zoom_ = see;
        vw_ = std::min(kMaxViewW, 2 * static_cast<int>(std::lround(kBaseViewW * zoom_ * .5f))); vh_ = std::min(kMaxViewH, 2 * static_cast<int>(std::lround(vw_ * 9 / 32.0f)));
        const float far = Vector2Distance(want, camera_);
        camera_ = far > 900 ? want : Vector2Lerp(camera_, want, 1 - std::exp(-(far > 200 ? 5.0f : 10.0f) * dt * hurry));
    }
    const float w = world::MapWidth(m.map) * 16.0f, h = world::MapHeight(m.map) * 16.0f;
    camera_.x = std::clamp(camera_.x, vw_ * .5f - lean, std::max(vw_ * .5f, w - vw_ * .5f));
    camera_.y = std::clamp(camera_.y, vh_ * .5f, std::max(vh_ * .5f, h - vh_ * .5f));
    BakeAround(m);
    lootedT_ = std::max(0.0f, lootedT_ - dt);
    for (auto& g : gained_) g.life -= dt;
    gained_.erase(std::remove_if(gained_.begin(), gained_.end(), [](const Gained& g) { return g.life <= 0; }), gained_.end());
    shake_ = std::max(0.0f, shake_ - dt * (6 + shake_ * 5)); hurtFlash_ = std::max(0.0f, hurtFlash_ - dt * 2.2f);

    for (int i = 0; i < kMaxFighters; ++i) {
        const Fighter& f = m.fighters[i]; Anim& a = anim_[i];
        if (!f.active || !f.alive) { a.last = f.Center(); continue; }
        if (f.hidden) { a.last = f.Center(); continue; }
        if (IsGiant(f.kind)) { MoveGiant(m, i, dt); continue; }
        if (f.kind >= K_Brute && f.body.onGround && std::fabs(f.body.vel.x) > 14 && std::fmod(time_ + i, .5f) < dt) { float pan = .5f; const float ear = Hear(f.Center(), pan); shake_ = std::max(shake_, 1.2f * ear); sfx_.Play(Snd::Land, .5f * ear, .5f, pan); }
        const float moved = f.Center().x - a.last.x;
        if (std::fabs(moved) < 40) {
            const int stride = static_cast<int>(a.run / 28); a.run += std::fabs(moved);
            float pan = .5f; const float ear = Hear(f.Center(), pan);
            const bool soft = m.theme == Theme::Ice || m.theme == Theme::Jungle || m.theme == Theme::Sky || m.theme == Theme::Desert || m.theme == Theme::Candy || (static_cast<int>(m.theme) > 10 && static_cast<int>(m.theme) % 2);
            if (f.body.onGround && f.body.dashTime <= 0 && static_cast<int>(a.run / 28) != stride) sfx_.Play(soft ? Snd::StepSoft : Snd::Step, (i == me ? .3f : .16f) * ear, .9f + rng_.Unit() * .25f, pan);
        }
        a.idle += dt; a.squash *= std::exp(-11 * dt); a.shield = std::max(0.0f, a.shield - dt); a.last = f.Center();
        // Standing still means still: whole pixels, and no shaking between two of them.
        const Vector2 here{f.Center().x, f.body.pos.y + kBodySize.y};
        if (!f.body.onGround || std::fabs(f.body.vel.x) > 6 || std::fabs(here.x - a.rest.x) > 1.2f || std::fabs(here.y - a.rest.y) > 1.2f) a.rest = {std::floor(here.x), std::floor(here.y + .01f)};
        if (!Visible(f.Center())) continue;
        if (f.outfit.trail) LeaveTrail(f, a, dt);
        a.ghost -= dt;
        if (f.body.dashTime > 0 && a.ghost <= 0) { a.ghost = .025f; particles_.push_back({{f.Center().x, f.Center().y}, {}, TeamColor(f), .18f, .18f, -1.0f - i, 0, false}); }
        const Vector2 at{f.Center().x + rng_.Signed() * 6, f.Center().y + rng_.Signed() * 8};
        if (f.burn > 0 && rng_.Chance(.5f)) particles_.push_back({at, {0, -40}, rng_.Chance(.5f) ? kElement[1] : ink::Gold, .4f, .4f, 3, -60, true});
        if (f.poison > 0 && rng_.Chance(.25f)) particles_.push_back({at, {0, -24}, kElement[4], .6f, .6f, 2.4f, -20, false});
        if (f.adrenaline > 0 && rng_.Chance(.4f)) particles_.push_back({at, {0, -50}, {255, 90, 120, 255}, .35f, .35f, 2, 0, true});
        if (f.stats.dashFire && f.body.dashTime > 0) Burst(f.Center(), 3, kElement[1], 40, .4f, -40, 3, true);
        if (f.rage > 0 && rng_.Chance(.5f)) particles_.push_back({at, {rng_.Signed() * 20, -60}, {255, 70, 50, 255}, .4f, .4f, 3, -40, true});
        if (f.view > 0 && rng_.Chance(.1f)) particles_.push_back({at, {0, -30}, {130, 220, 255, 255}, .5f, .5f, 2, 0, true});
    }
    streakT_ = std::max(0.0f, streakT_ - dt); hitT_ = std::max(0.0f, hitT_ - dt); killT_ = std::max(0.0f, killT_ - dt); countT_ = std::max(0.0f, countT_ - dt);
    for (Skull& s : skulls_) s.life -= dt;
    skulls_.erase(std::remove_if(skulls_.begin(), skulls_.end(), [](const Skull& s) { return s.life <= 0; }), skulls_.end());
    if (me >= 0 && !m.over) {
        const Fighter& f = m.fighters[me];
        const int weapon = f.WeaponId();
        if (f.alive && held_ >= 0 && weapon != held_) sfx_.Play(Snd::Swap, .4f);
        held_ = weapon;
        const bool low = f.alive && f.hp < f.stats.maxHp * .3f;
        if (low && (heartT_ -= dt) <= 0) { sfx_.Play(Snd::Heart, .7f); heartT_ = .45f + 1.4f * f.hp / f.stats.maxHp; }
        if (!low) heartT_ = 0;
        const int left = m.zone.shrinking ? 0 : static_cast<int>(std::ceil(m.zone.timer));  // countdown before the zone moves
        if (left != tick_ && left >= 1 && left <= 3) sfx_.Play(Snd::Tick, .45f, left == 1 ? 1.5f : 1);
        tick_ = left;
        if (!IsChaos(m.config.mode)) tick_ = -1;
        if (!duel_ && IsChaos(m.config.mode) && m.InPlay() == 2 && f.alive) { duel_ = true; Say("¡DUELO FINAL!", "Solo quedan dos", {255, 120, 90, 255}, 3); sfx_.Play(Snd::Last, .7f); sfx_.Play(Snd::Cheer, .7f); sfx_.Speak("duelo", 3); }
        if ((crowdT_ -= dt) <= 0) { crowdT_ = 9 + 10 * rng_.Unit(); sfx_.Play(rng_.Chance(.5f) ? Snd::Applause : Snd::Cheer, .16f, .9f + .2f * rng_.Unit()); }  // somebody is always watching
    }
    for (const Shot& s : m.shots) if ((s.blast > 0 || s.element == Element::Fire) && !s.stuck && Visible(s.pos) && rng_.Chance(.45f))
        particles_.push_back({s.pos, {rng_.Signed() * 12, rng_.Signed() * 12}, s.element == Element::Fire ? kElement[1] : Color{190, 180, 190, 255}, .3f, .3f, 2.4f, -30, s.element == Element::Fire});
    for (auto& p : particles_) { p.life -= dt; p.vel.y += p.gravity * dt; p.vel = Vector2Scale(p.vel, std::exp(-2.2f * dt)); p.pos = Vector2Add(p.pos, Vector2Scale(p.vel, dt)); }
    for (auto& f : floating_) { f.life -= dt; f.pos.y -= 26 * dt; }
    for (auto& f : flashes_) f.life -= dt;
    for (auto& b : bolts_) b.life -= dt;
    for (auto& f : feed_) f.life -= dt;
    for (auto& b : beams_) b.life -= dt;
    beams_.erase(std::remove_if(beams_.begin(), beams_.end(), [](const Beam& b) { return b.life <= 0; }), beams_.end());
    for (auto& w : warnings_) w.time -= dt;
    warnings_.erase(std::remove_if(warnings_.begin(), warnings_.end(), [&](const Warning& w) { return w.time <= 0 || !m.fighters[w.slot].alive; }), warnings_.end());
    MoveMapEvent(m, dt);
    for (auto& s : strikes_) s.life -= dt;
    strikes_.erase(std::remove_if(strikes_.begin(), strikes_.end(), [](const Strike& s) { return s.life <= 0; }), strikes_.end());
    sky_ = std::max(0.0f, sky_ - dt * 3.2f);
    for (auto& r : rocks_) if (r.look != 1 && r.look != 0) {
        if ((r.time -= dt) > 0 || r.look == 255) continue;
        float pan = .5f; const float ear = Hear(r.at, pan); const bool close = Visible(r.at, 60);
        if (r.look == 2) { strikes_.push_back({r.at, .5f, .5f, rng_.Range(0, 9999), 2}); sfx_.Play(Snd::Crumble, .4f * ear, 1.5f, pan); if (close) Burst(r.at, 8, art_.Theme(m.theme).dust, 120, .4f, 400, 2.6f); }
        else if (r.look == 3) { strikes_.push_back({r.at, .9f, .9f, rng_.Range(0, 9999), 3}); sfx_.Play(Snd::Splash, .7f * ear, .6f, pan); if (close) Burst(r.at, 14, {150, 70, 170, 255}, 150, .6f, 300, 3); }
        else if (r.look == 4) { strikes_.push_back({r.at, .7f, .7f, rng_.Range(0, 9999), 4}); sfx_.Play(Snd::Splash, .6f * ear, 1.1f, pan); if (close) Burst(r.at, 16, {220, 244, 255, 255}, 200, .7f, 200, 3); }
        else if (r.look == 5) shake_ = std::max(shake_, 3 * ear);
        else if (r.look == 7) { strikes_.push_back({r.at, .9f, .9f, rng_.Range(0, 9999), 7}); sfx_.Play(Snd::Hit, .7f * ear, .6f, pan); if (close) Burst(r.at, 12, {110, 200, 80, 255}, 140, .6f, 300, 3); }
        else if (r.look == 8) { strikes_.push_back({r.at, .8f, .8f, rng_.Range(0, 9999), 8}); sfx_.Play(Snd::Blast, .5f * ear, 1.2f, pan); if (close) { Burst(r.at, 20, {255, 140, 40, 255}, 240, .8f, 300, 3, true); shake_ = std::max(shake_, 2 * ear); } }
        else if (r.look == 9) { strikes_.push_back({r.at, 1.5f, 1.5f, rng_.Range(0, 9999), 9}); sfx_.Play(Snd::Roar, .9f * ear, .7f, pan); sfx_.Play(Snd::Crumble, .7f * ear, .6f, pan); shake_ = std::max(shake_, 8 * ear); if (close) Burst(r.at, 40, {238, 200, 130, 255}, 260, .9f, 320, 4); }
        else if (r.look == 10) { sfx_.Play(Snd::Ooh, .25f * ear, .5f, pan); if (close) Burst(r.at, 14, {246, 242, 232, 255}, 180, .7f, 300, 4); }
    } else if (r.look == 1) {
        if ((r.time -= dt) > 0) continue;
        float pan = .5f; const float ear = Hear(r.at, pan);
        strikes_.push_back({r.at, .34f, .34f, rng_.Range(0, 9999), 1}); sky_ = std::max(sky_, .25f + .75f * ear); shake_ = std::max(shake_, 5 * ear);
        sfx_.Play(Snd::Zap, .8f * ear, .5f, pan); sfx_.Play(Snd::Blast, .5f * ear, 1.5f, pan);
        if (Visible(r.at, 60)) Burst(r.at, 26, {180, 210, 255, 255}, 240, .5f, 200, 3, true);
    } else { r.time -= dt; if (Visible(r.at, 200) && rng_.Chance(.7f)) { const float t = r.time / r.max; particles_.push_back({{r.at.x + t * 120 + rng_.Signed() * 4, r.at.y - t * 330}, {20, -30}, rng_.Chance(.5f) ? kElement[1] : ink::Gold, .4f, .4f, 4, -40, true}); } }
    rocks_.erase(std::remove_if(rocks_.begin(), rocks_.end(), [](const Rock& r) { return r.time <= 0; }), rocks_.end());
    if (m.hazard.Active() && !m.over) {
        if (m.hazard.kind == HazardKind::Quake || m.hazard.kind == HazardKind::Tsunami) shake_ = std::max(shake_, m.hazard.kind == HazardKind::Quake ? 2.4f : 1.2f);
        if (m.hazard.kind == HazardKind::Tornado) shake_ = std::max(shake_, 2.6f * std::clamp(1.3f - std::fabs(m.TornadoAt().x - camera_.x) / 320, 0.0f, 1.0f));
        if (m.hazard.kind == HazardKind::BlackHole) shake_ = std::max(shake_, 1.8f * std::clamp(1.2f - Vector2Distance(m.hazard.at, camera_) / 460, 0.0f, 1.0f));
        if ((m.hazard.kind == HazardKind::Tornado || m.hazard.kind == HazardKind::Blizzard) && rng_.Chance(dt * 1.6f)) sfx_.Play(Snd::Wave, .22f, .7f + .3f * rng_.Unit());
        if (m.hazard.kind == HazardKind::Turbo) for (int i = 0; i < kMaxFighters; ++i) { const Fighter& f = m.fighters[i]; if (f.active && f.alive && !f.hidden && std::fabs(f.body.vel.x) > 90 && particles_.size() < 700 && Visible(f.Center())) particles_.push_back({{f.Center().x, f.Center().y + rng_.Signed() * 9}, {-f.body.vel.x * .3f, 0}, {255, 206, 90, 255}, .25f, .25f, 2, 0, true}); }
        if (m.hazard.kind == HazardKind::Quake && rng_.Chance(.06f)) sfx_.Play(Snd::Crumble, .4f, .6f);
        if ((m.hazard.kind == HazardKind::LowGravity || m.hazard.kind == HazardKind::ZeroGravity) && particles_.size() < 700) for (int k = 0; k < 2; ++k) particles_.push_back({{camera_.x + rng_.Signed() * 250, camera_.y + 140 * rng_.Signed()}, {0, -26}, {190, 170, 255, 255}, 1.6f, 1.6f, 2, -14, true});
    }
    auto dead = [](const auto& x) { return x.life <= 0; };
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(), dead), particles_.end());
    floating_.erase(std::remove_if(floating_.begin(), floating_.end(), dead), floating_.end());
    flashes_.erase(std::remove_if(flashes_.begin(), flashes_.end(), dead), flashes_.end());
    bolts_.erase(std::remove_if(bolts_.begin(), bolts_.end(), dead), bolts_.end());
    feed_.erase(std::remove_if(feed_.begin(), feed_.end(), dead), feed_.end());
    if (!banners_.empty() && (banners_.front().life -= dt * (banners_.size() > 1 ? 1.8f : 1.0f)) <= 0) banners_.pop_front();
    const size_t offers = me >= 0 ? m.fighters[me].offers.size() : 0;
    offerT_ = offers ? std::min(1.0f, offerT_ + dt * 5) : 0;
}

void View::DrawBackdrop(Theme theme, Vector2 scroll, float time, float w, float h) {
    const ThemeArt& art = art_.Theme(theme);
    DrawRectangleGradientV(0, 0, static_cast<int>(w), static_cast<int>(h), art.skyTop, art.skyBottom);
    constexpr float speed[3] = {.04f, .12f, .26f};
    for (int l = 0; l < 3; ++l) {
        const float x = Snap(scroll.x * speed[l] + (theme == Theme::Neon || l ? 0 : time * 1.2f)), y = std::floor(std::clamp(scroll.y * speed[l] * .5f, -60.0f, 60.0f));
        const float s = std::max(1.0f, h / 270), cut = std::max(0.0f, 270 - h);  // never smaller than it was painted
        const bool thumb = h < 200;
        if (thumb) DrawTexturePro(art.layers[l], Art2(x, 0, w / (h / 270), 270), {0, 0, w, h}, {}, 0, WHITE);
        else DrawTexturePro(art.layers[l], Art2(x, std::floor(cut * .6f), w / s, 270 - std::floor(cut * .6f)), {0, y > 0 ? 0 : -y, w, (270 - std::floor(cut * .6f)) * s}, {}, 0, WHITE);
        if (y < 0 && l == 2 && !thumb) DrawTexturePro(art.layers[l], Art2(x, 0, w / s, 1), {0, 0, w, -y}, {}, 0, WHITE);
    }
}

void View::DrawShot(const Match& m, const Shot& s) {
    const WeaponDef& w = Weapon(s.weapon);
    const float r = std::max(1.5f, s.radius), speed = Vector2Length(s.vel);
    const Vector2 d = speed > 1 ? Vector2Scale(s.vel, 1 / speed) : Vector2{1, 0};
    Color c = s.element != Element::None ? kElement[static_cast<int>(s.element)] : s.drone ? ink::Sky : Mix(w.main, {255, 240, 190, 255}, .45f);
    if (w.art == 18 && (w.flags & WF_Split)) c = ColorFromHSV(std::fmod(s.age * 500 + s.id * 40, 360.0f), .6f, 1);
    if (s.crit) c = Mix(c, {255, 90, 90, 255}, .5f);
    const float turn = std::atan2(d.y, d.x) * RAD2DEG;
    if (s.weapon >= kWeaponCount && DrawOddShot(s, r, d, time_)) return;
    if (w.flags & WF_Hook) {
        if (s.owner >= 0) DrawLineEx(m.fighters[s.owner].Center(), s.pos, 1.5f, {150, 120, 90, 255});
        DrawPoly(s.pos, 3, 5, turn, {24, 20, 34, 255}); DrawPoly(s.pos, 3, 4, turn, w.main);
    } else if (w.cls == WeaponClass::Thrown) {  // the weapon itself, turning in the air
        const float a = w.gravity > 0 || w.art == 13 ? time_ * 900 : turn;
        art_.DrawWeapon(s.weapon, {s.pos.x - std::cos(a * DEG2RAD) * 5, s.pos.y - std::sin(a * DEG2RAD) * 5}, a * DEG2RAD, .8f);
    } else if (w.cls == WeaponClass::Grenade) {
        DrawCircleV(s.pos, r + 2, {24, 20, 34, 255}); DrawCircleV(s.pos, r + 1, w.main); DrawRectanglePro({s.pos.x, s.pos.y, 4, 3}, {2, r + 4}, time_ * 500, w.accent); Pixel({s.pos.x - 1, s.pos.y - 1}, 1.5f, WHITE);
        if (std::fmod(time_, .24f) < .12f) DrawCircleV(s.pos, 1.5f, {255, 90, 60, 255});
    } else if (w.cls == WeaponClass::Energy) {  // a bar of light
        const float len = std::clamp(speed * .035f, r * 1.4f, 24.0f);
        if (speed < 260) { DrawCircleV(s.pos, r + 1.5f + std::sin(time_ * 20) * .8f, Dim(c, .5f)); DrawCircleV(s.pos, r, Mix(c, WHITE, .35f)); DrawCircleV(s.pos, r * .5f, WHITE); }
        else { DrawLineEx(Vector2Subtract(s.pos, Vector2Scale(d, len)), s.pos, r * 2 + 1, Dim(c, .55f)); DrawLineEx(Vector2Subtract(s.pos, Vector2Scale(d, len)), s.pos, r * 1.2f, Mix(c, WHITE, .7f)); }
    } else if (w.flags & WF_Pull) {
        const float R = r + 5 + std::sin(time_ * 14) * 1.5f;
        DrawCircleV(s.pos, R + 2, Dim({150, 90, 240, 255}, .6f)); DrawCircleV(s.pos, R, {16, 8, 30, 255});
        for (int i = 0; i < 6; ++i) { const float a = time_ * 9 + i * PI / 3; Pixel({s.pos.x + std::cos(a) * (R + 4), s.pos.y + std::sin(a) * (R + 4) * .6f}, 2, {210, 160, 255, 255}); }
    } else if (w.art == 13) {  // spinning blade or boomerang
        const bool saw = w.cls == WeaponClass::Heavy;
        if (saw) { DrawPoly(s.pos, 8, r + 3, time_ * 1100, {40, 34, 54, 255}); DrawPoly(s.pos, 8, r + 2, time_ * 1100, w.main); DrawCircleV(s.pos, r * .4f, w.accent); }
        else { const float a = time_ * 1000; DrawRectanglePro({s.pos.x, s.pos.y, 12, 4}, {2, 2}, a, w.main); DrawRectanglePro({s.pos.x, s.pos.y, 12, 4}, {2, 2}, a + 100, w.accent); }
    } else if (w.art == 16) {  // flame grows and fades
        const float t = std::clamp(s.age / .42f, 0.0f, 1.0f);
        DrawCircleV(s.pos, 2 + t * 6 + r * .3f, Dim(Mix({255, 240, 150, 255}, {226, 60, 34, 255}, t), .95f - t * .6f));
    } else if (s.flags & WF_Mine) {
        DrawCircleV(s.pos, r + 1.5f, {28, 22, 38, 255}); DrawCircleV(s.pos, r + .5f, w.main); Pixel(s.pos, 2, std::fmod(time_, .4f) < .2f ? Color{255, 240, 120, 255} : Color{150, 30, 40, 255});
    } else if (w.blast > 0 && !s.fragment) {  // rockets and grenades
        if (w.gravity > 0) { DrawCircleV(s.pos, r + 1, {28, 22, 38, 255}); DrawCircleV(s.pos, r, w.main); Pixel({s.pos.x - 1, s.pos.y - 1}, 1.5f, WHITE); }
        else { const float a = std::atan2(d.y, d.x) * RAD2DEG; DrawRectanglePro({s.pos.x, s.pos.y, 11, r * 2}, {5, r}, a, {28, 22, 38, 255}); DrawRectanglePro({s.pos.x, s.pos.y, 9, r * 2 - 2}, {4, r - 1}, a, w.main); DrawRectanglePro({s.pos.x, s.pos.y, 3, r * 2 - 2}, {-2, r - 1}, a, w.accent); }
    } else if (w.gravity > 0 && w.cls == WeaponClass::Heavy) {
        DrawCircleV(s.pos, r + 1, {24, 20, 34, 255}); DrawCircleV(s.pos, r, w.main); Pixel({s.pos.x - r * .3f, s.pos.y - r * .3f}, 2, Shade(w.main, .6f));
    } else {
        const float tail = std::min({speed * .032f, 26.0f, s.age * speed});
        DrawLineEx(Vector2Subtract(s.pos, Vector2Scale(d, tail)), s.pos, r * 1.5f, Dim(c, .4f));
        DrawLineEx(Vector2Subtract(s.pos, Vector2Scale(d, tail * .5f)), s.pos, r * 1.7f, c);
        DrawCircleV(s.pos, r, Mix(c, WHITE, .65f));
    }
    if (s.crit) for (int k = 0; k < 4; ++k) { const float a = time_ * 8 + k * PI / 2; DrawLineEx(s.pos, {s.pos.x + std::cos(a) * (r + 3), s.pos.y + std::sin(a) * (r + 3)}, 1, {255, 230, 120, 255}); }
}

// Little figures of 5x5 for the trails.
void View::DrawShape(const Particle& p) {
    static constexpr const char* shapes[] = {
        "", ".1.1.1111111111.111...1..", "..1....1..11111.111..1.1.", ".111.1...11...11...1.111.", "..11..1111.111.111...1...", "..111..1.1..1.1.11.1111..",
        ".111.1121112111112111.1..", "11.....11...111..11...1..", ".111.1.1.1111111.1.1.111.",
        "11.11112111121111211.1.1.", "...11..121.121.121..11...", "1.1.1.121.12121.121.1.1.1", "..1...111.1111111111.121."};  // butterfly, feather, snowflake and flame
    const char* rows = shapes[p.shape];
    const float t = p.life / p.max; const Vector2 o{std::floor(p.pos.x - 2), std::floor(p.pos.y - 2)};
    for (int k = 0; k < 25; ++k) if (rows[k] != '.') DrawRectangleRec({o.x + k % 5, o.y + k / 5, 1, 1}, Dim(rows[k] == '2' ? Shade(p.color, .5f) : p.color, t * 2));
}

void View::SampleTrail(int trail, Vector2 at, float time, float scale, Color team) {
    if (trail <= 0 || trail >= kTrailCount) return;
    struct Sample { uint8_t shape; Color a, b; };
    static constexpr Sample table[kTrailCount] = {{}, {0, {255, 226, 120, 255}, {255, 250, 200, 255}}, {0, {255, 190, 70, 255}, {236, 70, 50, 255}}, {0, {190, 240, 255, 255}, WHITE}, {0, {}, {}}, {3, {170, 226, 255, 255}, {220, 244, 255, 255}},
        {1, {255, 90, 130, 255}, {255, 150, 180, 255}}, {2, {255, 230, 110, 255}, {255, 255, 220, 255}}, {4, {110, 190, 80, 255}, {210, 110, 50, 255}}, {5, {120, 220, 255, 255}, {255, 150, 230, 255}}, {0, {150, 146, 166, 200}, {120, 116, 140, 200}},
        {0, {150, 220, 255, 255}, WHITE}, {0, {255, 100, 140, 255}, {110, 220, 255, 255}}, {7, {255, 180, 210, 255}, {255, 220, 235, 255}}, {6, {255, 206, 70, 255}, {255, 230, 130, 255}}, {0, {}, {}}, {0, {90, 60, 150, 255}, {60, 40, 110, 255}},
        {2, {190, 130, 255, 255}, {110, 190, 255, 255}}, {0, {70, 255, 220, 255}, {255, 70, 220, 255}}, {0, {255, 120, 30, 255}, {150, 30, 20, 255}}, {9, {255, 160, 60, 255}, {110, 190, 255, 255}}, {2, {}, {}},
        {0, {60, 50, 130, 255}, {110, 80, 210, 255}}, {11, {220, 244, 255, 255}, WHITE}, {3, {150, 255, 120, 255}, {90, 220, 90, 255}}, {12, {255, 90, 40, 255}, {255, 200, 70, 255}}, {10, {255, 250, 226, 255}, {255, 220, 130, 255}}};
    const Sample& s = table[trail];
    for (int k = 0; k < 9; ++k) {
        const float u = std::fmod(k / 9.0f + time * 1.1f, 1.0f), x = at.x - u * 17 * scale;
        if (trail == 4) { for (int c = 0; c < 6; ++c) DrawRectangleRec({x, at.y - (13 - c * 2) * scale, scale * 2, scale * 1.4f}, Dim(ColorFromHSV(c * 52.0f, .75f, 1), 1 - u)); continue; }
        const float y = at.y - (3 + std::fmod(k * 5.7f, 10.0f)) * scale + std::sin(time * 3 + k) * 2; const Color c = trail == 15 ? team : trail == 12 || trail == 21 ? ColorFromHSV(k * 47.0f, .75f, 1) : k % 2 ? s.a : s.b;
        if (s.shape) DrawShape({{x, y}, {}, c, (1 - u) * .8f, 1, 2, 0, false, s.shape});
        else { const float size = (trail == 10 || trail == 16 || trail == 19 || trail == 22 ? 3.4f : trail == 15 ? 2.6f : 1.6f) * scale * (1 - u * .5f); DrawRectangleRec({std::floor(x), std::floor(y), size, size}, Dim(c, 1 - u)); }
    }
}

// What the clothes leave behind while running.
void View::LeaveTrail(const Fighter& f, Anim& a, float dt) {
    const float speed = Vector2Length(f.body.vel);
    if (speed < 45 || particles_.size() > 640) return;
    static constexpr float every[kTrailCount] = {1, .035f, .03f, .045f, .018f, .08f, .1f, .09f, .1f, .12f, .05f, .09f, .05f, .08f, .11f, .05f, .07f,
        .05f, .02f, .05f, .13f, .2f, .045f, .07f, .06f, .035f, .07f};
    if ((a.trail -= dt) > 0) return;
    a.trail = every[f.outfit.trail];
    const Vector2 back = Vector2Scale(f.body.vel, -.1f), at{f.Center().x - f.body.vel.x * .02f + rng_.Signed() * 3, f.Center().y + rng_.Signed() * 6};
    auto add = [&](Color c, float life, float size, float gravity, bool glow, uint8_t shape = 0, Vector2 v = {}) { particles_.push_back({at, Vector2Add(back, v), c, life, life, size, gravity, glow, shape}); };
    const Vector2 loose{rng_.Signed() * 24, rng_.Signed() * 24};
    auto pick = [&](std::initializer_list<Color> list) { return list.begin()[rng_.Range(0, static_cast<int>(list.size()) - 1)]; };
    switch (f.outfit.trail) {
        case 1: add({255, 226, 120, 255}, .4f, 2, 160, true, 0, loose); break;
        case 2: add(pick({{255, 210, 90, 255}, {255, 140, 50, 255}, {236, 70, 50, 255}}), .45f, 3.6f, -120, true, 0, loose); break;
        case 3: add(pick({{190, 240, 255, 255}, {255, 255, 255, 255}}), .7f, 2.4f, 40, true, 0, loose); break;
        case 4: for (int k = 0; k < 6; ++k) particles_.push_back({{f.Center().x, f.Center().y - 5 + k * 2.0f}, {}, ColorFromHSV(k * 52.0f, .75f, 1), .5f, .5f, 2.4f, 0, false}); break;
        case 5: add({170, 226, 255, 255}, .9f, 2, -60, false, 3, loose); break;
        case 6: add(pick({{255, 90, 130, 255}, {255, 150, 180, 255}}), .8f, 2, -40, false, 1, loose); break;
        case 7: add(pick({{255, 230, 110, 255}, {255, 255, 220, 255}}), .7f, 2, 20, false, 2, loose); break;
        case 8: add(pick({{110, 190, 80, 255}, {200, 170, 60, 255}, {210, 110, 50, 255}}), .9f, 2, 60, false, 4, loose); break;
        case 9: add(ColorFromHSV(rng_.Unit() * 360, .5f, 1), .9f, 2, -50, false, 5, loose); break;
        case 10: add({150, 146, 166, 200}, .8f, 5, -50, false, 0, loose); break;
        case 11: { const Vector2 q{at.x + rng_.Signed() * 14, at.y + rng_.Signed() * 14}; bolts_.push_back({at, q, .12f}); break; }
        case 12: add(ColorFromHSV(rng_.Unit() * 360, .75f, 1), .8f, 2.4f, 140, false, 0, {rng_.Signed() * 60, -50 * rng_.Unit()}); break;
        case 13: add(pick({{255, 180, 210, 255}, {255, 220, 235, 255}}), 1, 2, 30, false, 7, loose); break;
        case 14: add({255, 206, 70, 255}, .6f, 2, 260, false, 6, {rng_.Signed() * 30, -60}); break;
        case 15: add(TeamColor(f), .5f, 4, 0, false); break;
        case 17: add(pick({{190, 130, 255, 255}, {110, 190, 255, 255}, {255, 255, 255, 255}}), 1, 2, 0, true, rng_.Chance(.4f) ? 2 : 0, loose); break;
        case 18: for (int k = 0; k < 2; ++k) particles_.push_back({{f.Center().x, f.Center().y - 4 + k * 8.0f}, {}, k ? Color{255, 70, 220, 255} : Color{70, 255, 220, 255}, .55f, .55f, 2.6f, 0, true}); break;
        case 19: add(pick({{255, 200, 70, 255}, {255, 120, 30, 255}, {150, 30, 20, 255}}), .9f, 4, 240, false, 0, {rng_.Signed() * 20, -50 * rng_.Unit()}); break;
        case 20: add(ColorFromHSV(rng_.Unit() * 360, .6f, 1), 1.3f, 2, -30, false, 9, {rng_.Signed() * 34, rng_.Signed() * 30}); break;
        case 21: { const Color c = ColorFromHSV(rng_.Unit() * 360, .7f, 1); const Vector2 from{at.x + rng_.Signed() * 10, at.y - 6 + rng_.Signed() * 10}; for (int k = 0; k < 9; ++k) { const float w = k * .698f; particles_.push_back({from, {std::cos(w) * 52, std::sin(w) * 52}, c, .5f, .5f, 2, 60, true}); } break; }
        case 22: add(pick({{60, 50, 130, 255}, {110, 80, 210, 255}, {40, 34, 84, 255}}), 1, 5, 30, false, 0, {rng_.Signed() * 10, 0}); break;
        case 23: add(pick({{220, 244, 255, 255}, {255, 255, 255, 255}}), 1.2f, 2, 26, false, 11, loose); break;
        case 24: add(pick({{150, 255, 120, 255}, {90, 220, 90, 255}}), .9f, 2, -70, false, 3, loose); break;
        case kTrailCount - 2: for (int k = 0; k < 2; ++k) add(pick({{255, 210, 80, 255}, {255, 90, 40, 255}, {170, 20, 40, 255}}), .7f, 3.4f, -150, k == 0, k ? 12 : 0, loose); break;
        case kTrailCount - 1: add(pick({{255, 250, 226, 255}, {255, 224, 140, 255}}), 1.3f, 2, 14, false, 10, loose); add({255, 236, 170, 255}, .6f, 2, -20, true, 0, loose); break;
        default: particles_.push_back({f.Center(), {}, {90, 60, 150, 255}, .34f, .34f, -1.0f - static_cast<float>(&f - anchor_), 0, false}); break;
    }
}

void View::DrawFighter(const Match& m, int i, int me) {
    const Fighter& f = m.fighters[i]; const Anim& a = anim_[i]; const Body& b = f.body;
    const Vector2 c = f.Center(), feet = a.rest;
    const bool left = f.aim.x < c.x;
    int frame = PoseIdle + (std::fmod(a.idle + i * .37f, 3.4f) < .13f);  // only blinks
    if (f.hurt > .08f) frame = PoseHurt;
    else if (b.dashTime > 0) frame = PoseDash;
    else if (b.climbing) frame = PoseClimb + (static_cast<int>(std::fabs(c.y) / 7) & 1);
    else if (!b.onGround) frame = b.vel.y < 0 ? PoseJump : PoseFall;
    else if (std::fabs(b.vel.x) > 14) { int k = static_cast<int>(a.run / 7) % kRunFrames; if ((b.vel.x < 0) != left) k = kRunFrames - 1 - k; frame = PoseRun + k; }
    const float blink = f.invulnerable > 0 && std::fmod(time_, .16f) < .08f ? .45f : 1;
    const float ghost = f.stats.dashGhost && b.dashTime > 0 ? .4f : 1;
    // Squash and stretch by redrawing the sheet with a different aspect.
    const float sy = 1 - a.squash * .11f, sx = 1 + a.squash * .11f;
    const float size = static_cast<float>(kFrameSize), big = f.scale;
    if (IsGiant(f.kind)) { DrawGiant(m, i); return; }
    if (b.onGround) DrawEllipse(static_cast<int>(feet.x), static_cast<int>(feet.y), 7 * big, 1.6f * big, Dim(BLACK, .3f));
    if (HasTeams(m.config.mode) && !f.kind) {  // the side of each one, at a glance
        BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow({feet.x, feet.y - 9}, 19, Dim(TeamColor(f), .55f)); EndBlendMode();
        if (i != me && me >= 0 && f.team == m.fighters[me].team) { const float y = feet.y - 43 + std::sin(time_ * 4) * 1.5f; for (int k = 0; k < 4; ++k) DrawRectangleRec({feet.x - 4 + k, y + k, 8.0f - 2 * k, 1}, ink::Good); }
    }
    const Texture2D sheet = art_.Character(f.outfit, f.color);
    Color tint = f.frozen > 0 ? Color{150, 215, 255, 255} : f.poison > 0 ? Color{205, 255, 180, 255} : WHITE;
    for (const Warning& w : warnings_) if (w.slot == i && std::fmod(w.time, .16f) < .08f) tint = Mix(tint, {255, 70, 60, 255}, .7f);
    const bool heads = m.hazard.kind == HazardKind::BigHeads && m.hazard.Active();
    const float neck = heads ? static_cast<float>(NeckRow(frame)) : 0, topY = Snap(feet.y - (size - 1) * sy * big + .25f);
    DrawTexturePro(sheet, Art2(frame * size, neck, left ? -size : size, size - neck), {Snap(feet.x - size * sx * big * .5f + .25f), topY + neck * sy * big, size * sx * big, (size - neck) * sy * big}, {}, 0, Dim(tint, blink * ghost));
    if (heads) {  // the same head, more than twice as big, bobbing on its neck
        const float grow = 2.2f * std::min(1.0f, .45f + (m.hazard.total - m.hazard.left) * 2), wobble = std::sin(time_ * 7 + i) * 2 + std::clamp(b.vel.x * .03f, -5.0f, 5.0f);
        DrawTexturePro(sheet, Art2(frame * size, 0, left ? -size : size, neck), {Snap(feet.x + .25f), topY + (neck + 1) * sy * big, size * sx * big * grow, neck * sy * big * grow}, {size * sx * big * grow * .5f, neck * sy * big * grow}, wobble, Dim(f.hurt > .06f ? Color{255, 130, 130, 255} : tint, blink * ghost));
    }
    if (f.hurt > .06f && !heads) art_.DrawCharacter(f.outfit, f.color, frame, feet, left, Dim(WHITE, f.kind >= K_Brute ? .4f : .85f), big, true);
    if (f.frozen > 0) { DrawRectangleRec({feet.x - 8, feet.y - 6, 16, 6}, Dim({170, 230, 255, 255}, .75f)); DrawRectangleRec({feet.x - 8, feet.y - 6, 16, 1}, WHITE); Pixel({feet.x - 5, feet.y - 8}, 3, {200, 242, 255, 255}); Pixel({feet.x + 5, feet.y - 9}, 3, {200, 242, 255, 255}); }

    // Weapon in hand, with recoil.
    const float angle = std::atan2(f.aim.y - c.y - 1, f.aim.x - c.x);
    const float kick = f.muzzle > 0 ? 3.0f : 0;
    float spin = 0;
    if (f.reloadTime > 0 && f.reloadTotal > 0) spin = std::sin(std::clamp(1 - f.reloadTime / f.reloadTotal, 0.0f, 1.0f) * PI) * (left ? -.9f : .9f);
    const Vector2 grip = f.kind >= K_Brute ? f.Heart() : c;
    const Vector2 hand{Snap(grip.x + (left ? -2 : 2) * big - std::cos(angle) * kick), Snap(grip.y + 3 * big - std::sin(angle) * kick)};
    if (!f.shieldUp) {
        const float arm = 1 + (big - 1) * .6f;
        if (!f.kind || f.kind == K_Guard) art_.DrawArm(f.outfit, f.color, {feet.x + (left ? 3.0f : -3.0f), feet.y - 11 * sy}, {hand.x + std::cos(angle + spin), hand.y + std::sin(angle + spin)}, 1, Dim(tint, blink * ghost));
        art_.DrawWeapon(f.WeaponId(), hand, angle + spin, arm, Dim(WHITE, blink * ghost), f.outfit.skin);
        if (f.muzzle > .02f) { const float len = art_.WeaponLength(f.WeaponId()) * arm; const Vector2 tip{hand.x + std::cos(angle) * len, hand.y + std::sin(angle) * len}; DrawCircleV(tip, 4, {255, 214, 110, 255}); DrawCircleV(tip, 2, WHITE); }
    }
    if (f.shieldUp) {
        const float half = std::min(3.0f, .85f * f.stats.shieldSize) * RAD2DEG, deg = angle * RAD2DEG, power = f.shield / std::max(1.0f, f.stats.shieldMax);
        const Color sc = Mix({255, 110, 110, 255}, {120, 214, 255, 255}, power);
        const float wob = std::sin(time_ * 10) * .6f, R = 18 + 4 * std::min(2.4f, f.stats.shieldSize) + wob + a.shield * 14;
        DrawCircleSector(c, R, deg - half, deg + half, 28, Dim(sc, .2f));
        DrawRing(c, R - 1.5f, R + 1.5f, deg - half, deg + half, 28, Dim(sc, .95f));
        DrawRing(c, R - 3.5f, R - 2.5f, deg - half * .8f, deg + half * .8f, 24, Dim(WHITE, .35f + a.shield * 3));
        if (i == me) {  // one's own: how much it still holds, next to it
            const float left = std::clamp(power, 0.0f, 1.0f); const Vector2 up{feet.x - 14, feet.y - 34};
            DrawRectangleRec({up.x - 1, up.y - 1, 30, 5}, {14, 10, 26, 220}); DrawRectangleRec({up.x, up.y, std::ceil(28 * left), 3}, sc);
            OutlinedText(TextFormat("%d", static_cast<int>(std::ceil(f.shield))), feet.x, up.y - 11, 10, sc, Align::Center);
        }
        if (f.stats.shieldSpikes > 0) for (int k = -2; k <= 2; ++k) { const float t = (deg + k * half * .42f) * DEG2RAD; const Vector2 p{c.x + std::cos(t) * (R + 1), c.y + std::sin(t) * (R + 1)}; DrawLineEx(p, {p.x + std::cos(t) * 5, p.y + std::sin(t) * 5}, 2, WHITE); }
    }
    if (f.invulnerable > .5f && !f.kind && f.hurt <= 0) { DrawCircleV(c, 17, Dim({150, 220, 255, 255}, .18f)); DrawRing(c, 16, 17.5f, 0, 360, 30, Dim({200, 240, 255, 255}, .7f)); DrawCircleV({c.x - 6, c.y - 8}, 2, Dim(WHITE, .8f)); }
    if (f.kind && f.going == S_Guard) { DrawCircleV(f.Heart(), 18 * big, Dim({120, 214, 255, 255}, .16f)); DrawRing(f.Heart(), 18 * big, 18 * big + 2, 0, 360, 40, Dim({150, 226, 255, 255}, .9f)); }
    if (m.hazard.who == i && m.hazard.kind != HazardKind::None) {
        const Vector2 up{feet.x, feet.y - 42 + std::sin(time_ * 5) * 2};
        if (m.hazard.kind == HazardKind::HotPotato) {
            const float fast = std::max(.08f, m.hazard.left * .03f); const bool lit = std::fmod(time_, fast * 2) < fast;
            DrawCircleV(up, 7, {20, 16, 30, 255}); DrawCircleV(up, 5.5f, lit ? Color{255, 80, 60, 255} : Color{70, 66, 88, 255}); DrawRectangleRec({up.x - 1, up.y - 10, 3, 4}, {190, 150, 90, 255}); Pixel({up.x + 1, up.y - 11}, 3, lit ? Color{255, 230, 120, 255} : Color{255, 150, 60, 255});
        } else if (m.hazard.kind == HazardKind::Bounty) {
            DrawRectangleRec({up.x - 6, up.y, 13, 4}, {200, 140, 30, 255}); for (int k = 0; k < 3; ++k) DrawTriangle({up.x - 6 + k * 4.5f, up.y}, {up.x - 1.5f + k * 4.5f, up.y}, {up.x - 3.7f + k * 4.5f, up.y - 7}, ink::Gold); DrawRectangleRec({up.x - 6, up.y - 1, 13, 3}, ink::Gold);
        }
    }
    const int flying = f.stats.drones + (f.supportDrones > 0 ? 2 : 0);
    for (int d = 0; d < std::min(4, flying); ++d) {
        const float t = m.time * 2 + d * 2.1f; const Vector2 p{std::floor(c.x + std::cos(t) * 16), std::floor(c.y - 14 + std::sin(t * 2) * 3)};
        DrawRectangleRec({p.x - 4, p.y - 2, 8, 5}, {24, 20, 36, 255}); DrawRectangleRec({p.x - 3, p.y - 1, 6, 3}, TeamColor(f)); Pixel({p.x, p.y + .5f}, 2, {180, 250, 255, 255});
        const float blade = std::fmod(time_, .1f) < .05f ? 3.0f : 5.0f; DrawRectangleRec({p.x - blade, p.y - 4, blade * 2, 1}, {220, 224, 240, 255});
    }
    if (i != me) {
        const float hp = std::clamp(f.hp / f.stats.maxHp, 0.0f, 1.0f);
        const float bar = std::round(20 * (1 + (big - 1) * .8f));
        const Vector2 at{feet.x - std::floor(bar * .5f), feet.y - std::round((heads ? 50 : 28) * big)};
        DrawRectangleRec({at.x - 1, at.y - 1, bar + 2, 4}, {14, 10, 26, 220}); DrawRectangleRec({at.x, at.y, std::ceil(bar * hp), 2}, hp > .5f ? ink::Good : hp > .25f ? ink::Gold : ink::Bad);
        if (!f.kind && (f.shieldUp || a.shield > 0)) {  // what is left of the shield, right under the health
            const float left = std::clamp(f.shield / std::max(1.0f, f.stats.shieldMax), 0.0f, 1.0f);
            DrawRectangleRec({at.x - 1, at.y + 2, bar + 2, 4}, {14, 10, 26, 220}); DrawRectangleRec({at.x, at.y + 3, std::ceil(bar * left), 2}, {92, 190, 255, 255});
        }
        Named(f.name.c_str(), !f.kind, feet.x, at.y - 11, 10, f.kind >= K_Brute ? RarityColor(Creature(f.kind).reward) : f.kind ? Color{255, 150, 140, 255} : Mix(TeamColor(f), WHITE, .18f), Align::Center);
    }
}

void View::DrawWorld(const Match& m, int me) {
    if (OnBoard(m)) { DrawBoard(m, me); return; }
    const ThemeArt& art = art_.Theme(m.theme);
    const float mapH = world::MapHeight(m.map) * 16.0f;
    DrawBackdrop(m.theme, {camera_.x, camera_.y - mapH * .6f}, time_, static_cast<float>(vw_), static_cast<float>(vh_));
    DrawRectangle(0, 0, vw_, vh_, Dim({16, 12, 32, 255}, .16f));  // push the scenery back

    Camera2D cam{}; cam.zoom = 1; cam.offset = {vw_ * .5f, vh_ * .5f};
    const float s = shake_ * shakeAmount;
    cam.target = {Snap(camera_.x + rng_.Signed() * s), Snap(camera_.y + rng_.Signed() * s)};
    const Vector2 corner{cam.target.x - vw_ * .5f, cam.target.y - vh_ * .5f};
    BeginMode2D(cam);
    for (const Chunk& k : chunks_) {
        const float side = kChunk * 16.0f, x = k.x * side, y = k.y * side;
        if (x < corner.x + vw_ && x + side > corner.x && y < corner.y + vh_ && y + side > corner.y) DrawTexturePro(k.rt.texture, {0, 0, static_cast<float>(k.rt.texture.width), -static_cast<float>(k.rt.texture.height)}, {x, y, side, side}, {}, 0, WHITE);
    }

    const int x0 = static_cast<int>(corner.x / 16) - 1, y0 = static_cast<int>(corner.y / 16) - 1;
    for (int y = y0; y < y0 + vh_ / 16 + 3; ++y) for (int x = x0; x < x0 + vw_ / 16 + 3; ++x) {
        const char t = world::TileAt(m.map, x, y);
        const float X = x * 16.0f, Y = y * 16.0f;
        if (t == 'J') DrawTexturePro(art.tiles, Art2((TcPad + (std::fmod(time_, .6f) < .3f)) * 16.0f, 0, 16, 16), {X, Y, 16, 16}, {}, 0, WHITE);
        if (t != '~') continue;
        const bool surface = world::TileAt(m.map, x, y - 1) != '~';
        DrawRectangleRec({X, Y + (surface ? 4 : 0), 16, surface ? 12.0f : 16.0f}, art.lavaB);
        for (int k = 0; k < 4; ++k) { const float wx = X + k * 4, h = std::round(std::sin(time_ * 2.4f + wx * .11f) * 1.5f); if (surface) { DrawRectangleRec({wx, Y + 3 + h, 4, 5}, art.lavaA); DrawRectangleRec({wx, Y + 3 + h, 4, 1}, art.lavaLight); } }
        const int spot = (x * 7 + y * 13) % 16; if (std::fmod(time_ + spot * .3f, 2.4f) < 1.2f) DrawRectangleRec({X + spot * .7f, Y + 9, 4, 2}, art.lavaA);
        if (surface && rng_.Chance(.004f)) Burst({X + 8, Y + 4}, 3, art.lavaA, 70, .7f, 120, 2.4f, true);
    }

    // All the lights of what lies around at once: changing the way of painting
    // for each one is what costs the most on a phone.
    auto place = [&](const Drop& d) { return Vector2{std::floor(d.pos.x), std::floor(d.pos.y - 3 + std::sin(time_ * 3 + d.id) * 2)}; };
    BeginBlendMode(BLEND_ADDITIVE);
    for (const Chest& c : m.chests) if (!c.open && Visible(c.pos)) {
        const Color rc = RarityColor(c.rarity);
        art_.DrawGlow({c.pos.x, c.pos.y}, 28.5f + 2.5f * std::sin(time_ * 3 + c.pos.x), Dim(rc, .45f));
        if (c.rarity == Rarity::Legendary) DrawRectangleGradientV(static_cast<int>(c.pos.x) - 6, static_cast<int>(c.pos.y) - 90, 12, 96, Dim(rc, 0), Dim(rc, .4f));
    }
    for (const Drop& d : m.drops) if (Visible(d.pos)) {
        const Vector2 at = place(d); const bool extra = d.Extra() > 0;
        const Color c = d.weapon == -2 ? ink::Gold : extra ? ItemInfo(d.Extra()).main : d.weapon < 0 ? ink::Good : RarityColor(Weapon(d.weapon).rarity);
        art_.DrawGlow(at, extra || d.weapon >= 0 ? 19.0f : 14.0f, Dim(c, .55f));
        if (extra || (d.weapon >= 0 && Weapon(d.weapon).rarity >= Rarity::Rare)) Beacon(at, c);  // what is worth a detour shows from afar
    }
    EndBlendMode();
    for (const Chest& c : m.chests) {
        if (!Visible(c.pos)) continue;
        const Color rc = RarityColor(c.rarity);
        const float pulse = .5f + .5f * std::sin(time_ * 3 + c.pos.x);

        art_.DrawChest(c.rarity, c.open, {std::floor(c.pos.x), c.pos.y + 8 - (!c.open && pulse > .97f ? 1 : 0)}, 1, c.open ? Dim(WHITE, 1 - std::clamp(c.openTime - 5, 0.0f, 1.0f) * .55f) : WHITE);
    }
    for (const Drop& d : m.drops) {
        if (!Visible(d.pos)) continue;
        const Vector2 at = place(d);
        if (d.weapon == -2) {  // box of bullets

            DrawRectangleRec({at.x - 6, at.y - 4, 12, 9}, {24, 20, 34, 255}); DrawRectangleRec({at.x - 5, at.y - 3, 10, 7}, {104, 122, 74, 255}); DrawRectangleRec({at.x - 5, at.y - 3, 10, 2}, {146, 164, 104, 255});
            for (int k = 0; k < 3; ++k) DrawRectangleRec({at.x - 4 + k * 3, at.y, 2, 3}, ink::Gold);
        } else if (d.Extra()) {
            const ItemDef& item = ItemInfo(d.Extra());
            DrawRectangleRec({at.x - 8, at.y - 9, 17, 17}, Dim(ink::Night, .72f)); DrawRectangleLinesEx({at.x - 8, at.y - 9, 17, 17}, 1, item.main);
            art_.DrawItem(d.Extra(), {at.x - 5, at.y - 6}, 1);
        } else if (d.weapon < 0) {

            DrawRectangleRec({at.x - 5, at.y - 2, 10, 4}, {20, 40, 30, 255}); DrawRectangleRec({at.x - 2, at.y - 5, 4, 10}, {20, 40, 30, 255});
            DrawRectangleRec({at.x - 4, at.y - 1, 8, 2}, ink::Good); DrawRectangleRec({at.x - 1, at.y - 4, 2, 8}, ink::Good);
        } else art_.DrawWeaponIcon(d.weapon, {at.x - 12, at.y - 6, 24, 12});
    }
    for (const Particle& p : particles_) if (p.size < 0) {
        const int i = static_cast<int>(-p.size - 1); const Fighter& f = m.fighters[std::clamp(i, 0, kMaxFighters - 1)];
        art_.DrawCharacter(f.outfit, f.color, PoseDash, {p.pos.x, p.pos.y + 8}, f.body.facing < 0, Dim(p.color, .55f * p.life / p.max), f.scale, true);
    }
    for (int i = kMaxFighters - 1; i >= 0; --i) { const Fighter& f = m.fighters[i]; if (i != me && f.active && f.alive && !f.hidden && (IsGiant(f.kind) ? f.kind == K_Dragon || Visible(f.Heart(), 260) : Visible(f.Center()))) DrawFighter(m, i, me); }
    if (me >= 0 && m.fighters[me].active && m.fighters[me].alive) DrawFighter(m, me, me);
    for (const Shot& p : m.shots) if (Visible(p.pos)) DrawShot(m, p);
    for (const Particle& p : particles_) if (p.size > 0 && !p.glow) { if (p.shape) DrawShape(p); else Pixel(p.pos, p.size * (.4f + .6f * p.life / p.max), Dim(p.color, std::min(1.0f, 2 * p.life / p.max))); }

    BeginBlendMode(BLEND_ADDITIVE);
    if (Lights()) for (const Shot& p : m.shots) if (Visible(p.pos)) { const WeaponDef& w = Weapon(p.weapon); art_.DrawGlow(p.pos, 7 + p.radius * 2.6f, Dim(p.element != Element::None ? kElement[static_cast<int>(p.element)] : Mix(w.main, {255, 220, 150, 255}, .5f), .5f)); }
    for (const Flash& f : flashes_) if (!f.ring) art_.DrawGlow(f.pos, f.radius * 1.4f, Dim(f.color, f.life / f.max));
    for (const Particle& p : particles_) if (p.size > 0 && p.glow) { const float t = p.life / p.max; Pixel(p.pos, p.size * (.4f + .6f * t), Dim(p.color, t * 1.4f)); if (detail > 1) art_.DrawGlow(p.pos, p.size * 3, Dim(p.color, t * .3f)); }
    for (const Bolt& b : bolts_) {
        Vector2 at = b.a;
        for (int k = 1; k <= 6; ++k) { Vector2 to = Vector2Lerp(b.a, b.b, k / 6.0f); if (k < 6) to = Vector2Add(to, {rng_.Signed() * 7, rng_.Signed() * 7}); DrawLineEx(at, to, 3, Dim({110, 160, 255, 255}, b.life * 4)); DrawLineEx(at, to, 1, Dim(WHITE, b.life * 6)); at = to; }
    }
    EndBlendMode();
    DrawArenaEvent(m, me, corner);
    DrawWeather(m, corner); DrawMapEvent(m, me, corner);
    DrawVeil(m, me, corner);
    for (const Flash& f : flashes_) if (f.ring) { const float t = 1 - f.life / f.max, R = f.radius * (.35f + .65f * std::sqrt(t)); DrawRing(f.pos, std::max(0.0f, R - 5 * (1 - t)), R, 0, 360, 36, Dim(Mix(f.color, WHITE, .3f), 1 - t)); }

    // The storm: tinted outside, bright border, and the next circle.
    const Zone& z = m.zone;
    if (z.Shown() && IsChaos(m.config.mode)) {
        const float far = std::max(z.radius + 10, Vector2Distance(cam.target, z.center) + 400);
        DrawRing(z.center, z.radius, far, 0, 360, 128, Dim({112, 38, 178, 255}, .34f));
        BeginBlendMode(BLEND_ADDITIVE);
        DrawRing(z.center, std::max(0.0f, z.radius - 1), z.radius + 3 + std::sin(time_ * 8) * 1.5f, 0, 360, 128, Dim({214, 120, 255, 255}, .85f));
        DrawRing(z.center, z.radius + 3, z.radius + 14, 0, 360, 128, Dim({170, 70, 255, 255}, .22f));
        EndBlendMode();
        if (z.shrinking && z.nextRadius > 1) for (int i = 0; i < 72; ++i) if (i % 2 == 0) DrawRing(z.nextCenter, z.nextRadius - .8f, z.nextRadius + .8f, i * 5 + time_ * 6, i * 5 + 5 + time_ * 6, 2, Dim(WHITE, .7f));
    }
    for (const Skull& s : skulls_) {  // whoever I took out leaves a mark: it pops, rises and fades
        const float age = 2.2f - s.life, pop = age < .12f ? age / .12f * 1.35f : age < .22f ? 1.35f - (age - .12f) * 3.5f : 1, k = pop * (s.big ? 2.4f : 1.5f), a = std::min(1.0f, s.life * 2.2f);
        const Vector2 at{Snap(s.pos.x), Snap(s.pos.y - 20 - 15 * (1 - std::exp(-age * 2.4f)) - (s.big ? 20 : 0))};
        if (age < .3f) DrawRing(at, 6 + age * 90, 8 + age * 90, 0, 360, 28, Dim(ink::Bad, 1 - age / .3f));
        DrawSkull(at, k, Dim(WHITE, a), Dim({196, 34, 52, 255}, a));
    }
    for (const Floating& f : floating_) OutlinedText(f.text.c_str(), f.pos.x, f.pos.y, f.size, Dim(f.color, f.life * 3), Align::Center);

    // Interaction hint next to the object itself.
    if (me >= 0 && m.fighters[me].alive && !m.over) {
        const std::vector<int> around = Around(m, me); const int drop = around.empty() ? -1 : around[static_cast<size_t>(Chosen(m, around))], chest = !around.empty() && drop < 0 ? m.NearChest(me) : -1;
        if (chest >= 0 || drop >= 0) {
            const Vector2 at = chest >= 0 ? m.chests[chest].pos : m.drops[drop].pos;
            const int extra = drop >= 0 ? m.drops[drop].Extra() : 0;
            const Color c = chest >= 0 ? RarityColor(m.chests[chest].rarity) : extra ? ItemInfo(extra).main : RarityColor(Weapon(m.drops[drop].weapon).rarity);

            // Its name and what it does are in the large card above (DrawFound).
            const float y = std::floor(at.y - 34 + std::sin(time_ * 6) * 2);
            if (touch) for (int k = 0; k < 5; ++k) DrawRectangleRec({std::floor(at.x) - 5 + k, y + k + 5, 10.0f - 2 * k, 1}, c); else Keycap("E", std::floor(at.x - 7), y);
        }
    }
    EndMode2D();

    if (hurtFlash_ > 0 || (me >= 0 && m.fighters[me].alive && m.fighters[me].hp < m.fighters[me].stats.maxHp * .3f)) {
        const float a = std::max(hurtFlash_ * .5f, me >= 0 && m.fighters[me].alive && m.fighters[me].hp < m.fighters[me].stats.maxHp * .3f ? .22f + .08f * std::sin(time_ * 6) : 0);
        const Color red = Dim({220, 24, 48, 255}, a), none = Dim(red, 0);
        DrawRectangleGradientV(0, 0, vw_, 46, red, none); DrawRectangleGradientV(0, vh_ - 46, vw_, 46, none, red);
        DrawRectangleGradientH(0, 0, 60, vh_, red, none); DrawRectangleGradientH(vw_ - 60, 0, 60, vh_, none, red);
    }
    if (m.hazard.Active()) switch (m.hazard.kind) {
        case HazardKind::LowGravity: DrawRectangle(0, 0, vw_, vh_, Dim({120, 90, 255, 255}, .08f)); break;
        case HazardKind::ZeroGravity: DrawRectangle(0, 0, vw_, vh_, Dim({60, 200, 255, 255}, .09f)); break;
        case HazardKind::Turbo: DrawRectangleGradientH(0, 0, 70, vh_, Dim({255, 160, 40, 255}, .22f), Dim({255, 160, 40, 255}, 0)); DrawRectangleGradientH(vw_ - 70, 0, 70, vh_, Dim({255, 160, 40, 255}, 0), Dim({255, 160, 40, 255}, .22f)); break;
        default: break;
    }
    if (sky_ > 0) DrawRectangle(0, 0, vw_, vh_, Dim({216, 228, 255, 255}, sky_ * .55f));
    if (me >= 0 && m.fighters[me].alive && IsChaos(m.config.mode) && Vector2Distance(m.fighters[me].Center(), z.center) > z.radius) DrawRectangle(0, 0, vw_, vh_, Dim({130, 40, 200, 255}, .12f + .05f * std::sin(time_ * 7)));
}

// Lava that rises, the wave, meteors on their way, lasers and warnings.
void View::DrawArenaEvent(const Match& m, int me, Vector2 corner) {
    const ThemeArt& art = art_.Theme(m.theme);
    const Stats s = m.MovingStats(std::max(0, me));
    if (s.lavaY < corner.y + vh_ + 10) {
        const float top = std::max(s.lavaY, corner.y - 10);
        DrawRectangleGradientV(static_cast<int>(corner.x), static_cast<int>(top), vw_, static_cast<int>(corner.y + vh_ - top) + 1, Dim(art.lavaA, .72f), Dim(art.lavaB, .9f));
        if (s.lavaY >= corner.y - 10) for (int k = 0; k <= vw_ / 4; ++k) { const float x = std::floor(corner.x / 4) * 4 + k * 4, h = std::round(std::sin(time_ * 2.6f + x * .07f) * 2.4f); DrawRectangleRec({x, s.lavaY - 2 + h, 4, 6}, art.lavaA); DrawRectangleRec({x, s.lavaY - 3 + h, 4, 2}, art.lavaLight); }
        if (particles_.size() < 700 && rng_.Chance(.5f)) particles_.push_back({{corner.x + rng_.Unit() * vw_, std::max(s.lavaY, corner.y)}, {rng_.Signed() * 20, -90}, art.lavaA, .9f, .9f, 3, 60, true});
    }
    if (s.waveDir) {
        const float front = s.waveX, bottom = corner.y + vh_; const int columns = static_cast<int>(kWaveWidth / 4);
        for (int k = 0; k <= columns; ++k) {
            const float t = k / static_cast<float>(columns), x = front - s.waveDir * t * kWaveWidth;
            if (x < corner.x - 8 || x > corner.x + vw_ + 8) continue;
            const float crest = s.waveTop - std::sin((1 - t) * PI * .5f) * 40 + std::sin(time_ * 6 + k * .7f) * 4;
            const float left = std::min(x, x - s.waveDir * 4.2f);
            DrawRectangleRec({std::floor(left), std::floor(crest), 5, bottom - crest}, Dim(Mix({64, 168, 236, 255}, {24, 74, 170, 255}, t), .8f * std::min(1.0f, (1 - t) * 2.4f)));
            DrawRectangleRec({std::floor(left), std::floor(crest), 5, 5 - 3 * t}, {232, 250, 255, 255});
            if (k % 4 == 0) DrawRectangleRec({std::floor(left), std::floor(crest + 24 + std::fmod(time_ * 90 + k * 37, 160.0f)), 3, 8}, Dim({200, 238, 255, 255}, .5f));
        }
        if (Visible({front, camera_.y}, 60) && particles_.size() < 800) for (int k = 0; k < 4; ++k) particles_.push_back({{front, s.waveTop + rng_.Unit() * 200}, {s.waveDir * (60 + 80 * rng_.Unit()), -110 * rng_.Unit()}, {210, 242, 255, 255}, .7f, .7f, 3, 300, false});
    }
    for (const Rock& r : rocks_) {
        if (!Visible(r.at, 360)) continue;
        const float t = r.time / r.max, pulse = .5f + .5f * std::sin(time_ * 18);
        if (r.look == 255 || DrawMapRock(r)) continue;
        if (r.look == 2) { DrawRectangleRec({r.at.x - 9, r.at.y - 2, 18, 2}, Dim({255, 190, 90, 255}, .4f + .5f * pulse)); continue; }
        if (r.look == 3) {  // the ground boils where a tentacle comes
            DrawEllipse(static_cast<int>(r.at.x), static_cast<int>(r.at.y), 40 * (1 - t) + 8, 5, Dim({120, 40, 150, 255}, .5f)); DrawEllipseLines(static_cast<int>(r.at.x), static_cast<int>(r.at.y), 44, 6, Dim({230, 120, 255, 255}, .9f));
            for (int k = 0; k < 3; ++k) DrawCircleV({r.at.x + std::sin(time_ * 7 + k * 2.1f) * 24, r.at.y - 3 - 4 * pulse}, 2.4f, {190, 104, 196, 255});
            continue;
        }
        if (r.look == 4) {
            DrawEllipse(static_cast<int>(r.at.x), static_cast<int>(r.at.y), 22, 4, Dim({200, 240, 255, 255}, .3f + .4f * pulse));
            for (int k = 0; k < 4; ++k) Pixel({r.at.x + rng_.Signed() * 14, r.at.y - rng_.Unit() * (6 + 22 * (1 - t))}, 2, Dim(WHITE, .8f));
            continue;
        }
        if (r.look == 5) {  // a bomb with its shadow
            DrawEllipseLines(static_cast<int>(r.at.x), static_cast<int>(r.at.y), 48, 5, Dim({255, 90, 70, 255}, .9f)); DrawEllipse(static_cast<int>(r.at.x), static_cast<int>(r.at.y), 44 * (1 - t) + 4, 4, Dim({255, 60, 50, 255}, .35f));
            const Vector2 b{r.at.x, r.at.y - t * r.max * 330 - 8};
            DrawRectangleRec({b.x - 7, b.y - 18, 14, 5}, {40, 36, 52, 255}); DrawEllipse(static_cast<int>(b.x), static_cast<int>(b.y), 6, 11, {24, 20, 34, 255}); DrawEllipse(static_cast<int>(b.x), static_cast<int>(b.y), 4.6f, 9.6f, {96, 104, 92, 255}); DrawRectangleRec({b.x - 4, b.y - 3, 9, 2}, {240, 196, 70, 255});
            continue;
        }
        if (r.look == 6) {  // the line of the laser
            const float top = corner.y - 4, wide = 24 * (1 - t) + 2;
            DrawRectangleRec({r.at.x - 24, top, 48, r.at.y - top}, Dim({255, 60, 70, 255}, .08f + .08f * pulse)); DrawRectangleRec({r.at.x - wide * .5f, top, wide, r.at.y - top}, Dim({255, 80, 80, 255}, .22f + .2f * pulse));
            DrawRectangleRec({r.at.x - 24, top, 1, r.at.y - top}, Dim({255, 120, 110, 255}, .8f)); DrawRectangleRec({r.at.x + 23, top, 1, r.at.y - top}, Dim({255, 120, 110, 255}, .8f));
            continue;
        }
        if (r.look == 1) {  // a thin spark comes down before the real one
            const float top = corner.y - 4;
            DrawRectangleGradientV(static_cast<int>(r.at.x) - 9, static_cast<int>(top), 18, std::max(1, static_cast<int>(r.at.y - top)), Dim({150, 190, 255, 255}, 0), Dim({150, 190, 255, 255}, .18f + .3f * (1 - t)));
            DrawEllipse(static_cast<int>(r.at.x), static_cast<int>(r.at.y), 40 * (1 - t) + 6, 4, Dim({160, 200, 255, 255}, .3f + .3f * pulse)); DrawEllipseLines(static_cast<int>(r.at.x), static_cast<int>(r.at.y), 44, 5, Dim({200, 224, 255, 255}, .9f));
            if (pulse > .5f) for (int k = 0; k < 3; ++k) Pixel({r.at.x + rng_.Signed() * 26, r.at.y - rng_.Unit() * 20}, 2, WHITE);
            continue;
        }
        DrawEllipse(static_cast<int>(r.at.x), static_cast<int>(r.at.y), 52 * (1 - t) + 8, 4, Dim({255, 60, 50, 255}, .3f + .3f * pulse));
        DrawEllipseLines(static_cast<int>(r.at.x), static_cast<int>(r.at.y), 56, 6, Dim({255, 90, 70, 255}, .9f));
        const Vector2 p{r.at.x + t * 120, r.at.y - t * 330};
        DrawLineEx({p.x + 34, p.y - 94}, p, 12, Dim({255, 130, 40, 255}, .35f)); DrawLineEx({p.x + 18, p.y - 50}, p, 8, Dim({255, 210, 90, 255}, .6f));
        DrawPoly(p, 7, 11, time_ * 300, {40, 26, 34, 255}); DrawPoly(p, 7, 9, time_ * 300, {146, 84, 66, 255}); DrawCircleV({p.x - 2, p.y - 2}, 3, {255, 180, 90, 255});
    }
    for (const Warning& w : warnings_) {
        const Fighter& f = m.fighters[w.slot]; const float t = 1 - w.time / w.max; const Vector2 c = f.Heart(); const Color red = Dim({255, 70, 60, 255}, .35f + .5f * t);
        if (IsGiant(f.kind)) {
            if (w.kind == S_Fist || w.kind == S_Clap || w.kind == S_Slam) { const float R = w.kind == S_Fist ? 125.0f : w.kind == S_Clap ? 110.0f : 150.0f; DrawCircleV(w.aim, R * t, Dim(red, .22f)); DrawRing(w.aim, R - 3, R, 0, 360, 48, red); DrawRing(w.aim, std::max(0.0f, R * t - 2), R * t, 0, 360, 48, Dim(red, .7f)); }
            else if (w.kind == S_Dive || w.kind == S_Breath) { const Vector2 d = Vector2Normalize(Vector2Subtract(w.aim, c)); for (int k = 0; k < 9; ++k) { const float far = 50 + k * 42.0f + std::fmod(time_ * 90, 42.0f); const Vector2 q = Vector2Add(c, Vector2Scale(d, far)), n{-d.y, d.x}; DrawLineEx(q, {q.x - d.x * 12 + n.x * 14, q.y - d.y * 12 + n.y * 14}, 4, red); DrawLineEx(q, {q.x - d.x * 12 - n.x * 14, q.y - d.y * 12 - n.y * 14}, 4, red); } }
            else if (w.kind == S_Pull || w.kind == S_Nova || w.kind == S_Slow) { const float R = w.kind == S_Pull ? 460.0f : w.kind == S_Nova ? 330.0f : 520.0f; const Color k = w.kind == S_Pull ? Dim({190, 110, 255, 255}, .4f + .5f * t) : Dim({130, 210, 255, 255}, .4f + .5f * t); DrawRing(c, R - 4, R, 0, 360, 64, k); const float q = w.kind == S_Pull ? R * (1 - t) : R * t; DrawRing(c, std::max(0.0f, q - 3), q, 0, 360, 64, k); }
            else if (w.kind == S_Abduct) DrawRectangleRec({c.x - 58, c.y, 116, 420}, Dim({110, 255, 190, 255}, .08f + .14f * t));
            else if (w.kind == S_Laser || w.kind == S_Gaze) { const Vector2 d = Vector2Normalize(Vector2Subtract(w.aim, c)); DrawLineEx(c, Vector2Add(c, Vector2Scale(d, 1000)), 48, Dim(red, .14f + .16f * t)); DrawLineEx(c, Vector2Add(c, Vector2Scale(d, 1000)), 2 + 14 * t, red); }
            else if (w.kind == S_Roar) { DrawRing(c, 400 * t, 403, 0, 360, 64, Dim(red, .12f)); DrawRing(c, 399, 403, 0, 360, 64, red); DrawRing(c, std::max(0.0f, 400 * t - 3), 400 * t, 0, 360, 64, red); }
            else DrawRing(c, 150 * (1 - t) + 20, 150 * (1 - t) + 26, 0, 360, 48, red);
        }
        else if (w.kind == S_Stomp || w.kind == S_Slam || w.kind == S_Nova || w.kind == S_Roar) { DrawRing({c.x, f.Center().y + 4}, 94 * t, 96, 0, 360, 40, Dim(red, .35f)); DrawRing({c.x, f.Center().y + 4}, 94, 96, 0, 360, 40, red); }
        else if (w.kind == S_Laser || w.kind == S_Charge || w.kind == S_Dive || w.kind == S_Slash) { const Vector2 d = Vector2Normalize(Vector2Subtract(w.aim, c)); DrawLineEx(c, Vector2Add(c, Vector2Scale(d, 620)), 1 + 5 * t, red); }
        else DrawRing(c, 26 * f.scale * (1 - t) + 6, 26 * f.scale * (1 - t) + 9, 0, 360, 30, red);
    }
    BeginBlendMode(BLEND_ADDITIVE);
    for (const Beam& b : beams_) {
        const float t = b.life / .3f, w = b.width * (.4f + .9f * t);
        DrawLineEx(b.a, b.b, w * 3.4f, Dim(b.color, .3f * t)); DrawLineEx(b.a, b.b, w * 2, Dim(b.color, .8f * t)); DrawLineEx(b.a, b.b, w * .9f, Dim(WHITE, t));
        art_.DrawGlow(b.a, w * 4, Dim(b.color, t)); art_.DrawGlow(b.b, w * 3, Dim(b.color, .6f * t));
    }
    EndBlendMode();
}

void View::DrawMinimap(const Match& m, int me, Rectangle box) {
    if (!mini_.id) return;
    const float s = std::min(box.width / mini_.width, box.height / mini_.height), w = mini_.width * s, h = mini_.height * s;
    const Vector2 o{std::floor(box.x + box.width - w), std::floor(box.y)};
    DrawRectangleRec({o.x - 2, o.y - 2, w + 4, h + 4}, {12, 9, 24, 230}); DrawRectangleRec({o.x - 1, o.y - 1, w + 2, h + 2}, Dim(ink::Line, .8f)); DrawRectangleRec({o.x, o.y, w, h}, {22, 18, 42, 255});
    DrawTexturePro(mini_, {0, 0, static_cast<float>(mini_.width), static_cast<float>(mini_.height)}, {o.x, o.y, w, h}, {}, 0, WHITE);
    auto at = [&](Vector2 p) { return Vector2{o.x + p.x / 16 * s, o.y + p.y / 16 * s}; };
    Clip(static_cast<int>(o.x), static_cast<int>(o.y), static_cast<int>(w), static_cast<int>(h));
    for (const Chest& c : m.chests) if (!c.open) Pixel(at(c.pos), c.rarity == Rarity::Legendary ? 3.0f : 2.0f, RarityColor(c.rarity));
    const float k = s / 16;
    if (m.zone.Shown() && IsChaos(m.config.mode)) { DrawRing(at(m.zone.center), m.zone.radius * k, 900, 0, 360, 48, Dim({130, 50, 200, 255}, .45f)); DrawRing(at(m.zone.center), m.zone.radius * k - .5f, m.zone.radius * k + .8f, 0, 360, 48, {214, 130, 255, 255}); }
    { const Stats s2 = m.MovingStats(std::max(0, me)); if (s2.lavaY < 1e8f) DrawRectangleRec({o.x, at({0, s2.lavaY}).y, w, h}, Dim(art_.Theme(m.theme).lavaA, .55f)); if (s2.waveDir) DrawRectangleRec({at({s2.waveX, 0}).x - 1, at({0, s2.waveTop}).y, 3, h}, {120, 210, 255, 255}); }
    if (m.zone.shrinking) DrawRing(at(m.zone.nextCenter), std::max(0.0f, m.zone.nextRadius * k - .6f), m.zone.nextRadius * k + .6f, 0, 360, 48, WHITE);
    if (m.hazard.Active()) {
        if (m.hazard.kind == HazardKind::Tornado) { const float x = at(m.TornadoAt()).x; DrawTriangle({x - 5, o.y}, {x, o.y + h}, {x + 5, o.y}, Dim({226, 226, 236, 255}, .8f)); }
        if (m.hazard.kind == HazardKind::BlackHole) { const Vector2 p = at(m.hazard.at); DrawCircleV(p, 5, {180, 100, 255, 255}); DrawCircleV(p, 3, {10, 6, 20, 255}); }
        if ((m.hazard.kind == HazardKind::HotPotato || m.hazard.kind == HazardKind::Bounty) && m.hazard.who != me) { const Vector2 p = at(m.hazard.at); const bool lit = std::fmod(time_, .4f) < .2f; Pixel(p, 6, {20, 14, 30, 255}); Pixel(p, 4, m.hazard.kind == HazardKind::Bounty ? ink::Gold : lit ? Color{255, 80, 60, 255} : Color{255, 210, 120, 255}); }
    }
    if (me >= 0 && m.fighters[me].alive) DrawRectangleLinesEx({at({camera_.x - vw_ * .5f, 0}).x, at({0, camera_.y - vh_ * .5f}).y, vw_ * k, vh_ * k}, 1, Dim(WHITE, .22f));
    for (int i = 0; i < kMaxFighters; ++i) { const Fighter& f = m.fighters[i]; if (i == me || !f.active || !f.alive) continue; if (IsGiant(f.kind)) { const Vector2 p = at(f.Heart()); Pixel(p, 9, {60, 20, 24, 255}); Pixel(p, 7, {255, 110, 50, 255}); continue; } if (me < 0 || !m.fighters[me].alive || f.kind >= K_Brute || Vector2Distance(f.Center(), m.fighters[me].Center()) < 520) Pixel(at(f.Center()), f.kind >= K_Brute ? 5.0f : f.kind ? 2.0f : 3.0f, f.kind >= K_Brute ? RarityColor(Creature(f.kind).reward) : f.kind ? Color{255, 160, 150, 255} : ink::Bad); }
    if (me >= 0 && m.fighters[me].alive) { const Vector2 p = at(m.fighters[me].Center()); Pixel(p, 5, {12, 9, 24, 255}); Pixel(p, 3, WHITE); }
    EndScissorMode();
}

void View::DrawOffers(const Match& m, const Fighter& f) {
    (void)m;
    const Offer& offer = f.offers.front();
    const float ease = 1 - (1 - offerT_) * (1 - offerT_), cw = OfferCard(0).width, ch = OfferCard(0).height, y = OfferCard(0).y + (1 - ease) * 100;
    const std::string head = "ELIGE UNA MEJORA" + (f.offers.size() > 1 ? "  (quedan " + std::to_string(f.offers.size()) + ")" : std::string());
    OutlinedText(head.c_str(), kUiW * .5f, y - 25, 10, ink::Gold, Align::Center);
    for (int i = 0; i < 3; ++i) {
        if (offer.perks[i] >= P_COUNT) continue;
        const int id = offer.perks[i]; const PerkDef& p = PerkInfo(id); const Color rc = RarityColor(p.rarity);
        const Rectangle r{OfferCard(i).x, y, cw, ch};
        Panel(r, Dim(Mix(ink::Panel, rc, .10f), .96f), rc);
        DrawRectangleRec({r.x + 5, r.y + 6, 28, 28}, Dim(ink::Night, .8f));
        art_.DrawPerkIcon(id, {r.x + 8, r.y + 9}, 2, WHITE, rc);
        Text(p.name, r.x + 38, r.y + 6, 10, WHITE);
        // The group only where the rarity leaves it room: some languages are long.
        if (TextWidth(TextFormat("%s  %d/%d", RarityName(p.rarity), f.perks[id] + 1, p.maxStacks)) + TextWidth(PerkGroupName(p.group)) < cw - 50) Text(PerkGroupName(p.group), r.x + cw - 6, r.y + 19, 10, Dim(PerkGroupColor(p.group), .9f), Align::Right);
        const char* const combo = [&]() -> const char* { for (int c = 0; c < C_COUNT; ++c) { const ComboDef& k = ComboInfo(c); if (f.stats.Has(static_cast<Combo>(c))) continue; PerkStacks after = f.perks; ++after[id]; if ((k.a == id || k.b == id) && after[k.a] >= k.needA && after[k.b] >= k.needB) return k.name; } return nullptr; }();
        Text(TextFormat("%s  %d/%d", RarityName(p.rarity), f.perks[id] + 1, p.maxStacks), r.x + 38, r.y + 19, 10, rc);
        Wrapped(p.effect, {r.x + 7, r.y + 38, cw - 12, 24}, 10, {222, 216, 242, 255});
        const char* key = TextFormat("%d", i + 1);
        if (!touch) Keycap(key, r.x + cw - 16, r.y - 6);
        if (combo) { const float w = TextWidth(TextFormat("¡COMBO! %s", combo)) + 10; const Rectangle t{r.x + 4, r.y - 9, w, 13}; DrawRectangleRec(t, {120, 26, 98, 255}); DrawRectangleRec({t.x, t.y, t.width, 1}, {255, 150, 230, 255}); Text(TextFormat("¡COMBO! %s", combo), t.x + 5, t.y + 2, 10, std::fmod(time_, .5f) < .25f ? WHITE : Color{255, 170, 236, 255}); }
    }
}

// The numbers of the bullets, with every power already counted.
void View::DrawStats(const Fighter& f, float x, float y) {
    const WeaponDef& w = Weapon(f.WeaponId()); const Stats& s = f.stats;
    const float rate = s.fireRate * w.burst / std::max(.02f, w.cooldown);
    struct Row { const char* name; std::string value; bool better; };
    const Row rows[] = {
        {"Daño", TextFormat("%.0f", w.damage * s.damage), s.damage > 1.001f},
        {"Balas por tiro", TextFormat("%d", w.pellets + s.extraShots), s.extraShots > 0},
        {"Cadencia", TextFormat("%.1f /s", rate), s.fireRate > 1.001f},
        {"Velocidad", TextFormat("%.0f", w.speed * s.shotSpeed), s.shotSpeed > 1.001f},
        {"Alcance", TextFormat("%.0f", WeaponRange(w) * s.range), s.range > 1.001f},
        {"Tamaño", TextFormat("%.1f", w.radius * s.size), s.size > 1.001f},
        {"Cargador", TextFormat("%d", std::max(1, static_cast<int>(std::lround(w.mag * s.mag)))), s.mag > 1.001f},
        {"Crítico", TextFormat("%.0f%%", 100 * (s.critChance)), s.critChance > .041f},
        {"Rebotes", TextFormat("%d", w.bounces + s.bounces), s.bounces > 0},
        {"Atraviesa", TextFormat("%d", w.pierce + s.pierce), s.pierce > 0},
        {"Rapidez", TextFormat("%.0f%%", 100 * s.speed), s.speed > 1.001f},
        {"Vista", TextFormat("%.0f%%", 100 * s.view), s.view > 1.001f},
    };
    const float h = 24 + 13.0f * std::size(rows);
    Panel({x, y, 146, h}, Dim(ink::Panel, .96f));
    Text("TUS BALAS", x + 9, y + 7, 10, ink::Gold);
    float ry = y + 21;
    for (const Row& r : rows) { Text(r.name, x + 9, ry, 10, ink::Dim); Text(r.value.c_str(), x + 137, ry, 10, r.better ? ink::Good : WHITE, Align::Right); ry += 13; }
}

// What is about to be taken, large and at the top: nobody can read the ground in
// the middle of a fight.
void View::DrawFound(const Match& m, int me) {
    if (me < 0 || !m.fighters[me].alive || m.over) return;
    const std::vector<int> around = Around(m, me); if (around.empty()) return;
    const int row = Chosen(m, around);
    const Fighter& f = m.fighters[me]; const int drop = around[static_cast<size_t>(row)], chest = drop < 0 ? m.NearChest(me) : -1;
    if (around.size() > 1) {  // several things: a list, and the card above tells about the marked one
        for (int i = 0; i < static_cast<int>(around.size()); ++i) {
            const Rectangle b = Row(i); const bool on = i == row; const int at = around[static_cast<size_t>(i)];
            const Drop* d = at < 0 ? nullptr : &m.drops[static_cast<size_t>(at)]; const int extra = d ? d->Extra() : 0;
            const Color rc = !d ? RarityColor(m.chests[static_cast<size_t>(m.NearChest(me))].rarity) : extra ? ItemInfo(extra).main : RarityColor(Weapon(d->weapon).rarity);
            DrawRectangleRec(b, Dim(on ? Mix(ink::Night, rc, .42f) : ink::Night, on ? .96f : .8f)); DrawRectangleRec({b.x, b.y, 3, b.height}, rc); if (on) DrawRectangleLinesEx(b, 1, WHITE);
            const float mid = b.y + b.height * .5f;
            if (!d) { DrawRectangleRec({b.x + 11, mid - 6, 18, 12}, Mix(rc, BLACK, .35f)); DrawRectangleRec({b.x + 11, mid - 6, 18, 4}, rc); DrawRectangleRec({b.x + 19, mid - 3, 2, 4}, WHITE); }
            else if (extra) art_.DrawItem(extra, {b.x + 14, mid - 5.5f}, 1); else art_.DrawWeaponIcon(d->weapon, {b.x + 7, mid - 6, 26, 12});
            Text(!d ? "Abrir el cofre" : extra ? ItemInfo(extra).name : Weapon(d->weapon).name, b.x + 38, mid - 5, 10, on ? WHITE : ink::Text);
            if (on && !touch) Keycap("E", b.x + b.width - 18, mid - 7);
        }
        const Rectangle last = Row(static_cast<int>(around.size()));
        Text(touch ? "Toca lo que quieras" : "Rueda: elegir", last.x + 4, last.y + 1, 10, ink::Dim);
    }
    const int perk = chest >= 0 ? m.chests[static_cast<size_t>(chest)].perk : P_COUNT, extra = drop >= 0 ? m.drops[static_cast<size_t>(drop)].Extra() : 0;
    std::string name, kind, effect, note; Color c = ink::Gold;
    if (perk < P_COUNT) { const PerkDef& p = PerkInfo(perk); c = RarityColor(p.rarity); name = p.name; kind = std::string("Poder ") + RarityName(p.rarity); effect = p.effect; if (f.perks[perk]) note = TextFormat("Ya tienes %d", f.perks[perk]); }
    else if (chest >= 0) { const Rarity r = m.chests[static_cast<size_t>(chest)].rarity; c = RarityColor(r); name = "Cofre"; kind = RarityName(r); effect = "Trae armas, extras y balas"; }
    else if (extra) { const ItemDef& it = ItemInfo(extra); c = it.main; name = it.name; kind = ItemGroupName(it.group); effect = it.effect; }
    else {
        const WeaponDef& w = Weapon(m.drops[static_cast<size_t>(drop)].weapon); c = RarityColor(w.rarity); name = w.name; kind = std::string(WeaponClassName(w.cls)) + "  ·  " + RarityName(w.rarity);
        effect = TextFormat("Daño %.0f%s  ·  %.0f por segundo  ·  %d balas", w.damage, w.pellets > 1 ? TextFormat(" x %d", w.pellets) : "", WeaponDps(w), w.mag);
        const int other = f.weapons[1 - f.hand]; if (other >= 0 && f.WeaponId() > 0) note = std::string("Cambias: ") + Weapon(f.WeaponId()).name;
    }
    const Rectangle r{kUiW * .5f - 142, 54, 284, 58};
    DrawRectangleRec({r.x - 2, r.y - 2, r.width + 4, r.height + 4}, Dim(c, .35f + .2f * std::sin(time_ * 6)));
    Panel(r, Dim(ink::Night, .94f), c); DrawRectangleRec({r.x + 5, r.y + 5, 48, 48}, Mix(ink::Night, c, .28f));
    BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow({r.x + 29, r.y + 29}, 30, Dim(c, .5f)); EndBlendMode();
    if (perk < P_COUNT) art_.DrawPerkIcon(perk, {r.x + 11, r.y + 11}, 3, WHITE, c); else if (extra) art_.DrawItem(extra, {r.x + 12.5f, r.y + 12.5f}, 3); else if (drop >= 0) art_.DrawWeaponIcon(m.drops[static_cast<size_t>(drop)].weapon, {r.x + 7, r.y + 18, 44, 22});
    else { DrawRectangleRec({r.x + 15, r.y + 19, 28, 20}, Mix(c, BLACK, .35f)); DrawRectangleRec({r.x + 15, r.y + 19, 28, 6}, c); DrawRectangleRec({r.x + 27, r.y + 23, 4, 7}, WHITE); }
    const bool big = TextWidth(name.c_str(), 20) < 176; Text(name.c_str(), r.x + 61, r.y + (big ? 4 : 8), big ? 20 : 10, c);
    if (!touch) { Keycap("E", r.x + r.width - 22, r.y + 6); }
    Text(chest >= 0 ? "Abrir" : "Tomar", r.x + r.width - 8, r.y + (touch ? 8 : 24), 10, WHITE, Align::Right);
    Text(kind.c_str(), r.x + 61, r.y + 25, 10, ink::Dim); if (!note.empty()) Text(note.c_str(), r.x + 67 + TextWidth(kind.c_str()), r.y + 25, 10, ink::Gold);
    Wrapped(effect, {r.x + 61, r.y + 36, r.width - 66, 22}, 10, {232, 226, 250, 255});
}

void View::DrawHud(const Match& m, int me, Vector2 mouse, bool showScores) {
    if (OnBoard(m)) { DrawIntro(m, me); return; }
    if (m.intro > 0) DrawIntro(m, me);
    // Top centre: how many are left and what the zone is doing, or the score.
    const bool chaos = IsChaos(m.config.mode), test = m.config.mode == GameMode::Test, ladder = m.config.mode == GameMode::GunGame;
    std::string zone = ZoneText(m.zone), left = std::to_string(m.InPlay()) + " en pie";
    if (test) { left = "MODO DE PRUEBA"; zone = touch ? "+: panel" : "F1: panel"; }
    else if (!chaos) {
        const int s = std::max(0, static_cast<int>(std::ceil(m.TimeLimit() - m.time))), lead = m.Leader(), goal = ladder ? kLadder : kDeathmatchKills;
        left = TextFormat("%s   %d:%02d", ModeName(m.config.mode), s / 60, s % 60);
        zone = TextFormat("Tú %d / %d", me >= 0 ? m.fighters[me].kills : 0, goal);
        if (HasTeams(m.config.mode)) { zone = TextFormat("Rojos %d   -   %d Azules", m.TeamScore(0), m.TeamScore(1)); left = TextFormat("A %d kills   %d:%02d", m.TeamGoal(), s / 60, s % 60); }
        else if (lead >= 0 && lead != me) zone += TextFormat("    %s %d", Own(m.fighters[lead].name).c_str(), m.fighters[lead].kills); else if (lead == me && m.fighters[lead].kills) zone += "    ¡Vas ganando!";
    }
    const float tw = std::max(TextWidth(zone.c_str()), 96.0f) + 20;
    Panel({(kUiW - tw) * .5f, 5, tw, 31}, Dim(ink::Night, .8f), Dim(ink::Line, .8f));
    Text(left.c_str(), kUiW * .5f, 9, 10, ink::Gold, Align::Center);
    if (me >= 0 && m.fighters[me].active && !test) {  // my kills, always in sight
        const std::string mine = std::to_string(m.fighters[me].kills); const float w = TextWidth(mine.c_str(), 20) + 33, x = HasTeams(m.config.mode) ? kUiW * .5f - 110 - w : (kUiW - tw) * .5f - 6 - w, hot = countT_ / .9f, up = 3 * std::sin(std::min(1.0f, hot) * PI);
        Panel({x, 5 - up, w, 31}, Mix(Dim(ink::Night, .8f), {190, 34, 52, 255}, hot * .8f), Mix(Dim(ink::Line, .8f), ink::Gold, hot));
        DrawSkull({x + 14, 20 - up}, 1.1f + .4f * hot, WHITE, {196, 34, 52, 255}); Text(mine.c_str(), x + 26, 11 - up, 20, hot > 0 ? ink::Gold : WHITE);
    }
    if (HasTeams(m.config.mode)) {  // two big scores, one at each side
        for (int t = 0; t < 2; ++t) {
            const Color tc = kTeamColors[kTeamInk[t]]; const float x = kUiW * .5f + (t ? 52.0f : -104.0f); const bool mine = me >= 0 && m.fighters[me].active && m.fighters[me].team == t;
            Panel({x, 5, 52, 31}, Mix(ink::Night, tc, .45f), mine ? WHITE : tc);
            Text(std::to_string(m.TeamScore(t)).c_str(), x + 26, 5, 20, WHITE, Align::Center); Text(kTeamNames[t], x + 26, 24, 10, Mix(tc, WHITE, .5f), Align::Center);
        }
        const int a = m.TeamScore(0), b = m.TeamScore(1), us = me >= 0 ? m.fighters[me].team : 0; const bool ahead = us ? b > a : a > b;
        const bool alone = m.config.mode == GameMode::Duel;
        if (me >= 0 && !m.fighters[me].active) Text(a == b ? "Empatados" : TextFormat("Ganan los %s", kTeamNames[b > a]), kUiW * .5f, 21, 10, ink::Dim, Align::Center);
        else Text(a == b ? "Empatados" : ahead ? (alone ? "¡Vas ganando!" : "¡Van ganando!") : alone ? "Vas perdiendo" : "Van perdiendo", kUiW * .5f, 21, 10, a == b ? ink::Dim : ahead ? ink::Good : ink::Bad, Align::Center);
    } else
    Text(zone.c_str(), kUiW * .5f, 21, 10, m.zone.shrinking ? Color{224, 156, 255, 255} : ink::Dim, Align::Center);
    float ty = 39;
    if (chaos && me >= 0 && m.fighters[me].alive) { const bool spare = m.CanReturn(me); Text(spare ? "Te queda una vida extra" : "Última vida", kUiW * .5f, ty, 10, spare ? ink::Good : ink::Bad, Align::Center); ty += 12; }
    if (m.hazard.kind != HazardKind::None && m.hazard.left > 0 && banners_.empty()) DrawRectangleRec({kUiW * .5f - 80, ty - 2, 160, 14}, Dim(ink::Night, .75f));
    if (m.hazard.kind != HazardKind::None && m.hazard.left > 0 && banners_.empty()) Text(m.hazard.warn > 0 ? TextFormat("%s  %d", HazardName(m.hazard.kind), static_cast<int>(std::ceil(m.hazard.warn))) : HazardName(m.hazard.kind), kUiW * .5f, ty, 10, std::fmod(time_, .5f) < .3f ? Color{255, 140, 100, 255} : WHITE, Align::Center);
    // The boss in front of us.
    int boss = -1; float near = 330;
    for (int i = kContestants; i < kMaxFighters; ++i) if (m.fighters[i].active && m.fighters[i].alive && m.fighters[i].kind >= K_Brute) { const float d = Vector2Distance(m.fighters[i].Heart(), camera_) - (IsGiant(m.fighters[i].kind) ? 260 : 0); if (d < near) { near = d; boss = i; } }
    if (boss >= 0 && banners_.empty()) {
        const Fighter& b = m.fighters[boss]; const Color c = RarityColor(Creature(b.kind).reward);
        const float mid = kUiW * .5f + lean * 4 / 3;
        OutlinedText(b.name.c_str(), mid, 65, 10, c, Align::Center); Bar({mid - 90, 78, 180, 7}, b.hp / b.stats.maxHp, c);
    }

    DrawMinimap(m, me, {kUiW - 136, 7, 130, 62});
    if (!meter.empty()) { const float w = TextWidth(meter.c_str()) + 10, my = HasTeams(m.config.mode) ? 39.0f : 7.0f; DrawRectangleRec({kUiW - 140 - w, my, w, 14}, Dim(ink::Night, .7f)); Text(meter.c_str(), kUiW - 145, my + 2, 10, ink::Text, Align::Right); }
    linksBottom_ = 78; DrawLinks();
    float fy = linksBottom_;
    for (const Feed& f : feed_) {
        const float a = std::min(1.0f, f.life), vw = TextWidth(f.victim.c_str()), kw = TextWidth(f.killer.c_str()), w = vw + kw + 38;
        const float x = kUiW - 7 - w;
        DrawRectangleRec({x, fy, w, 14}, Dim(f.mine ? Color{92, 40, 72, 255} : ink::Night, .8f * a));
        Text(f.killer.c_str(), x + 4, fy + 2, 10, Dim(Mix(f.ka, WHITE, .25f), a));
        if (f.weapon >= 0) art_.DrawWeaponIcon(f.weapon, {x + kw + 6, fy + 1, 26, 12}, Dim(WHITE, a)); else Text("x", x + kw + 19, fy + 2, 10, Dim(ink::Dim, a), Align::Center);
        Text(f.victim.c_str(), x + kw + 34, fy + 2, 10, Dim(Mix(f.va, WHITE, .25f), a));
        fy += 16;
    }

    const bool found = !Around(m, me).empty();
    if (!banners_.empty()) {
        const Banner& b = banners_.front();
        const float a = std::min({1.0f, b.life * 3, (b.max - b.life) * 8}), y = (found ? 118 : 62) - (1 - a) * 8;
        const int size = TextWidth(b.title.c_str(), 20) < 400 ? 20 : 10;
        OutlinedText(b.title.c_str(), kUiW * .5f + lean * 4 / 3, y, size, Dim(b.color, a), Align::Center);
        OutlinedText(b.detail.c_str(), kUiW * .5f + lean * 4 / 3, y + 24, 10, Dim(WHITE, a), Align::Center);
    }
    DrawFound(m, me);
    if (me < 0) return;
    const Fighter& f = m.fighters[me];

    // Perks collected so far, combos first.
    float px = 7, py = 7;
    for (int c = 0; c < C_COUNT; ++c) if (f.stats.Has(static_cast<Combo>(c))) {
        const char* n = ComboInfo(c).name; const float w = TextWidth(n) + 8;
        if (px + w > 200) { px = 7; py += 15; }
        DrawRectangleRec({px, py, w, 13}, {120, 26, 98, 230}); DrawRectangleRec({px, py, w, 1}, {255, 150, 230, 255}); Text(n, px + 4, py + 2, 10, {255, 214, 246, 255}); px += w + 3;
    }
    if (px > 7) { px = 7; py += 17; }
    for (int p = 0; p < P_COUNT; ++p) if (f.perks[p]) {
        if (px > 180) { px = 7; py += 18; }
        const Color rc = RarityColor(PerkInfo(p).rarity);
        DrawRectangleRec({px, py, 16, 16}, Dim(ink::Night, .78f)); DrawRectangleRec({px, py + 15, 16, 1}, rc);
        art_.DrawPerkIcon(p, {px + 2, py + 2}, 1, WHITE, rc);
        if (f.perks[p] > 1) OutlinedText(std::to_string(f.perks[p]).c_str(), px + 16, py + 7, 10, ink::Gold, Align::Right);
        px += 18;
    }

    if (f.alive) {
        // Bottom left: health, shield and dashes.
        const float x = healthAt.x, y = healthAt.y;
        Panel({x, y, 172, 40}, Dim(ink::Night, .82f), Dim(ink::Line, .8f));
        Clip(static_cast<int>(x) + 3, static_cast<int>(y) + 3, 28, 34);
        art_.DrawCharacter(f.outfit, f.color, PoseIdle, {x + 16, y + 49}, false, WHITE, 2); EndScissorMode();
        const float hp = f.hp / f.stats.maxHp;
        Bar({x + 36, y + 7, 128, 11}, hp, hp > .5f ? Color{70, 200, 106, 255} : hp > .25f ? Color{240, 170, 50, 255} : Color{232, 62, 74, 255});
        Text(TextFormat("%d / %d", static_cast<int>(std::ceil(f.hp)), static_cast<int>(f.stats.maxHp)), x + 100, y + 8, 10, WHITE, Align::Center);
        Bar({x + 36, y + 20, 128, 10}, f.shieldBroken > 0 ? 1 - f.shieldBroken * f.stats.shieldRegen / 7 : f.shield / f.stats.shieldMax, f.shieldBroken > 0 ? Color{120, 116, 150, 255} : Color{74, 172, 246, 255});
        Text(f.shieldBroken > 0 ? TextFormat("Escudo roto: %.0f s", std::ceil(f.shieldBroken)) : TextFormat("Escudo %d / %d", static_cast<int>(std::ceil(f.shield)), static_cast<int>(f.stats.shieldMax)), x + 100, y + 20, 10, WHITE, Align::Center);
        for (int d = 0; d < f.stats.dashCharges; ++d) { const bool ready = d < f.body.dashes; const float fill = ready ? 1 : d == f.body.dashes ? 1 - f.body.dashCooldown / (kDashRefill * f.stats.dashCooldown) : 0; Bar({x + 36 + d * 26.0f, y + 33, 22, 3}, fill, ready ? ink::Gold : Color{150, 120, 60, 255}); }

        // Bottom right: weapons.
        const WeaponDef& w = Weapon(f.WeaponId()); const Color rc = RarityColor(w.rarity);
        const float wx = weaponAt.x, wy = weaponAt.y;
        Panel({wx, wy, 172, 40}, Dim(ink::Night, .82f), Dim(rc, .9f));
        art_.DrawWeaponIcon(f.WeaponId(), {wx + 4, wy + 4, 52, 32}, WHITE, f.outfit.skin);
        Text(w.name, wx + 60, wy + 6, 10, rc);
        const int mag = std::max(1, static_cast<int>(std::lround(w.mag * f.stats.mag)));
        if (f.reloadTime > 0) { Bar({wx + 60, wy + 26, 66, 5}, 1 - f.reloadTime / f.reloadTotal, ink::Gold); Text("Recargando", wx + 60, wy + 16, 10, ink::Dim); }
        else if (m.Dry(me, f.hand)) { Text("Sin balas", wx + 60, wy + 17, 10, ink::Bad); Text("cámbiala", wx + 60, wy + 27, 10, ink::Dim); }
        else { Text(std::to_string(f.ammo[f.hand]).c_str(), wx + 60, wy + 17, 20, f.ammo[f.hand] * 4 <= mag ? ink::Bad : WHITE); Text(m.EndlessAmmo(me, f.WeaponId()) ? TextFormat("/ %d", mag) : TextFormat("+ %d", f.reserve[f.hand]), wx + 64 + TextWidth(std::to_string(f.ammo[f.hand]).c_str(), 20), wy + 25, 10, ink::Dim); }
        const int other = f.weapons[1 - f.hand];
        DrawRectangleRec({wx + 130, wy + 15, 36, 20}, Dim(ink::Panel, .9f));
        if (other >= 0) { art_.DrawWeaponIcon(other, {wx + 131, wy + 16, 34, 18}, Dim(WHITE, m.Dry(me, 1 - f.hand) ? .35f : .75f), f.outfit.skin); if (m.Dry(me, 1 - f.hand)) Text("0", wx + 163, wy + 26, 10, ink::Bad, Align::Right); if (touch) Text("toca", wx + 148, wy + 5, 10, ink::Dim, Align::Center); else Keycap("Q", wx + 153, wy + 6); }
        // The extras, next to the weapons.
        if (!touch) for (int k = 0; k < kPockets; ++k) {
            const Rectangle b{wx - (kPockets - k) * 27.0f - 1, wy + 14, 25, 26}; const int item = f.items[k];
            Panel(b, Dim(ink::Night, .82f), item ? Dim(ItemInfo(item).main, .9f) : Dim(ink::Line, .7f));
            if (item) { art_.DrawItem(item, {b.x + 1.5f, b.y + 2}, 2, f.itemLock > 0 ? Color{150, 150, 160, 255} : WHITE); if (f.itemCount[k] > 1) OutlinedText(TextFormat("%d", f.itemCount[k]), b.x + 23, b.y + 16, 10, WHITE, Align::Right); }
            static constexpr const char* keys[] = {"Z", "X", "C"}; Keycap(keys[k], b.x + 6, b.y - 11);
        }
        // Powers that just arrived.
        for (size_t k = 0; k < gained_.size(); ++k) {
            const Gained& g = gained_[k]; const PerkDef& p = PerkInfo(g.perk); const Color pc = RarityColor(p.rarity);
            const float t = std::min({1.0f, g.life * 3, (3.4f - g.life) * 6}), wide = std::max({TextWidth(p.name) + 34, TextWidth(p.effect) + 34, 130.0f}), bx = kUiW * .5f - wide * .5f, by = (f.offers.empty() ? 270.0f : 180.0f) - k * 32 + (1 - t) * 14;
            if (t < .1f) continue;
            DrawRectangleRec({bx, by, wide, 28}, Dim(ink::Night, .86f * t)); DrawRectangleRec({bx, by, 2, 28}, Dim(pc, t));
            art_.DrawPerkIcon(g.perk, {bx + 7, by + 3}, 2, Dim(WHITE, t), Dim(pc, t)); Text(p.name, bx + 32, by + 4, 10, Dim(pc, t)); Text(p.effect, bx + 32, by + 16, 10, Dim(WHITE, t));
        }
        if (!f.offers.empty()) DrawOffers(m, f);
        else if (time_ < 14 && !touch) {
            std::vector<std::array<const char*, 2>> tips{{"WASD", "Mover"}, {"Espacio", "Saltar"}, {"Clic", "Disparar"}, {"Clic der.", "Escudo"}, {"E", "Tomar"}, {"Z X C", "Extras"}};
            if (f.stats.dashCharges) tips.insert(tips.begin() + 2, {"Shift", "Dash"});
            float total = 0; for (auto& t : tips) total += KeycapWidth(t[0]) + TextWidth(t[1]) + 14;
            float tx = (kUiW - total) * .5f; const float a = std::min(1.0f, 14 - time_);
            DrawRectangleRec({tx - 6, 293, total + 4, 19}, Dim(ink::Night, .7f * a));
            if (a > .5f) for (auto& t : tips) { Keycap(t[0], tx, 296); tx += KeycapWidth(t[0]) + 4; Text(t[1], tx, 298, 10); tx += TextWidth(t[1]) + 10; }
        }
        // Crosshair opens with the spread of the weapon.
        const float gap = 4 + w.spread * f.stats.spread * 26 + (f.muzzle > 0 ? 3 : 0);
        for (int k = 0; k < 2; ++k) { const Color c = k ? WHITE : Color{12, 9, 24, 255}; const float t = k ? 1.0f : 3.0f, o = (t - 1) * .5f, l = 5 + o * 2;
            DrawRectangleRec({mouse.x - gap - 5 - o, mouse.y - o, l, t}, c); DrawRectangleRec({mouse.x + gap - o, mouse.y - o, l, t}, c); DrawRectangleRec({mouse.x - o, mouse.y - gap - 5 - o, t, l}, c); DrawRectangleRec({mouse.x - o, mouse.y + gap - o, t, l}, c); }
        // Four strokes when a shot lands, and bigger and red when it was the last one.
        if (!touch && (hitT_ > 0 || killT_ > 0)) {
            const bool kill = killT_ > 0; const float t = kill ? killT_ / .7f : hitT_ / .16f, from = kill ? 7 + 9 * (1 - t) * (1 - t) : 5, to = from + (kill ? 9 : 4);
            for (int pass = 0; pass < 2; ++pass) for (const Vector2 d : {Vector2{-.7f, -.7f}, {.7f, -.7f}, {-.7f, .7f}, {.7f, .7f}})
                DrawLineEx({mouse.x + d.x * (from - !pass), mouse.y + d.y * (from - !pass)}, {mouse.x + d.x * (to + !pass), mouse.y + d.y * (to + !pass)}, (kill ? 2.5f : 1.5f) + (pass ? 0 : 2), Dim(pass ? kill ? Color{255, 70, 78, 255} : WHITE : Color{12, 9, 24, 255}, std::min(1.0f, t * 2)));
        }
    } else if (f.active && !m.over) {
        if (f.respawn > 0) {
            OutlinedText("TE ELIMINARON", kUiW * .5f, 142, 20, ink::Bad, Align::Center);
            OutlinedText(TextFormat(m.PickWeapons() ? (touch ? "Regresas en %d. Con + cambias tus armas" : "Regresas en %d. Con B cambias tus armas") : IsChaos(m.config.mode) ? "Regresas en %d. Era tu única vida extra" : "Regresas en %d. Conservas tus mejoras", static_cast<int>(std::ceil(f.respawn))), kUiW * .5f, 168, 10, WHITE, Align::Center);
            if (!f.offers.empty()) DrawOffers(m, f);
        } else {
            Panel({kUiW * .5f - 130, 306, 260, 40}, Dim(ink::Night, .85f));
            Text(TextFormat("Quedaste en el lugar %d", f.place), kUiW * .5f, 311, 10, ink::Gold, Align::Center);
            if (watching >= 0) Text(TextFormat(touch ? "Viendo a %s   (toca a un lado para cambiar)" : "Viendo a %s   (A / D para cambiar)", Own(m.fighters[watching].name).c_str()), kUiW * .5f, 326, 10, WHITE, Align::Center);
        }
    }
    if (showScores) {
        if (f.active) DrawStats(f, 478, 80);
        std::vector<int> order; for (int i = 0; i < kContestants; ++i) if (m.fighters[i].active) order.push_back(i);
        std::sort(order.begin(), order.end(), [&](int a, int b) { return m.fighters[a].kills != m.fighters[b].kills ? m.fighters[a].kills > m.fighters[b].kills : m.fighters[a].damageDone > m.fighters[b].damageDone; });
        // The best ones, and always the person who is looking.
        const size_t all = order.size(), rows = 17;
        const int mine = static_cast<int>(std::find(order.begin(), order.end(), me) - order.begin());
        if (all > rows) { if (mine >= static_cast<int>(rows)) order[rows - 1] = me; order.resize(rows); }
        const float h = 34 + order.size() * 17.0f, y = (kUiH - h) * .5f; Panel({170, y, 300, h}, Dim(ink::Panel, .96f));
        Text(all > rows ? TextFormat("LOS MEJORES DE %d", static_cast<int>(all)) : "LUCHADOR", 204, y + 9, 10, ink::Dim); Text("KILLS", 380, y + 9, 10, ink::Dim, Align::Right); Text("DAÑO", 456, y + 9, 10, ink::Dim, Align::Right);
        for (size_t k = 0; k < order.size(); ++k) { const Fighter& o = m.fighters[order[k]]; const float ry = y + 24 + k * 17; const bool in = o.alive || o.respawn > 0;
            if (order[k] == me) { DrawRectangleRec({174, ry - 1, 292, 16}, Dim(ink::Gold, .22f)); if (mine > static_cast<int>(k)) Text(TextFormat("%d.", mine + 1), 184, ry + 2, 10, ink::Gold, Align::Right); }
            Clip(178, static_cast<int>(ry) - 1, 24, 15); art_.DrawCharacter(o.outfit, o.color, 0, {190, ry + 21}, false, in ? WHITE : Dim(WHITE, .35f)); EndScissorMode();
            const Color c = HasTeams(m.config.mode) ? Mix(TeamColor(o), WHITE, .45f) : in ? ink::Text : Color{112, 104, 140, 255}; Named(o.name.c_str(), true, 204, ry + 2, 10, c); Text(TextFormat("%d", o.kills), 380, ry + 2, 10, c, Align::Right); Text(TextFormat("%d", static_cast<int>(o.damageDone)), 456, ry + 2, 10, c, Align::Right); }
    }
}
}  // namespace ac::royale

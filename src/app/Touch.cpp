#include "app/Touch.h"

#include "core/Settings.h"
#include "raymath.h"
#include "royale/Ui.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace ac::app {
using namespace royale;
namespace {
constexpr float kStick = 44, kH = 360;
struct Shape { const char *name, *key; float w, h; };  // round controls use w as the radius
constexpr Shape kShapes[TouchPad::Count] = {
    {"Caminar", "caminar", kStick, 0}, {"Apuntar y disparar", "apuntar", kStick, 0}, {"Escudo", "escudo", 108, 50}, {"Saltar (gatillo)", "gatillo", 108, 50},
    {"Saltar", "saltar", 27, 0}, {"Dash", "dash", 21, 0}, {"Abrir o tomar", "usar", 20, 0}, {"Recargar", "recargar", 15, 0}, {"Extra 1", "extra1", 17, 0}, {"Extra 2", "extra2", 17, 0}, {"Extra 3", "extra3", 17, 0}, {"Pausa", "pausa", 13, 0},
    {"Tabla", "tabla", 13, 0}, {"Panel", "panel", 13, 0}, {"Chat", "chat", 13, 0}, {"Tu vida", "vida", 172, 40}, {"Tu arma", "arma", 172, 40}};
Color Tint(Color c, float a) { c.a = static_cast<unsigned char>(c.a * std::clamp(a, 0.0f, 1.0f)); return c; }
// A circle made of rows, to match the pixel art.
void Disc(Vector2 c, float r, Color color) {
    for (float y = -r; y < r; y += 1) { const float w = std::floor(std::sqrt(std::max(0.0f, r * r - (y + .5f) * (y + .5f)))); if (w > 0) DrawRectangleRec({std::floor(c.x) - w, std::floor(c.y + y), w * 2, 1}, color); }
}
void Ring(Vector2 c, float r, float thick, Color color) {
    for (float y = -r; y < r; y += 1) {
        const float w = std::floor(std::sqrt(std::max(0.0f, r * r - (y + .5f) * (y + .5f)))), in = r - thick, v = std::floor(std::sqrt(std::max(0.0f, in * in - (y + .5f) * (y + .5f))));
        const float x = std::floor(c.x), yy = std::floor(c.y + y);
        if (w > v) { DrawRectangleRec({x - w, yy, w - v, 1}, color); DrawRectangleRec({x + v, yy, w - v, 1}, color); }
    }
}
}  // namespace

const char* TouchPad::Name(int control) { return control >= 0 && control < Count ? kShapes[control].name : ""; }

void TouchPad::Reset() {
    using A = Anchor;
    places = {{{A::Left, 80, 266, 1}, {A::Right, 80, 266, 1}, {A::Left, 62, 96, 1}, {A::Right, 62, 100, 1}, {A::Right, 66, 176, 1}, {A::Right, 126, 200, 1}, {A::Right, 152, 246, 1},
        {A::Right, 150, 288, 1}, {A::Right, 124, 150, 1}, {A::Right, 164, 164, 1}, {A::Right, 180, 204, 1}, {A::Center, -132, 18, 1}, {A::Center, 80, 18, 1}, {A::Center, -100, 18, 1}, {A::Center, 112, 18, 1}, {A::Center, -92, 334, 1}, {A::Center, 92, 334, 1}}};
    opacity = .6f; assist = true; lefty = stickJump = false; selected = -1;
}

Vector2 TouchPad::Center(int control, float width) const {
    const Place& p = places[control];
    float x = p.anchor == Anchor::Left ? p.x : p.anchor == Anchor::Right ? width - p.x : width * .5f + p.x;
    if (lefty && control < Pause) x = width - x;  // the hands change, the information stays
    return {x, p.y};
}
float TouchPad::Radius(int control) const { return kShapes[control].w * places[control].size; }
Rectangle TouchPad::Box(int control, float width) const {
    const Vector2 c = Center(control, width);
    if (!Wide(control)) { const float r = Radius(control); return {c.x - r, c.y - r, r * 2, r * 2}; }
    const float s = control >= Health ? 1 : places[control].size, w = kShapes[control].w * s, h = kShapes[control].h * s;
    return {c.x - w * .5f, c.y - h * .5f, w, h};
}

bool TouchPad::Shown(int control, const Context& c) const {
    switch (control) {
        case Dash: return c.dash && !c.dead;
        case Use: return c.use && !c.dead;
        case Extra1: case Extra2: case Extra3: return c.extras[static_cast<size_t>(control - Extra1)] > 0 && !c.dead;
        case Panel: return c.panel;
        case Chat: return c.chat;
        case Pause: case Scores: return true;
        case Health: return false;  // only to look at
        default: return !c.dead;
    }
}

int TouchPad::Pick(Vector2 at, float width, const Context& context) const {
    int best = -1; float score = 1;
    for (int c = 0; c < Count; ++c) {
        if (!Shown(c, context)) continue;
        float d;
        if (Wide(c)) {
            const Rectangle r = Box(c, width); const float room = c == Weapon ? 0 : 12;
            // A trigger also takes everything between it and its edge of the screen.
            const bool left = r.x + r.width * .5f < width * .5f; const float x0 = c == Weapon ? r.x : left ? 0 : r.x - room, x1 = c == Weapon ? r.x + r.width : left ? r.x + r.width + room : width;
            d = at.x >= x0 && at.x <= x1 && at.y >= r.y - room && at.y <= r.y + r.height + room ? .5f : 2;
        } else d = Vector2Distance(at, Center(c, width)) / (Radius(c) + (c == Move || c == Aim ? 14 : 8));
        if (d < score) { score = d; best = c; }
    }
    if (best >= 0) return best;
    // The sticks appear wherever the thumb lands on the lower outer side.
    if (!context.dead && at.y > 150) for (int c : {Move, Aim}) { const float x = Center(c, width).x; if (std::fabs(at.x - x) < 92 && (x < width * .5f) == (at.x < width * .5f)) return c; }
    return -1;
}

TouchPad::State TouchPad::Update(const std::vector<Finger>& fingers, float width, const Context& context, float dt) {
    State s; quickT_ = std::max(0.0f, quickT_ - dt);
    active_ = {}; moveKnob_ = aimKnob_ = {}; moveBase_ = Center(Move, width); aimBase_ = Center(Aim, width);
    // Fingers that left the screen.
    for (size_t i = 0; i < held_.size();) {
        if (std::any_of(fingers.begin(), fingers.end(), [&](const Finger& f) { return f.id == held_[i].id; })) { ++i; continue; }
        if (held_[i].control == Aim && held_[i].time < .22f && Vector2Distance(held_[i].start, held_[i].at) < 9) quickT_ = .16f;
        held_.erase(held_.begin() + static_cast<long>(i));
    }
    for (const Finger& f : fingers) {
        auto it = std::find_if(held_.begin(), held_.end(), [&](const Held& h) { return h.id == f.id; });
        const bool fresh = it == held_.end();
        if (fresh) {
            int c = -1;
            if (context.playing && !CheckCollisionPointRec(f.at, context.covered)) {
                for (size_t k = 0; k < context.cards.size(); ++k) if (CheckCollisionPointRec(f.at, context.cards[k])) { s.card = static_cast<int>(k); break; }
                if (s.card < 0) c = Pick(f.at, width, context);
            }
            if ((c == Move || c == Aim) && std::any_of(held_.begin(), held_.end(), [c](const Held& h) { return h.control == c; })) c = -1;
            Vector2 start = f.at;
            if (c == Move || c == Aim) start = Vector2Distance(f.at, Center(c, width)) < Radius(c) * .8f ? Center(c, width) : f.at;
            held_.push_back({f.id, c, start, f.at, 0}); it = held_.end() - 1;
        }
        it->at = f.at; it->time += dt;
        const int c = it->control;
        if (c < 0) { if (!s.free) { s.free = true; s.freePressed = fresh && s.card < 0; s.freeAt = f.at; s.freeTime = it->time; } continue; }
        active_[c] = true;
        if (c == Move || c == Aim) {
            const float r = Radius(c); Vector2 d = Vector2Subtract(f.at, it->start); const float len = Vector2Length(d);
            if (len > r * 1.25f) { it->start = Vector2Add(it->start, Vector2Scale(d, 1 - r * 1.25f / len)); d = Vector2Subtract(f.at, it->start); }  // the base follows the thumb
            const float n = Vector2Length(d) / r; const Vector2 v = n > 1 ? Vector2Scale(d, 1 / (r * n)) : Vector2Scale(d, 1 / r);
            (c == Move ? moveKnob_ : aimKnob_) = v; (c == Move ? moveBase_ : aimBase_) = it->start;
            if (c == Move) {
                if (std::fabs(v.x) > .2f) s.move.x = std::clamp((std::fabs(v.x) - .2f) / .5f, .35f, 1.0f) * (v.x > 0 ? 1.0f : -1.0f);
                s.down = v.y > .62f && std::fabs(v.x) < .55f; if (stickJump && v.y < -.55f) s.jump = true;
            } else if (n > .22f) { s.aiming = true; s.aim = Vector2Normalize(v); s.fire = n > .72f; }
        }
        s.jump |= c == Jump || c == JumpTrigger; s.shield |= c == Shield; s.dash |= c == Dash; s.scores |= c == Scores;
        if (fresh && c >= Extra1 && c <= Extra3) s.extra = c - Extra1;
        if (fresh) { s.use |= c == Use; s.reload |= c == Reload; s.swap |= c == Weapon; s.pause |= c == Pause; s.panel |= c == Panel; s.chat |= c == Chat; }
    }
    if (quickT_ > 0 && !s.aiming) s.quick = s.fire = true;
    return s;
}

void TouchPad::Round(int control, float width, bool held, Color color, const char* label) const {
    const Vector2 c = Center(control, width); const float r = Radius(control), a = opacity * (held ? 1.35f : 1);
    Disc(c, r, Tint({17, 14, 34, 255}, a * .7f)); Ring(c, r, 2, Tint(held ? WHITE : color, a)); if (held) Disc(c, r - 3, Tint(color, a * .5f));
    Text(label, c.x, c.y - 5, 10, Tint(WHITE, std::min(1.0f, a + .3f)), Align::Center);
}

void TouchPad::Draw(float width, const Context& context) const {
    if (!context.playing) return;
    const float a = opacity;
    for (int c : {Move, Aim}) {
        if (!Shown(c, context)) continue;
        const Vector2 base = c == Move ? moveBase_ : aimBase_, knob = Vector2Add(base, Vector2Scale(c == Move ? moveKnob_ : aimKnob_, Radius(c) * .72f)); const float r = Radius(c);
        const Color color = c == Move ? Color{140, 200, 255, 255} : Color{255, 150, 110, 255};
        Disc(base, r, Tint({17, 14, 34, 255}, a * .5f)); Ring(base, r, 2, Tint(color, a));
        if (c == Aim) Ring(base, r * .72f, 1, Tint(color, a * .6f));  // past this line it shoots
        Disc(knob, r * .42f, Tint(color, active_[c] ? std::min(1.0f, a + .35f) : a)); Disc({knob.x - r * .1f, knob.y - r * .12f}, r * .16f, Tint(WHITE, a * .5f));
    }
    for (int c : {Shield, JumpTrigger}) {
        if (!Shown(c, context)) continue;
        const Rectangle r = Box(c, width); const bool on = active_[c]; const Color color = c == Shield ? Color{98, 196, 255, 255} : Color{120, 230, 150, 255};
        const float push = on ? 2.0f : 0.0f;
        DrawRectangleRec({r.x + 2, r.y + push, r.width - 4, r.height}, Tint({17, 14, 34, 255}, a * .8f)); DrawRectangleRec({r.x, r.y + 2 + push, r.width, r.height - 4}, Tint({17, 14, 34, 255}, a * .5f));
        DrawRectangleRec({r.x + 2, r.y + push, r.width - 4, on ? r.height : 3}, Tint(color, on ? a * .6f : a + .2f));
        Text(c == Shield ? "ESCUDO" : "SALTO", r.x + r.width * .5f, r.y + r.height * .5f - 4 + push, 10, Tint(WHITE, std::min(1.0f, a + .3f)), Align::Center);
    }
    if (Shown(Jump, context)) Round(Jump, width, active_[Jump], {120, 230, 150, 255}, "SALTO");
    if (Shown(Dash, context)) {
        Round(Dash, width, active_[Dash], context.dashes ? ink::Gold : Color{120, 110, 90, 255}, "DASH");
        const Vector2 c = Center(Dash, width); const float w = Radius(Dash) * 1.1f;
        DrawRectangleRec({c.x - w * .5f, c.y + 8, w, 2}, Tint(BLACK, a)); DrawRectangleRec({c.x - w * .5f, c.y + 8, w * (context.dashes ? 1 : std::clamp(context.dashFill, 0.0f, 1.0f)), 2}, Tint(ink::Gold, a + .3f));
    }
    if (Shown(Use, context)) Round(Use, width, active_[Use], ink::Gold, context.chest ? "ABRIR" : "TOMAR");
    if (Shown(Reload, context)) Round(Reload, width, active_[Reload], {200, 190, 230, 255}, "R");
    for (int k = 0; k < 3; ++k) if (Shown(Extra1 + k, context)) {
        const int control = Extra1 + k; const Vector2 c = Center(control, width); const float r = Radius(control);
        Round(control, width, active_[static_cast<size_t>(control)], {190, 150, 255, 255}, context.paint ? "" : k == 0 ? "1" : k == 1 ? "2" : "3");
        if (context.paint) context.paint(k, c, r);
        if (context.extras[static_cast<size_t>(k)] > 1) OutlinedText(TextFormat("%d", context.extras[static_cast<size_t>(k)]), c.x + r - 1, c.y + r - 11, 10, WHITE, Align::Right);
    }
    Round(Pause, width, active_[Pause], {200, 190, 230, 255}, "II");
    Round(Scores, width, active_[Scores], {200, 190, 230, 255}, "#");
    if (Shown(Panel, context)) Round(Panel, width, active_[Panel], ink::Gold, "+");
    if (Shown(Chat, context)) Round(Chat, width, active_[Chat], {120, 220, 255, 255}, "...");
}

void TouchPad::Edit(Vector2 at, bool pressed, bool down, float width) {
    if (pressed) {
        int best = -1; float score = 1e9f;
        for (int c = 0; c < Count; ++c) {
            const Rectangle r = Box(c, width);
            if (!CheckCollisionPointRec(at, {r.x - 6, r.y - 6, r.width + 12, r.height + 12})) continue;
            if (const float d = Vector2Distance(at, Center(c, width)); d < score) { score = d; best = c; }
        }
        selected = best; if (best >= 0) grab_ = Vector2Subtract(Center(best, width), at);
    }
    if (!down || selected < 0) return;
    Place& p = places[selected]; const Rectangle r = Box(selected, width);
    float x = std::clamp(at.x + grab_.x, r.width * .5f, width - r.width * .5f);
    // The panels with information live on the picture, not on the bars beside it.
    if (selected >= Health) x = std::clamp(x, width * .5f - 320 + r.width * .5f, width * .5f + 320 - r.width * .5f);
    const float y = std::clamp(at.y + grab_.y, r.height * .5f, kH - r.height * .5f);
    if (lefty && selected < Pause) x = width - x;
    // Keep the distance to the nearest side: the layout then fits any phone.
    p.anchor = selected >= Pause ? Anchor::Center : x < width * .4f ? Anchor::Left : x > width * .6f ? Anchor::Right : Anchor::Center;
    p.x = p.anchor == Anchor::Left ? x : p.anchor == Anchor::Right ? width - x : x - width * .5f; p.y = y;
}

void TouchPad::DrawEditor(float width) const {
    Context all; all.dash = all.use = all.chest = all.panel = all.chat = true; all.dashes = 1; all.extras = {1, 1, 1};
    TouchPad still = *this; still.moveBase_ = Center(Move, width); still.aimBase_ = Center(Aim, width); still.moveKnob_ = still.aimKnob_ = {}; still.active_ = {};
    still.Draw(width, all);
    for (int c : {Health, Weapon}) { const Rectangle r = Box(c, width); DrawRectangleRec(r, Tint(ink::Panel, .85f)); DrawRectangleLinesEx(r, 1, ink::Line); Text(Name(c), r.x + r.width * .5f, r.y + 15, 10, ink::Dim, Align::Center); }
    if (selected >= 0) { const Rectangle r = Box(selected, width); DrawRectangleLinesEx({r.x - 4, r.y - 4, r.width + 8, r.height + 8}, 1, ink::Gold); }
}

void TouchPad::Load() {
    std::ifstream in(UserDataDir() / "controles.txt"); std::string line;
    while (std::getline(in, line)) {
        std::istringstream s(line); std::string key; s >> key;
        if (key == "opciones") { float o; int a, l, j; if (s >> o >> a >> l >> j && std::isfinite(o)) { opacity = std::clamp(o, .2f, 1.0f); assist = a != 0; lefty = l != 0; stickJump = j != 0; } continue; }
        for (int c = 0; c < Count; ++c) if (key == kShapes[c].key) {
            int anchor; Place p{};
            if (s >> anchor >> p.x >> p.y >> p.size && anchor >= 0 && anchor <= 2 && std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.size))
                places[c] = {static_cast<Anchor>(anchor), std::clamp(p.x, -400.0f, 500.0f), std::clamp(p.y, 8.0f, 352.0f), std::clamp(p.size, .6f, 1.8f)};
        }
    }
}
bool TouchPad::Save() const {
    std::ofstream out(UserDataDir() / "controles.txt");
    out << "opciones " << opacity << ' ' << assist << ' ' << lefty << ' ' << stickJump << '\n';
    for (int c = 0; c < Count; ++c) out << kShapes[c].key << ' ' << static_cast<int>(places[c].anchor) << ' ' << places[c].x << ' ' << places[c].y << ' ' << places[c].size << '\n';
    return static_cast<bool>(out);
}
}  // namespace ac::app

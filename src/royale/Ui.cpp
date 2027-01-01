#include "royale/Ui.h"
#include "royale/Lang.h"
#include "core/Keyboard.h"
#include <algorithm>
#include <cmath>
#include <cstring>
namespace ac::royale {
namespace {
float Spacing(int size) { return static_cast<float>(size / 10); }
// The letters of raylib with the ones people confused drawn again: S against 5,
// Z against 2, B against 8, O against 0, and I, l and 1.
struct Glyph { int code; const char* rows; };
constexpr Glyph kRedrawn[] = {
    {'S', "......|.#####|#.....|#.....|.####.|.....#|.....#|#####.|......|......"},
    {'5', ".....|#####|#....|####.|....#|....#|#...#|.###.|.....|....."},
    {'2', ".....|.###.|#...#|....#|...#.|..#..|.#...|#####|.....|....."},
    {'8', ".....|.###.|#...#|#...#|.###.|#...#|#...#|.###.|.....|....."},
    {'O', "......|.####.|#....#|#....#|#....#|#....#|#....#|.####.|......|......"},
    {'0', ".....|.###.|#...#|#..##|#.#.#|##..#|#...#|.###.|.....|....."},
    {'6', ".....|..##.|.#...|#....|####.|#...#|#...#|.###.|.....|....."},
    {'9', ".....|.###.|#...#|#...#|.####|....#|...#.|.##..|.....|....."},
    {'3', ".....|####.|....#|....#|.###.|....#|....#|####.|.....|....."},
};
// Twice the dots of a letter, with its curves rounded: a corner takes the
// value of the two neighbours that agree.
template <class At> bool DoubledDot(const At& at, int x, int y) {
    const int a = x / 2, b = y / 2; const bool right = x % 2, low = y % 2;
    const bool side = at(a + (right ? 1 : -1), b), away = at(a - (right ? 1 : -1), b), close = at(a, b + (low ? 1 : -1)), under = at(a, b - (low ? 1 : -1));
    return side == close && side != away && close != under ? side : at(a, b);
}
const Font& Letters() {
    static Font font{};
    if (font.texture.id && IsTextureValid(font.texture)) return font;
    const Font base = GetFontDefault();
    if (!base.glyphCount) return font = base;
    font = base; font.recs = static_cast<Rectangle*>(MemAlloc(sizeof(Rectangle) * static_cast<unsigned>(base.glyphCount)));
    font.glyphs = static_cast<GlyphInfo*>(MemAlloc(sizeof(GlyphInfo) * static_cast<unsigned>(base.glyphCount))); font.baseSize = base.baseSize * 2;
    Image sheet = GenImageColor(512, 512, BLANK); int x = 1, y = 1;
    for (int i = 0; i < base.glyphCount; ++i) {
        const char* rows = nullptr; for (const Glyph& g : kRedrawn) if (g.code == base.glyphs[i].value) rows = g.rows;
        const int w = rows ? static_cast<int>(std::strchr(rows, '|') - rows) : static_cast<int>(base.recs[i].width), h = static_cast<int>(base.recs[i].height);
        if (x + w * 2 + 1 >= 512) { x = 1; y += h * 2 + 2; }
        const bool stem = base.glyphs[i].value < 128 && std::strchr("BDEFHKLMNPR[", base.glyphs[i].value);  // a D keeps its square back, or it reads as an O
        const auto at = [&](int a, int b) { return a >= 0 && b >= 0 && a < w && b < h && (rows ? rows[b * (w + 1) + a] == '#' : GetImageColor(base.glyphs[i].image, a, b).a > 100); };
        for (int b = 0; b < h * 2; ++b) for (int a = 0; a < w * 2; ++a) if (stem && a < w ? at(a / 2, b / 2) : DoubledDot(at, a, b)) ImageDrawPixel(&sheet, x + a, y + b, WHITE);
        font.glyphs[i] = base.glyphs[i]; font.glyphs[i].offsetX *= 2; font.glyphs[i].offsetY *= 2; font.glyphs[i].advanceX *= 2;
        font.recs[i] = {static_cast<float>(x), static_cast<float>(y), w * 2.0f, h * 2.0f}; x += w * 2 + 2;
    }
    font.texture = LoadTextureFromImage(sheet); UnloadImage(sheet); SetTextureFilter(font.texture, TEXTURE_FILTER_POINT);
    return font;
}
// The Chinese or Japanese letters, drawn once on their own sheet.
struct AsianSheet { Texture2D texture{}; std::vector<Rectangle> places; int language{-1}, count{0}; };
const AsianSheet& Asian() {
    static AsianSheet sheet;
    if (sheet.language == CurrentLanguage() && sheet.count == LetterCount() && IsTextureValid(sheet.texture)) return sheet;
    if (sheet.texture.id && IsTextureValid(sheet.texture)) UnloadTexture(sheet.texture);
    sheet.language = CurrentLanguage(); sheet.count = LetterCount(); sheet.places.assign(static_cast<size_t>(sheet.count), {});
    const int side = sheet.count > 3400 ? 2048 : 1536; Image img = GenImageColor(side, side, {255, 255, 255, 0}); ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_GRAY_ALPHA); unsigned char* dots = static_cast<unsigned char*>(img.data);
    for (int i = 0, x = 1, y = 1; i < sheet.count; ++i) {
        int code = 0; const Letter& l = LetterAt(i, code); if (x + l.width * 2 + 1 >= side) { x = 1; y += 25; } if (y + 24 >= side) break;
        const int h = std::min<int>(l.height, 12); const auto at = [&](int a, int b) { return a >= 0 && b >= 0 && a < l.width && b < h && (l.rows[b] >> (15 - a) & 1); };
        for (int b = 0; b < h * 2; ++b) for (int a = 0; a < l.width * 2; ++a) if (DoubledDot(at, a, b)) dots[((y + b) * side + x + a) * 2 + 1] = 255;
        sheet.places[static_cast<size_t>(i)] = {static_cast<float>(x), static_cast<float>(y), l.width * 2.0f, l.height * 2.0f}; x += l.width * 2 + 1;
    }
    sheet.texture = LoadTextureFromImage(img); UnloadImage(img); SetTextureFilter(sheet.texture, TEXTURE_FILTER_POINT);
    return sheet;
}
// Goes letter by letter, each one from the sheet that has it. Returns the width.
float Mixed(const char* text, float x, float y, int size, Color c, bool draw) {
    const Font& latin = Letters(); const float k = static_cast<float>(size) / 10, from = x, gap = Spacing(size); int first = 0;
    const Letter* const base = LetterCount() ? &LetterAt(0, first) : nullptr;
    for (int i = 0, n = 0; text[i]; i += std::max(1, n)) {
        const int code = GetCodepointNext(text + i, &n);
        if (const Letter* l = code > 255 ? FindLetter(code) : nullptr) {
            if (draw && l->width) { const AsianSheet& sheet = Asian(); const Rectangle from_ = sheet.places[static_cast<size_t>(l - base)]; DrawTexturePro(sheet.texture, from_, {x, y + l->top * k, from_.width * k * .5f, from_.height * k * .5f}, {}, 0, c); }
            x += l->advance * k;
        } else { const int g = GetGlyphIndex(latin, code); if (draw && code != ' ') DrawTextCodepoint(latin, code, {x, y}, static_cast<float>(size), c); x += (latin.glyphs[g].advanceX ? static_cast<float>(latin.glyphs[g].advanceX) : latin.recs[g].width) * k * .5f + gap; }
    }
    return std::max(0.0f, x - from - gap);
}
void Raw(const char* text, float x, float y, int size, Color c) { if (AsianLetters()) Mixed(text, Snap(x), Snap(y), size, c, true); else DrawTextEx(Letters(), text, {Snap(x), Snap(y)}, static_cast<float>(size), Spacing(size), c); }
float RawWidth(const char* text, int size) { return AsianLetters() ? Mixed(text, 0, 0, size, WHITE, false) : MeasureTextEx(Letters(), text, static_cast<float>(size), Spacing(size)).x; }
Color Lighter(Color c, float t) { return {static_cast<unsigned char>(c.r + (255 - c.r) * t), static_cast<unsigned char>(c.g + (255 - c.g) * t), static_cast<unsigned char>(c.b + (255 - c.b) * t), c.a}; }
float Aligned(const char* text, float x, int size, Align a) { return a == Align::Left ? x : x - RawWidth(text, size) * (a == Align::Center ? .5f : 1.0f); }
void Shadowed(const char* text, float x, float y, int size, Color color, Align align) {
    x = Aligned(text, x, size, align);
    Raw(text, x + size / 10, y + size / 10, size, ColorAlpha({10, 6, 22, 255}, .7f * color.a / 255.0f));
    Raw(text, x, y, size, color);
}
// Chinese and Japanese have no spaces: a line can end after any letter, but
// does not begin with a closing mark.
bool Wide(int code) { return code >= 0x2E80; }
bool Closing(int code) { for (int c : {0x3001, 0x3002, 0xFF01, 0xFF0C, 0xFF1A, 0xFF1B, 0xFF1F, 0xFF09, 0x300D, 0x30FC, 0x3063, 0x30C3, 0x3083, 0x3085, 0x3087, 0x30E3, 0x30E5, 0x30E7}) if (c == code) return true; return false; }
size_t Utf8Pop(std::string& s) { size_t n = 0; while (!s.empty()) { const unsigned char c = static_cast<unsigned char>(s.back()); s.pop_back(); ++n; if ((c & 0xC0) != 0x80) break; } return n; }
}
std::string TidyCode(const std::string& text) {
    std::string clean;
    for (char c : text) {
        if (c == '.' || c == ':') return text;
        if (c != '-' && c != ' ') clean += c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c;
    }
    if (clean.size() > 8) return text;
    return clean.size() > 4 ? clean.substr(0, 4) + "-" + clean.substr(4) : clean;
}
float TextWidth(const char* text, int size) { return RawWidth(Tr(text), size); }
void Text(const char* text, float x, float y, int size, Color color, Align align) { Shadowed(Tr(text), x, y, size, color, align); }
void Named(const char* text, bool person, float x, float y, int size, Color color, Align align) { if (!person || !std::strcmp(text, "Jugador")) return Text(text, x, y, size, color, align); Shadowed(text, x, y, size, color, align); }
void PlainText(const char* text, float x, float y, int size, Color color) { Raw(text, x, y, size, color); }
float PlainWidth(const char* text, int size) { return RawWidth(text, size); }
void OutlinedText(const char* text, float x, float y, int size, Color color, Align align, Color outline) {
    text = Tr(text); x = Aligned(text, x, size, align);
    outline.a = color.a;
    const float o = static_cast<float>(std::max(1, size / 20));
    for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) if (dx || dy) Raw(text, x + dx * o, y + dy * o, size, outline);
    Raw(text, x, y, size, color);
}
void Title(const char* text, float x, float y, int size, Align align, Color top, Color bottom) {
    text = Tr(text); x = std::floor(Aligned(text, x, size, align));
    const int o = std::max(1, size / 10);
    for (int d = 0; d <= o + 1; ++d) for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) Raw(text, x + dx * o, y + dy * o + d, size, {20, 10, 34, 255});
    Raw(text, x, y + o * .5f, size, {150, 58, 44, 255});
    const int w = static_cast<int>(RawWidth(text, size)) + 4;
    // The cut falls inside the letters, giving a polished metal look.
    Clip(static_cast<int>(x) - 2, static_cast<int>(y) - 2, w, static_cast<int>(size * .46f) + 2); Raw(text, x, y, size, top); EndScissorMode();
    Clip(static_cast<int>(x) - 2, static_cast<int>(y + size * .46f), w, size); Raw(text, x, y, size, bottom); EndScissorMode();
}
float Wrapped(const std::string& spanish, Rectangle box, int size, Color color, Align align) {
    const std::string text = Tr(spanish); std::string line; float y = box.y; size_t i = 0;
    const float x = align == Align::Left ? box.x : align == Align::Center ? box.x + box.width * .5f : box.x + box.width;
    auto flush = [&] { Shadowed(line.c_str(), x, y, size, color, align); y += size + size * .2f; line.clear(); };
    bool spaced = false;
    while (i < text.size()) {
        if (text[i] == ' ') { spaced = true; ++i; continue; }
        size_t end = i; int n = 0;
        do { const int code = GetCodepointNext(text.c_str() + end, &n); end += static_cast<size_t>(std::max(1, n)); if (Wide(code) && end < text.size() && !Closing(GetCodepointNext(text.c_str() + end, &n))) break; if (end < text.size() && !Wide(code) && Wide(GetCodepointNext(text.c_str() + end, &n)) && !Closing(GetCodepointNext(text.c_str() + end, &n))) break; } while (end < text.size() && text[end] != ' ');
        const std::string word = text.substr(i, end - i), next = line.empty() ? word : line + (spaced ? " " : "") + word; spaced = false;
        if (!line.empty() && RawWidth(next.c_str(), size) > box.width) { flush(); line = word; } else line = next;
        i = end;
    }
    if (!line.empty()) flush();
    if (watchTexts && box.height > 0 && y - box.y > box.height + 3 && std::find(TightTexts().begin(), TightTexts().end(), text) == TightTexts().end()) TightTexts().push_back(text);
    return y - box.y;
}
void Panel(Rectangle r, Color fill, Color border) {
    r = {std::floor(r.x), std::floor(r.y), std::floor(r.width), std::floor(r.height)};
    const float a = fill.a / 255.0f;
    DrawRectangleRec({r.x + 3, r.y + 4, r.width, r.height}, ColorAlpha(BLACK, .32f * a));
    DrawRectangleRec({r.x + 1, r.y, r.width - 2, r.height}, {12, 9, 24, fill.a}); DrawRectangleRec({r.x, r.y + 1, r.width, r.height - 2}, {12, 9, 24, fill.a});
    DrawRectangleRec({r.x + 1, r.y + 1, r.width - 2, r.height - 2}, border);
    DrawRectangleRec({r.x + 2, r.y + 2, r.width - 4, r.height - 4}, fill);
    DrawRectangleRec({r.x + 2, r.y + 2, r.width - 4, 1}, ColorAlpha(WHITE, .10f * a));
}
void Bar(Rectangle r, float value, Color color, Color back) {
    value = std::clamp(value, 0.0f, 1.0f);
    DrawRectangleRec({r.x - 1, r.y - 1, r.width + 2, r.height + 2}, {12, 9, 24, 255});
    DrawRectangleRec(r, back);
    const float w = std::round(r.width * value);
    DrawRectangleRec({r.x, r.y, w, r.height}, color);
    DrawRectangleRec({r.x, r.y, w, std::max(1.0f, std::floor(r.height * .35f))}, Lighter(color, .32f));
    DrawRectangleRec({r.x, r.y + r.height - 1, w, 1}, ColorAlpha(BLACK, .25f));
}
float KeycapWidth(const char* key) { return std::max(13.0f, TextWidth(key) + 8); }
void Keycap(const char* key, float x, float y) {
    const float w = KeycapWidth(key);
    DrawRectangleRec({x, y + 1, w, 13}, {12, 9, 24, 255}); DrawRectangleRec({x + 1, y + 1, w - 2, 12}, {150, 142, 186, 255}); DrawRectangleRec({x + 1, y + 1, w - 2, 10}, {238, 234, 252, 255});
    Raw(Tr(key), x + (w - TextWidth(key)) * .5f, y + 1, 10, {40, 32, 70, 255});
}
bool Ui::Button(int id, Rectangle r, const char* text, Look look, bool selected, bool active) {
    const bool over = active && Hover(r);
    float& h = hover[id % 256];
    h += ((over ? 1.0f : 0.0f) - h) * std::min(1.0f, dt * 16);
    if (over) { hot = id; if (lastHot != id && sfx) sfx->Play(Snd::Hover); }
    Color base = look == Look::Primary ? Color{238, 126, 44, 255} : look == Look::Danger ? Color{190, 54, 74, 255} : Color{66, 57, 116, 255};
    if (selected) base = {236, 168, 52, 255};
    if (!active) base = {44, 40, 66, 255};
    const Color face = Lighter(base, .16f * h), light = Lighter(base, .34f + .14f * h);
    const Color dark = {static_cast<unsigned char>(base.r * .52f), static_cast<unsigned char>(base.g * .46f), static_cast<unsigned char>(base.b * .56f), 255};
    const bool held = over && down;
    const float push = held ? 2.0f : 0.0f, lift = held ? 0 : std::round(h);
    Rectangle b{std::floor(r.x), std::floor(r.y - lift + push), r.width, r.height};
    DrawRectangleRec({b.x + 1, r.y + 3, b.width - 2, b.height}, ColorAlpha(BLACK, .35f));
    DrawRectangleRec({b.x + 1, b.y - 1, b.width - 2, b.height + 2}, {12, 9, 24, 255}); DrawRectangleRec({b.x - 1, b.y + 1, b.width + 2, b.height - 2}, {12, 9, 24, 255}); DrawRectangleRec(b, {12, 9, 24, 255});
    DrawRectangleRec({b.x + 1, b.y, b.width - 2, b.height}, dark);
    DrawRectangleRec({b.x + 1, b.y, b.width - 2, b.height - 3}, face);
    DrawRectangleRec({b.x + 1, b.y, b.width - 2, 1}, light);
    if (h > .05f || selected) DrawRectangleLinesEx({b.x - 2, b.y - 2, b.width + 4, b.height + 4}, 1, ColorAlpha(ink::Gold, selected ? .9f : h));
    int size = r.height >= 30 ? 20 : 10;
    if (TextWidth(text, size) > r.width - 8) size = 10;
    const bool darkText = selected && size == 10;
    const float ty = b.y + (b.height - 3 - size) * .5f + (size == 10 ? .5f : 1);
    if (watchTexts && TextWidth(text, size) > r.width - 2 && std::find(TightTexts().begin(), TightTexts().end(), Tr(text)) == TightTexts().end()) TightTexts().push_back(Tr(text));
    if (darkText) Raw(Tr(text), b.x + (b.width - TextWidth(text, size)) * .5f, ty, size, {48, 26, 14, 255});
    else Text(text, b.x + b.width * .5f, ty, size, active ? ink::Text : Color{110, 104, 140, 255}, Align::Center);
    if (over && pressed) { Click(); return true; }
    return false;
}
bool Ui::Slider(int id, Rectangle r, float& value, float lo, float hi) {
    if (Hover({r.x - 6, r.y - 5, r.width + 12, r.height + 10}) && pressed) drag = id;
    if (!down) { if (drag == id) { drag = -1; Click(); } }
    bool changed = false;
    if (drag == id) { const float v = std::round((lo + (hi - lo) * std::clamp((mouse.x - r.x) / r.width, 0.0f, 1.0f)) * 20) / 20; changed = v != value; value = v; }
    const float t = (value - lo) / (hi - lo);
    Bar(r, t, ink::Gold);
    const Rectangle knob{std::floor(r.x + r.width * t - 4), r.y - 4, 8, r.height + 8};
    DrawRectangleRec({knob.x - 1, knob.y - 1, 10, knob.height + 2}, {12, 9, 24, 255}); DrawRectangleRec(knob, drag == id ? WHITE : Color{232, 226, 250, 255}); DrawRectangleRec({knob.x, knob.y + knob.height - 2, 8, 2}, {150, 142, 186, 255});
    return changed;
}
bool Ui::TextField(int id, Rectangle r, std::string& text, size_t max, const char* placeholder, bool address) {
    if (pressed) focus = Hover(r) ? id : focus == id ? -1 : focus;
    const bool editing = focus == id && enabled;
    if (focus == id && pressed && address) upper = true;
    bool submit = false;
    if (editing) {
        auto accept = [&](int c) {
            const bool ok = address ? (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == ':' || c == '-' : (c >= 32 && c != 127 && c < 256);
            if (!ok) return;
            int n = 0; const char* utf = CodepointToUTF8(c, &n);
            if (text.size() + static_cast<size_t>(n) <= max) text.append(utf, static_cast<size_t>(n));
        };
        if (kPhoneKeyboard && touch) {  // the text belongs to the keyboard while it is open
            if (phone != id) { phone = id; OpenKeyboard(text, address, static_cast<int>(max), placeholder); }
            std::string raw; const KeyboardState state = ReadKeyboard(raw);
            text.clear(); for (int i = 0, size = 0; i < static_cast<int>(raw.size()); i += std::max(1, size)) accept(GetCodepointNext(raw.c_str() + i, &size));
            if (address) text = TidyCode(text);
            if (text != raw && state == KeyboardState::Open) SetKeyboardText(raw, text);
            if (state != KeyboardState::Open) { phone = -1; if (state == KeyboardState::Done) this->submit = true; else { focus = -1; cancelled = true; } }
        }
        for (int c = GetCharPressed(); c > 0; c = GetCharPressed()) accept(c);
        if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE))) Utf8Pop(text);
        if ((IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) && IsKeyPressed(KEY_V)) if (const char* clip = GetClipboardText()) for (int size = 0; *clip; clip += size) accept(GetCodepointNext(clip, &size));
        for (int c : typed) accept(c);
        if (erase) Utf8Pop(text);
        if (address) text = TidyCode(text);
        if (IsKeyPressed(KEY_ENTER) || this->submit) { focus = -1; submit = true; }
        typed.clear(); erase = this->submit = false; live = 3; this->editing = text;
    }
    DrawRectangleRec({r.x - 1, r.y - 1, r.width + 2, r.height + 2}, editing ? ink::Gold : ink::Line);
    DrawRectangleRec(r, {18, 14, 36, 255});
    const float ty = r.y + (r.height - 10) * .5f;
    if (text.empty() && !editing) Text(placeholder, r.x + 6, ty, 10, {112, 104, 150, 255});
    else {  // a long one shows its end while it is written, and its beginning otherwise
        const Verbatim own; std::string seen = text; const float room = r.width - 20;
        while (seen.size() > 1 && TextWidth(seen.c_str()) > room) { if (!editing) { Utf8Pop(seen); continue; } size_t n = 1; while (n < seen.size() && (static_cast<unsigned char>(seen[n]) & 0xC0) == 0x80) ++n; seen.erase(0, n); }
        Text((seen + (editing && std::fmod(time, 1.0f) < .5f ? "_" : "")).c_str(), r.x + 6, ty, 10);
    }
    return submit;
}

namespace {
constexpr float kKeysTop = 196;
constexpr int kKeyShift = -1, kKeyErase = -2, kKeySpace = -3, kKeyDone = -4;
struct Key { Rectangle box; int code; };
const std::vector<Key>& KeyList() {
    static const std::vector<Key> all = [] {
        std::vector<Key> keys;
        const int rows[4][10] = {{'1', '2', '3', '4', '5', '6', '7', '8', '9', '0'}, {'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p'}, {'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', 0xF1}, {kKeyShift, 'z', 'x', 'c', 'v', 'b', 'n', 'm', '-', kKeyErase}};
        for (int r = 0; r < 4; ++r) for (int c = 0; c < 10; ++c) keys.push_back({{22 + c * 60.0f, kKeysTop + 22 + r * 28.0f, 56, 25}, rows[r][c]});
        const float y = kKeysTop + 22 + 4 * 28.0f;
        for (int c = 0; c < 3; ++c) keys.push_back({{22 + c * 60.0f, y, 56, 25}, "?!."[c]});
        keys.push_back({{202, y, 236, 25}, kKeySpace}); keys.push_back({{442, y, 56, 25}, ':'}); keys.push_back({{502, y, 116, 25}, kKeyDone});
        return keys;
    }();
    return all;
}
int Upper(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c == 0xF1 ? 0xD1 : c; }
}  // namespace

void Ui::Keys() {
    cancelled = false;
    if (phone >= 0 && focus != phone) { phone = -1; CloseKeyboard(); }
    if (live > 0) --live;
    if (kPhoneKeyboard) return;
    if (!Typing()) { typed.clear(); erase = submit = false; keyDown = -1; return; }
    if (!down) keyDown = -1;
    if (down && mouse.y >= kKeysTop) {
        if (pressed) for (const Key& k : KeyList()) if (CheckCollisionPointRec(mouse, {k.box.x - 2, k.box.y - 2, k.box.width + 4, k.box.height + 4})) {
            keyDown = k.code; Click();
            if (k.code == kKeyShift) upper = !upper; else if (k.code == kKeyErase) { erase = true; eraseT = .45f; } else if (k.code == kKeyDone) submit = true;
            else typed.push_back(k.code == kKeySpace ? ' ' : upper ? Upper(k.code) : k.code);
            break;
        }
        if (keyDown == kKeyErase && !pressed && (eraseT -= dt) <= 0) { erase = true; eraseT = .07f; }
        pressed = down = false; mouse = {-50, -50};
    }
}

void Ui::DrawKeyboard() {
    if (!Typing() || kPhoneKeyboard) return;
    DrawRectangleRec({0, kKeysTop, kUiW, kUiH - kKeysTop}, {14, 11, 28, 250}); DrawRectangleRec({0, kKeysTop, kUiW, 1}, ink::Line);
    { const Verbatim own; Text((editing + (std::fmod(time, 1.0f) < .5f ? "_" : "")).c_str(), kUiW * .5f, kKeysTop + 6, 10, ink::Gold, Align::Center); }
    for (const Key& k : KeyList()) {
        const bool special = k.code < 0, held = keyDown == k.code;
        Panel(k.box, held ? ink::Line : k.code == kKeyDone ? Color{44, 110, 70, 255} : special ? ink::Night : ink::Panel, k.code == kKeyShift && upper ? ink::Gold : ink::Line);
        std::string label;
        if (special) label = k.code == kKeyShift ? "ABC" : k.code == kKeyErase ? "BORRAR" : k.code == kKeyDone ? "LISTO" : "espacio";
        else { int n = 0; const char* utf = CodepointToUTF8(upper ? Upper(k.code) : k.code, &n); label.assign(utf, static_cast<size_t>(n)); }
        const int size = special ? 10 : 20;
        Text(label.c_str(), k.box.x + k.box.width * .5f, k.box.y + (special ? 8 : 4), size, WHITE, Align::Center);
    }
}
}  // namespace ac::royale

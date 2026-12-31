#include "app/ArenaEditor.h"
#include "world/Collision.h"
#include <algorithm>
#include <cmath>
namespace ac::app {
using namespace royale;
namespace {
constexpr int kZooms[] = {4, 6, 8, 12, 16, 24};
constexpr Rectangle kArea{88, 34, 552, 298};
struct TileInfo { char c; const char* name; };
constexpr TileInfo kTiles[6] = {{'#', "Bloque"}, {'=', "Plataforma"}, {'<', "Escalera"}, {'J', "Trampolín"}, {'~', "Lava"}, {'.', "Borrador"}};
constexpr const char* kTools[6] = {"Pincel", "Línea", "Caja", "Relleno", "Pieza", "Mover"};
struct SizeInfo { const char* name; int w, h; };
constexpr SizeInfo kSizes[4] = {{"Chica", 130, 54}, {"Mediana", 200, 80}, {"Grande", 290, 105}, {"Gigante", 390, 130}};
// Ready-made pieces. A space leaves the map as it was.
struct PieceInfo { const char* name; std::vector<const char*> rows; };
const std::vector<PieceInfo> kPieces = {
    {"Torre", {"####====####", "#..........#", "#..........#", "#..........#", "#==========#", "#..........#", "...........#", "...........#", "...======..#", "#..........#", "#..........#", "#..........#", "#==========#", "#..........#", "............", "............", "............"}},
    {"Isla", {"##############", " ############ ", "  ##########  ", "    ######    ", "      ##      "}},
    {"Pirámide", {"          ####          ", "          ####          ", "          ####          ", "          ####          ", "       ##########       ", "       ##########       ", "       ##########       ", "       ##########       ", "    ################    ", "    ################    ", "    ################    ", "    ################    "}},
    {"Subida", {"======        ", "              ", "              ", "              ", "        ======", "              ", "              ", "              ", "======        ", "              ", "              ", "              ", "        ======"}},
    {"Foso", {"  ======  ", "          ", "          ", "~~~~~~~~~~"}},
    {"Puente", {"####################", "        ....        ", "        ....        ", "        ....        ", "====================", "#                  #", "#                  #", "#                  #"}}};
int PieceW(const PieceInfo& p) { return static_cast<int>(std::string(p.rows[0]).size()); }
}  // namespace

void ArenaEditor::Open(const Arena& a) {
    arena = a; undo_.clear(); redo_.clear(); dirty_ = open_ = leaving_ = false; confirm_ = -1; stroke_ = 0;
    zoom_ = 1; const float z = static_cast<float>(kZooms[zoom_]);
    camX_ = W() * .5f - kArea.width / z * .5f; camY_ = H() - kArea.height / z + 2;
    Changed(); dirty_ = false;
}

void ArenaEditor::Remember() { undo_.push_back(arena.map.rows); if (undo_.size() > 80) undo_.erase(undo_.begin()); redo_.clear(); }
void ArenaEditor::Restore(std::vector<Rows>& from, std::vector<Rows>& to) {
    if (from.empty()) return;
    to.push_back(arena.map.rows); arena.map.rows = std::move(from.back()); from.pop_back(); Changed();
}
void ArenaEditor::Changed() { dirty_ = true; problem_ = CheckArena(arena, &lost_); }

void ArenaEditor::Put(int x, int y, char c) {
    auto one = [&](int at) {  // the outer frame stays closed; only the floor may turn into lava
        if (at < 1 || at > W() - 2 || y < 1 || y > H() - 2) return;
        if (y == H() - 2 && c != '~') { arena.map.rows[y][at] = '#'; return; }
        arena.map.rows[y][at] = c;
    };
    one(x); if (mirror_) one(W() - 1 - x);
}
void ArenaEditor::Dab(int x, int y, char c) { const int o = (brush_ - 1) / 2; for (int j = 0; j < brush_; ++j) for (int i = 0; i < brush_; ++i) Put(x + i - o, y + j - o, c); }
void ArenaEditor::Stroke(int x0, int y0, int x1, int y1, char c) {
    const int n = std::max({std::abs(x1 - x0), std::abs(y1 - y0), 1});
    for (int i = 0; i <= n; ++i) Dab(static_cast<int>(std::lround(x0 + (x1 - x0) * static_cast<float>(i) / n)), static_cast<int>(std::lround(y0 + (y1 - y0) * static_cast<float>(i) / n)), c);
}
void ArenaEditor::Shape(int x0, int y0, int x1, int y1, char c) { for (int y = std::min(y0, y1); y <= std::max(y0, y1); ++y) for (int x = std::min(x0, x1); x <= std::max(x0, x1); ++x) Put(x, y, c); }
void ArenaEditor::Bucket(int x, int y, char c) {
    const char old = world::TileAt(arena.map, x, y);
    if (old == c) return;
    std::vector<world::TileCoord> stack{{x, y}};
    while (!stack.empty()) {
        const auto t = stack.back(); stack.pop_back();
        if (t.x < 1 || t.x > W() - 2 || t.y < 1 || t.y > H() - 3 || arena.map.rows[t.y][t.x] != old) continue;
        Put(t.x, t.y, c);
        if (arena.map.rows[t.y][t.x] == old) continue;
        for (const auto& [dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) stack.push_back({t.x + dx, t.y + dy});
    }
}
void ArenaEditor::Stamp(int x, int y) {
    const PieceInfo& p = kPieces[piece_]; const int w = PieceW(p), h = static_cast<int>(p.rows.size());
    for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) if (p.rows[j][i] != ' ') Put(x - w / 2 + i, y - h + 1 + j, p.rows[j][i]);
}
void ArenaEditor::Resize(int w, int h) {
    if (w == W() && h == H()) return;
    Remember();
    Arena next = BlankArena(w, h, arena.theme); const int dx = (w - W()) / 2, dy = h - H();
    for (int y = 1; y < h - 1; ++y) for (int x = 1; x < w - 1; ++x) { const int ox = x - dx, oy = y - dy; if (ox > 0 && oy > 0 && ox < W() - 1 && oy < H() - 1) next.map.rows[y][x] = arena.map.rows[oy][ox]; }
    arena.map.rows = std::move(next.map.rows); Changed();
    camX_ = w * .5f - kArea.width / kZooms[zoom_] * .5f; camY_ = h - kArea.height / kZooms[zoom_] + 2;
}

void ArenaEditor::DrawMap() {
    const ThemeArt& art = art_.Theme(arena.theme);
    const int z = kZooms[zoom_];
    const float ox = kArea.x - std::floor(camX_ * z), oy = kArea.y - std::floor(camY_ * z);
    auto cell = [&](int c, int x, int y, Color tint = WHITE) { DrawTexturePro(art.tiles, {c * 16.0f, 0, 16, 16}, {ox + x * z, oy + y * z, static_cast<float>(z), static_cast<float>(z)}, {}, 0, tint); };
    auto tile = [&](char t, int x, int y, Color tint) {
        if (t == '#') { cell(TcFill + (x * 7 + y * 13) % 4, x, y, tint); if (world::TileAt(arena.map, x, y - 1) != '#') cell(TcTop + (x + y) % 4, x, y, tint); }
        else if (t == '=' ) cell(TcPlatform, x, y, tint);
        else if (t == '<') cell(TcLadder, x, y, tint);
        else if (t == 'J') cell(TcPad, x, y, tint);
        else if (t == '~') DrawRectangleRec({ox + x * z, oy + y * z, static_cast<float>(z), static_cast<float>(z)}, ColorAlpha((x + y) % 2 ? art.lavaA : art.lavaB, tint.a / 255.0f));
    };
    BeginScissorMode(static_cast<int>(kArea.x), static_cast<int>(kArea.y), static_cast<int>(kArea.width), static_cast<int>(kArea.height));
    DrawRectangleRec({ox, oy, static_cast<float>(W() * z), static_cast<float>(H() * z)}, {16, 12, 32, 110});
    const int x0 = std::max(0, static_cast<int>(camX_)), y0 = std::max(0, static_cast<int>(camY_));
    const int x1 = std::min(W(), x0 + static_cast<int>(kArea.width) / z + 2), y1 = std::min(H(), y0 + static_cast<int>(kArea.height) / z + 2);
    if (z >= 8) for (int x = x0; x < x1; ++x) if (x % 4 == 0) DrawRectangleRec({ox + x * z, oy + y0 * z, 1, static_cast<float>((y1 - y0) * z)}, {255, 255, 255, 14});
    for (int y = y0; y < y1; ++y) {
        if ((H() - 2 - y) % 4 == 0) DrawRectangleRec({ox + x0 * z, oy + y * z, static_cast<float>((x1 - x0) * z), 1}, {255, 255, 255, 22});  // a jump reaches one line
        for (int x = x0; x < x1; ++x) tile(arena.map.rows[y][x], x, y, WHITE);
    }
    const float blink = .35f + .25f * std::sin(time_ * 5);
    for (const auto& t : lost_) if (t.x >= x0 && t.x < x1 && t.y >= y0 && t.y < y1) DrawRectangleRec({ox + t.x * z, oy + t.y * z, static_cast<float>(z), static_cast<float>(z)}, ColorAlpha(ink::Bad, blink));
    if (mirror_) for (int y = y0; y < y1; y += 2) DrawRectangleRec({ox + W() * z * .5f, oy + y * z, 1, static_cast<float>(z)}, {255, 200, 72, 150});

    // What the next click will do.
    if (!open_ && !leaving_ && CheckCollisionPointRec(ui_.mouse, kArea) && tool_ != Tool::Hand) {
        const int mx = static_cast<int>(std::floor((ui_.mouse.x - ox) / z)), my = static_cast<int>(std::floor((ui_.mouse.y - oy) / z));
        auto frame = [&](int x, int y, int w, int h, Color c) { DrawRectangleLinesEx({ox + x * z - 1, oy + y * z - 1, w * z + 2.0f, h * z + 2.0f}, 1, c); if (mirror_) DrawRectangleLinesEx({ox + (W() - x - w) * z - 1, oy + y * z - 1, w * z + 2.0f, h * z + 2.0f}, 1, ColorAlpha(c, .45f)); };
        if (tool_ == Tool::Piece) {
            const PieceInfo& p = kPieces[piece_]; const int w = PieceW(p), h = static_cast<int>(p.rows.size());
            for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) if (p.rows[j][i] != ' ' && p.rows[j][i] != '.') { if (p.rows[j][i] == '#' && j && p.rows[j - 1][i] == '#') cell(TcFill, mx - w / 2 + i, my - h + 1 + j, {255, 255, 255, 170}); else tile(p.rows[j][i], mx - w / 2 + i, my - h + 1 + j, {255, 255, 255, 170}); }
            frame(mx - w / 2, my - h + 1, w, h, ink::Gold);
        } else if (stroke_ && tool_ == Tool::Box) frame(std::min(startX_, mx), std::min(startY_, my), std::abs(mx - startX_) + 1, std::abs(my - startY_) + 1, ink::Gold);
        else if (stroke_ && tool_ == Tool::Line) { DrawLineEx({ox + (startX_ + .5f) * z, oy + (startY_ + .5f) * z}, {ox + (mx + .5f) * z, oy + (my + .5f) * z}, 2, ink::Gold); }
        else { const int b = tool_ == Tool::Brush || tool_ == Tool::Line ? brush_ : 1, o = (b - 1) / 2; frame(mx - o, my - o, b, b, IsMouseButtonDown(MOUSE_BUTTON_RIGHT) ? ink::Bad : WHITE); }
    }
    EndScissorMode();
}

void ArenaEditor::Window(std::vector<CustomArena>& saved, const std::vector<Arena>& all) {
    DrawRectangle(0, 0, kUiW, kUiH, {10, 6, 22, 190}); Panel({120, 40, 400, 304});
    Title("ABRIR", 320, 48, 20);
    Text("Empezar una nueva", 136, 80, 10, ink::Dim);
    for (int i = 0; i < 4; ++i) if (ui_.Button(150 + i, {136 + i * 92.0f, 94, 86, 20}, TextFormat("%s", kSizes[i].name))) { const Theme t = arena.theme; Open(BlankArena(kSizes[i].w, kSizes[i].h, t)); return; }
    Text("Tus arenas", 136, 126, 10, ink::Dim);
    if (saved.empty()) Text("Todavía no guardas ninguna", 136, 144, 10, {112, 104, 150, 255});
    const int pages = std::max(1, (static_cast<int>(saved.size()) + 3) / 4); page_ = std::clamp(page_, 0, pages - 1);
    for (int k = 0; k < 4 && page_ * 4 + k < static_cast<int>(saved.size()); ++k) {
        const int i = page_ * 4 + k; const float y = 140 + k * 22.0f;
        if (ui_.Button(5 + k, {136, y, 270, 18}, TextFormat("%s  ·  %d x %d", saved[i].arena.map.name.c_str(), static_cast<int>(saved[i].arena.map.rows[0].size()), static_cast<int>(saved[i].arena.map.rows.size())))) { Open(saved[i].arena); return; }
        if (ui_.Button(63 + k, {412, y, 92, 18}, confirm_ == i ? "¿Seguro?" : "Borrar", confirm_ == i ? Look::Danger : Look::Normal)) {
            if (confirm_ != i) confirm_ = i;
            else { std::error_code ec; std::filesystem::remove(saved[i].file, ec); saved.erase(saved.begin() + i); confirm_ = -1; Tell("Arena borrada"); break; }
        }
    }
    if (pages > 1) { if (ui_.Button(67, {440, 122, 28, 16}, "<", Look::Normal, false, page_ > 0)) { --page_; confirm_ = -1; } if (ui_.Button(68, {476, 122, 28, 16}, ">", Look::Normal, false, page_ + 1 < pages)) { ++page_; confirm_ = -1; } }
    Text("O copia una del juego y cámbiala", 136, 234, 10, ink::Dim);
    for (int i = 0; i < kArenaCount; ++i) if (ui_.Button(190 + i, {136 + (i % 6) * 62.0f, 246 + (i / 6) * 17.0f, 59, 15}, kThemeNames[i])) { Arena copy = all[i]; copy.map.name = "Mi " + copy.map.name; copy.tagline = "Hecha en el editor"; Open(copy); return; }
    if (ui_.Button(69, {270, 318, 100, 20}, "Cerrar") || IsKeyPressed(KEY_ESCAPE)) open_ = false;
}

ArenaEditor::Result ArenaEditor::Frame(float dt, std::vector<CustomArena>& saved, const std::vector<Arena>& all, const std::filesystem::path& folder) {
    time_ += dt; messageT_ = std::max(0.0f, messageT_ - dt);
    Result result = Result::None;
    const bool typing = ui_.focus >= 0, busy = open_ || leaving_;
    const bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
    if (busy) ui_.enabled = false;
    DrawMap();
    int z = kZooms[zoom_];

    // Painting
    const bool inside = CheckCollisionPointRec(ui_.mouse, kArea) && !busy;
    const float wx = (ui_.mouse.x - kArea.x + std::floor(camX_ * z)) / z, wy = (ui_.mouse.y - kArea.y + std::floor(camY_ * z)) / z;
    const int mx = static_cast<int>(std::floor(wx)), my = static_cast<int>(std::floor(wy));
    const bool rightPressed = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT), rightDown = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
    const bool hand = tool_ == Tool::Hand || IsMouseButtonDown(MOUSE_BUTTON_MIDDLE) || (IsKeyDown(KEY_SPACE) && !typing);
    const Rectangle mini{kArea.x + kArea.width - 118, kArea.y + 6, 112, 112.0f * H() / W()};
    const bool overMini = CheckCollisionPointRec(ui_.mouse, mini) && !stroke_;
    if (inside && ui_.pressed && overMini) map_ = true;
    if (!ui_.down) map_ = false;
    if (map_) { camX_ = (ui_.mouse.x - mini.x) / mini.width * W() - kArea.width / z * .5f; camY_ = (ui_.mouse.y - mini.y) / mini.height * H() - kArea.height / z * .5f; }
    else if (inside && hand && !stroke_) {
        const bool grab = ui_.down || IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);
        if (grab && !panning_) { panning_ = true; grab_ = {wx, wy}; }
        if (grab) { camX_ += grab_.x - wx; camY_ += grab_.y - wy; } else panning_ = false;
    } else if (inside && !overMini && !stroke_ && (ui_.pressed || rightPressed)) {
        const char c = rightPressed ? '.' : tile_;
        Remember(); startX_ = lastX_ = mx; startY_ = lastY_ = my; ui_.focus = -1;
        if (tool_ == Tool::Bucket) { Bucket(mx, my, c); Changed(); }
        else if (tool_ == Tool::Piece && !rightPressed) { Stamp(mx, my); Changed(); }
        else stroke_ = c;
        ui_.Click();
    }
    if (!hand) panning_ = false;
    if (stroke_) {
        if (ui_.down || rightDown) { if (tool_ == Tool::Brush || tool_ == Tool::Piece) Stroke(lastX_, lastY_, mx, my, stroke_); lastX_ = mx; lastY_ = my; }
        else {
            if (tool_ == Tool::Line) Stroke(startX_, startY_, lastX_, lastY_, stroke_);
            if (tool_ == Tool::Box) Shape(startX_, startY_, lastX_, lastY_, stroke_);
            stroke_ = 0; Changed();
        }
    }
    const float wheel = busy ? 0 : GetMouseWheelMove();
    if (wheel != 0 && inside) { const int next = std::clamp(zoom_ + (wheel > 0 ? 1 : -1), 0, 5); if (next != zoom_) { zoom_ = next; z = kZooms[zoom_]; camX_ = wx - (ui_.mouse.x - kArea.x) / z; camY_ = wy - (ui_.mouse.y - kArea.y) / z; } }
    if (!typing && !busy) {
        const float speed = 420 * dt / z; const bool letters = !ctrl;
        camX_ += speed * ((IsKeyDown(KEY_RIGHT) || (letters && IsKeyDown(KEY_D))) - (IsKeyDown(KEY_LEFT) || (letters && IsKeyDown(KEY_A))));
        camY_ += speed * ((IsKeyDown(KEY_DOWN) || (letters && IsKeyDown(KEY_S))) - (IsKeyDown(KEY_UP) || (letters && IsKeyDown(KEY_W))));
        for (int i = 0; i < 6; ++i) if (IsKeyPressed(KEY_ONE + i)) tile_ = kTiles[i].c;
        if (IsKeyPressed(KEY_M)) mirror_ = !mirror_;
        if (ctrl && !stroke_ && (IsKeyPressed(KEY_Z) || IsKeyPressedRepeat(KEY_Z))) Restore(undo_, redo_);
        if (ctrl && !stroke_ && (IsKeyPressed(KEY_Y) || IsKeyPressedRepeat(KEY_Y))) Restore(redo_, undo_);
    }
    const float vw = kArea.width / z, vh = kArea.height / z;
    camX_ = W() + 4 < vw ? (W() - vw) * .5f : std::clamp(camX_, -2.0f, W() + 2 - vw); camY_ = H() + 4 < vh ? (H() - vh) * .5f : std::clamp(camY_, -2.0f, H() + 2 - vh);

    // Minimap
    DrawRectangleRec({mini.x - 2, mini.y - 2, mini.width + 4, mini.height + 4}, {12, 9, 24, 230});
    const float mz = mini.width / W();
    for (int y = 0; y < H(); y += 1) for (int x = 0; x < W();) {
        const char t = arena.map.rows[y][x]; int e = x + 1; while (e < W() && arena.map.rows[y][e] == t) ++e;
        if (t != '.') DrawRectangleRec({mini.x + x * mz, mini.y + y * mz, (e - x) * mz, std::max(mz, .6f)}, t == '#' ? Color{122, 112, 170, 255} : t == '~' ? art_.Theme(arena.theme).lavaA : t == 'J' ? ink::Gold : Color{84, 76, 130, 255});
        x = e;
    }
    BeginScissorMode(static_cast<int>(mini.x), static_cast<int>(mini.y), static_cast<int>(mini.width), static_cast<int>(mini.height));
    DrawRectangleLinesEx({mini.x + camX_ * mz, mini.y + camY_ * mz, vw * mz, vh * mz}, 1, ink::Gold); EndScissorMode();

    // Top bar
    DrawRectangle(0, 0, kUiW, 32, {26, 21, 48, 250}); DrawRectangle(0, 32, kUiW, 2, {12, 9, 24, 255});
    if (ui_.Button(1, {6, 7, 62, 18}, "< Volver") || (!busy && !typing && IsKeyPressed(KEY_ESCAPE))) { if (dirty_) leaving_ = true; else result = Result::Back; }
    if (ui_.TextField(160, {80, 7, 142, 18}, arena.map.name, 22, "Nombre de la arena")) dirty_ = true;
    if (ui_.Button(2, {232, 7, 18, 18}, "<")) { arena.theme = static_cast<Theme>((static_cast<int>(arena.theme) + kThemeCount - 1) % kThemeCount); dirty_ = true; }
    Text(kThemeNames[static_cast<int>(arena.theme)], 286, 11, 10, ink::Gold, Align::Center);
    if (ui_.Button(3, {322, 7, 18, 18}, ">")) { arena.theme = static_cast<Theme>((static_cast<int>(arena.theme) + 1) % kThemeCount); dirty_ = true; }
    if (ui_.Button(4, {350, 7, 58, 18}, "Abrir")) { open_ = true; confirm_ = -1; }
    if (ui_.Button(18, {414, 7, 68, 18}, "Sorpresa")) { Remember(); const std::string name = arena.map.name; arena = RandomArena(static_cast<uint32_t>(GetRandomValue(1, 2000000000)), W(), H(), arena.theme); arena.map.name = name; Changed(); Tell("Arena creada al azar. Ctrl+Z para volver"); }
    if (ui_.Button(19, {488, 7, 66, 18}, "Guardar", Look::Primary) || (ctrl && !busy && IsKeyPressed(KEY_S))) {
        if (!problem_.empty()) Tell(problem_, ink::Bad);
        else if (const auto file = SaveArena(arena, folder); !file.empty()) { dirty_ = false; result = Result::Saved; Tell("Guardada. Ya sale en Jugar y en tus salas", ink::Good); }
        else Tell("No se pudo guardar", ink::Bad);
    }
    if (ui_.Button(29, {560, 7, 74, 18}, "¡Probar!", Look::Primary)) { if (problem_.empty()) result = Result::Play; else Tell(problem_, ink::Bad); }

    // Tools
    DrawRectangle(0, 34, 86, kUiH - 34, {26, 21, 48, 250}); DrawRectangle(86, 34, 2, kUiH - 34, {12, 9, 24, 255});
    const ThemeArt& art = art_.Theme(arena.theme);
    for (int i = 0; i < 6; ++i) {
        const Rectangle r{6 + (i % 2) * 39.0f, 40 + (i / 2) * 32.0f, 35, 28}; const bool sel = tile_ == kTiles[i].c, over = ui_.Hover(r);
        DrawRectangleRec({r.x - 1, r.y - 1, r.width + 2, r.height + 2}, sel ? ink::Gold : over ? ink::Sky : ink::Line); DrawRectangleRec(r, sel ? ink::PanelLight : ink::Night);
        const Rectangle icon{r.x + 9, r.y + 6, 16, 16};
        const int cells[6] = {TcTop, TcPlatform, TcLadder, TcPad, -1, -2};
        if (cells[i] >= 0) { if (!i) DrawTexturePro(art.tiles, {0, 0, 16, 16}, icon, {}, 0, WHITE); DrawTexturePro(art.tiles, {cells[i] * 16.0f, 0, 16, 16}, icon, {}, 0, WHITE); }
        else if (cells[i] == -1) { DrawRectangleRec(icon, art.lavaB); DrawRectangleRec({icon.x, icon.y, 16, 5}, art.lavaA); }
        else { DrawRectangleRec({icon.x + 1, icon.y + 4, 14, 8}, {250, 158, 196, 255}); DrawRectangleRec({icon.x + 1, icon.y + 4, 5, 8}, WHITE); }
        if (over) { ui_.hot = 200 + i; if (ui_.pressed) { tile_ = kTiles[i].c; if (tool_ == Tool::Piece || tool_ == Tool::Hand) tool_ = Tool::Brush; ui_.Click(); } }
    }
    for (int i = 0; i < 6; ++i) if (ui_.Button(83 + i, {6, 140 + i * 19.0f, 74, 16}, i == 4 && tool_ == Tool::Piece ? TextFormat("%s >", kPieces[piece_].name) : kTools[i], Look::Tab, static_cast<int>(tool_) == i)) {
        if (i == 4 && tool_ == Tool::Piece) piece_ = (piece_ + 1) % static_cast<int>(kPieces.size());
        tool_ = static_cast<Tool>(i);
    }
    Text("Grosor", 6, 259, 10, ink::Dim);
    for (int i = 0; i < 3; ++i) { const int sizes[3] = {1, 2, 4}; if (ui_.Button(89 + i, {6 + i * 26.0f, 271, 22, 15}, TextFormat("%d", sizes[i]), Look::Tab, brush_ == sizes[i])) brush_ = sizes[i]; }
    if (ui_.Button(92, {6, 292, 74, 16}, mirror_ ? "Espejo: sí" : "Espejo: no", Look::Tab, mirror_)) mirror_ = !mirror_;
    if (ui_.Button(93, {6, 314, 74, 16}, "Deshacer", Look::Normal, false, !undo_.empty())) Restore(undo_, redo_);
    if (ui_.Button(94, {6, 336, 74, 16}, "Rehacer", Look::Normal, false, !redo_.empty())) Restore(redo_, undo_);

    // Status bar
    DrawRectangle(88, 332, kUiW - 88, 28, {26, 21, 48, 250}); DrawRectangle(88, 332, kUiW - 88, 1, {12, 9, 24, 255});
    std::string note = messageT_ > 0 ? message_ : !problem_.empty() ? problem_ : lost_.empty() ? "Lista para jugar" : "En rojo: " + std::to_string(lost_.size()) + " lugares sin salida";
    Text(note.c_str(), 96, 335, 10, messageT_ > 0 ? messageColor_ : !problem_.empty() ? ink::Bad : lost_.empty() ? ink::Good : ink::Gold);
    Text(ui_.hot >= 200 ? kTiles[ui_.hot - 200].name : "Clic pinta, clic derecho borra, rueda acerca", 96, 347, 10, {128, 120, 166, 255});
    for (int i = 0; i < 4; ++i) if (ui_.Button(95 + i, {372 + i * 66.0f, 339, 62, 15}, kSizes[i].name, Look::Tab, W() == kSizes[i].w && H() == kSizes[i].h)) Resize(kSizes[i].w, kSizes[i].h);

    if (busy) ui_.enabled = true;
    if (open_) Window(saved, all);
    else if (leaving_) {
        DrawRectangle(0, 0, kUiW, kUiH, {10, 6, 22, 190}); Panel({190, 126, 260, 108}); Title("¿SALIR SIN GUARDAR?", 320, 138, 20); Text("Se perderían tus últimos cambios", 320, 168, 10, ink::Dim, Align::Center);
        if (ui_.Button(35, {206, 196, 108, 22}, "Seguir editando", Look::Primary)) leaving_ = false;
        if (ui_.Button(36, {326, 196, 108, 22}, "Salir", Look::Danger)) { leaving_ = false; result = Result::Back; }
    }
    return result;
}
}  // namespace ac::app

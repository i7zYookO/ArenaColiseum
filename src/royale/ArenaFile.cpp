#include "royale/ArenaFile.h"
#include "core/Config.h"
#include <algorithm>
#include <fstream>
#include <sstream>
namespace ac::royale {
const char* const kThemeNames[kThemeCount] = {"Coliseo", "Neón", "Selva", "Volcán", "Hielo", "Espacio", "Desierto", "Cielo", "Embrujado", "Dulce", "Nave", "Puerto", "Reloj", "Granja", "Cristal", "Circo", "Castillo", "Tren", "Lab", "Arrecife", "Dojo"};
namespace {
constexpr const char* kHeader = "ARENA COLISEUM 1";
constexpr size_t kMaxName = 24, kMaxCustom = 200;

void Border(std::vector<std::string>& rows) {
    const size_t h = rows.size(), w = rows[0].size();
    for (size_t x = 0; x < w; ++x) { rows[0][x] = rows[h - 1][x] = '#'; if (rows[h - 2][x] != '~') rows[h - 2][x] = '#'; }
    for (auto& r : rows) r[0] = r[w - 1] = '#';
}
void Complete(Arena& a) {
    Border(a.map.rows);
    a.map.playerSpawn = {static_cast<float>(cfg::TILE * 4), static_cast<float>((a.map.rows.size() - 4) * cfg::TILE)};
    a.map.botSpawns = {a.map.playerSpawn};
    if (a.tagline.empty()) a.tagline = "Hecha en el editor";
}
std::string CleanName(const std::string& text) {
    std::string out;
    for (unsigned char c : text) if (c >= 32 && c != 127 && out.size() < kMaxName) out += static_cast<char>(c);
    while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0x80 && out.size() == kMaxName) out.pop_back();  // no half letters
    if (!out.empty() && static_cast<unsigned char>(out.back()) >= 0xC0) out.pop_back();
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out.empty() ? "Mi arena" : out;
}
}  // namespace

Arena BlankArena(int w, int h, Theme theme) {
    Arena a; a.theme = theme; a.map.name = "Mi arena";
    a.map.rows.assign(std::clamp(h, kMinArenaH, kMaxArenaH), std::string(std::clamp(w, kMinArenaW, kMaxArenaW), '.'));
    Complete(a);
    return a;
}

Arena RandomArena(uint32_t seed, int w, int h, Theme theme) {
    Arena a = BlankArena(w, h, theme); a.map.name = "Arena sorpresa"; a.tagline = "Creada al azar";
    auto& r = a.map.rows; w = static_cast<int>(r[0].size()); h = static_cast<int>(r.size());
    Rng rng(seed * 7919u + 17u);
    const int floor = h - 2, half = w / 2;
    auto fill = [&](int x, int y, int fw, int fh, char c) { for (int yy = std::max(1, y); yy < std::min(floor, y + fh); ++yy) for (int xx = std::max(1, x); xx < std::min(half + 1, x + fw); ++xx) r[yy][xx] = c; };
    // Ground pieces from left to right: hill, tower, lava pit or open field.
    for (int x = 2; x < half - 8;) {
        const int kind = rng.Range(0, 5), width = rng.Range(12, 20);
        if (x + width > half - 2) break;
        if (kind <= 1) {
            const int tall = std::min(floor - 14, rng.Range(3, 8) * 4);
            fill(x, floor - tall, width, tall, '#'); fill(x + 1, floor - tall + 1, width - 2, tall - 1, '.');
            for (int y = floor - 4; y > floor - tall; y -= 4) fill(x + 1, y, width - 2, 1, '=');
            for (int y = floor; y > floor - tall + 3; y -= 8) { fill(x, y - 3, 1, 3, '.'); fill(x + width - 1, y - 3, 1, 3, '.'); }
            fill(x + width / 2 - 2, floor - tall, 4, 1, '=');
        } else if (kind == 2) {
            for (int i = 0; i < rng.Range(2, 4); ++i) fill(x + i * 2, floor - 4 * (i + 1), width - i * 4, 4, '#');
        } else if (kind == 3) { r[floor].replace(x + 1, width - 2, width - 2, '~'); fill(x + 3, floor - 4, width - 6, 1, '='); }
        else fill(x + width / 2, floor - 1, 1, 1, 'J');
        x += width + rng.Range(4, 7);
    }
    for (int y = floor - 4, row = 0; y > 8; y -= 4, ++row) for (int x = row % 2 ? 7 : 2; x < half; x += 11) {
        const int len = rng.Range(6, 9), at = x + rng.Range(0, 2);
        if (at + len > half || rng.Range(0, 99) > 84) continue;
        bool open = true;
        for (int yy = y - 3; yy <= std::min(y + 2, floor - 1) && open; ++yy) for (int xx = std::max(1, at - 1); xx <= std::min(at + len, half) && open; ++xx) open = r[yy][xx] == '.' || r[yy][xx] == 'J';
        if (open) fill(at, y, len, 1, '=');
    }
    for (auto& row : r) for (int x = 0; x < half; ++x) row[w - 1 - x] = row[x];
    Border(r);
    return a;
}

std::string EncodeArena(const Arena& a) {
    std::string out = std::string(kHeader) + "\n" + CleanName(a.map.name) + "\n" + std::to_string(static_cast<int>(a.theme)) + " " + std::to_string(a.map.rows[0].size()) + " " + std::to_string(a.map.rows.size()) + "\n";
    for (const auto& r : a.map.rows) out += r + "\n";
    return out;
}

bool DecodeArena(const std::string& text, Arena& arena) {
    if (text.size() > 64 * 1024) return false;
    std::istringstream in(text);
    auto line = [&](std::string& s) { if (!std::getline(in, s)) return false; if (!s.empty() && s.back() == '\r') s.pop_back(); return true; };
    std::string s; Arena a;
    if (!line(s) || s != kHeader || !line(s)) return false;
    a.map.name = CleanName(s);
    int theme = -1, w = 0, h = 0;
    if (!line(s) || !(std::istringstream(s) >> theme >> w >> h)) return false;
    if (theme < 0 || theme >= kThemeCount || w < kMinArenaW || w > kMaxArenaW || h < kMinArenaH || h > kMaxArenaH) return false;
    a.theme = static_cast<Theme>(theme);
    for (int y = 0; y < h; ++y) {
        if (!line(s) || static_cast<int>(s.size()) != w || s.find_first_not_of(".#=<J~") != std::string::npos) return false;
        a.map.rows.push_back(s);
    }
    Complete(a);
    arena = std::move(a);
    return true;
}

std::string CheckArena(const Arena& arena, std::vector<world::TileCoord>* lost) {
    NavGraph nav; nav.Build(arena.map);
    if (lost) {
        std::vector<char> good(nav.NodeCount(), 0);
        for (int n : nav.MainArea()) good[n] = 1;
        lost->clear();
        for (int n = 0; n < nav.NodeCount(); ++n) if (!good[n]) lost->push_back(nav.Cell(n));
    }
    if (nav.MainArea().size() < 160) return "Hay muy poco piso: agrega bloques y plataformas";
    Rng rng(1);
    if (nav.SpreadPoints(12, rng).size() < 12) return "No caben 12 luchadores: hazla más grande";
    return {};
}

std::vector<CustomArena> LoadArenas(const std::filesystem::path& folder) {
    std::vector<CustomArena> found; std::error_code ec;
    for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end && found.size() < kMaxCustom; it.increment(ec)) {
        if (it->path().extension() != ".arena") continue;
        std::ifstream in(it->path(), std::ios::binary); std::ostringstream text; text << in.rdbuf();
        CustomArena c; c.file = it->path();
        if (DecodeArena(text.str(), c.arena) && CheckArena(c.arena).empty()) found.push_back(std::move(c));
    }
    std::sort(found.begin(), found.end(), [](const CustomArena& a, const CustomArena& b) { return a.file < b.file; });
    return found;
}

std::filesystem::path SaveArena(const Arena& arena, const std::filesystem::path& folder) {
    std::string stem;
    for (unsigned char c : CleanName(arena.map.name)) stem += (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ? static_cast<char>(c) : '_';
    std::error_code ec; std::filesystem::create_directories(folder, ec);
    // Prefix: names such as CON or NUL are special on Windows.
    const auto path = folder / ("mapa_" + stem + ".arena"), temp = folder / "guardando.tmp";
    { std::ofstream out(temp, std::ios::binary); out << EncodeArena(arena); if (!out) return {}; }
    std::filesystem::rename(temp, path, ec);
    return ec ? std::filesystem::path{} : path;
}
}  // namespace ac::royale

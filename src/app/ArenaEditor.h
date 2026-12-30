#pragma once
// Builds arenas for the Coliseo mode. Draws on the 640x360 interface canvas.
#include "royale/Art.h"
#include "royale/ArenaFile.h"
#include "royale/Ui.h"
#include <string>
#include <vector>
namespace ac::app {
class ArenaEditor {
public:
    enum class Result { None, Back, Play, Saved };
    ArenaEditor(royale::Art& art, royale::Ui& ui) : art_(art), ui_(ui) {}
    void Open(const royale::Arena& arena);
    bool Ready() const { return !arena.map.rows.empty(); }
    // `saved` are the player's own files, offered by the Abrir window.
    Result Frame(float dt, std::vector<royale::CustomArena>& saved, const std::vector<royale::Arena>& all, const std::filesystem::path& folder);
    royale::Arena arena;
private:
    friend struct AppRegression;
    enum class Tool { Brush, Line, Box, Bucket, Piece, Hand };
    using Rows = std::vector<std::string>;
    int W() const { return static_cast<int>(arena.map.rows[0].size()); }
    int H() const { return static_cast<int>(arena.map.rows.size()); }
    void Remember();
    void Restore(std::vector<Rows>& from, std::vector<Rows>& to);
    void Put(int x, int y, char c);
    void Dab(int x, int y, char c);
    void Stroke(int x0, int y0, int x1, int y1, char c);
    void Shape(int x0, int y0, int x1, int y1, char c);
    void Bucket(int x, int y, char c);
    void Stamp(int x, int y);
    void Resize(int w, int h);
    void Changed();
    void DrawMap();
    void Window(std::vector<royale::CustomArena>& saved, const std::vector<royale::Arena>& all);
    void Tell(const std::string& text, Color color = royale::ink::Gold) { message_ = text; messageColor_ = color; messageT_ = 3; }
    royale::Art& art_; royale::Ui& ui_;
    std::vector<Rows> undo_, redo_;
    std::vector<world::TileCoord> lost_;
    std::string problem_, message_;
    Color messageColor_{};
    Tool tool_{Tool::Brush};
    char tile_{'#'}, stroke_{0};
    int brush_{1}, piece_{0}, zoom_{1}, page_{0}, confirm_{-1};
    int startX_{0}, startY_{0}, lastX_{0}, lastY_{0};
    float camX_{0}, camY_{0}, messageT_{0}, time_{0};
    Vector2 grab_{};
    bool mirror_{true}, dirty_{false}, open_{false}, panning_{false}, leaving_{false}, map_{false};
};
}  // namespace ac::app

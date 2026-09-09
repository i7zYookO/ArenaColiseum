#include "world/Map.h"

#include "core/Config.h"
#include "render/Assets.h"
#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <queue>
#include <set>

namespace ac::world {

void StampDefaultFloor(Map& m) {
    int w = MapWidth(m);
    int h = MapHeight(m);
    for (int y = h - 6; y < h; y++) {
        for (int x = 0; x < w; x++) m.rows[y][x] = '#';
    }
}

Map MakeBlankMap(std::string name) {
    Map m;
    m.name = std::move(name);
    m.rows = std::vector<std::string>(cfg::EDITOR_MAX_H, std::string(cfg::EDITOR_MAX_W, '.'));
    m.playerSpawn = Vector2{static_cast<float>(cfg::EDITOR_MAX_W / 2 * cfg::TILE), static_cast<float>(cfg::EDITOR_MAX_H / 2 * cfg::TILE)};
    m.botSpawns = {};
    return m;
}

static std::vector<std::string> MakeEmpty(int w, int h, char fill) { return std::vector<std::string>(h, std::string(w, fill)); }

static void FillRect(std::vector<std::string>& rows, int x, int y, int w, int h, char c) {
    for (int yy = y; yy < y + h; yy++) {
        if (yy < 0 || yy >= static_cast<int>(rows.size())) continue;
        for (int xx = x; xx < x + w; xx++) {
            if (xx < 0 || xx >= static_cast<int>(rows[yy].size())) continue;
            rows[yy][xx] = c;
        }
    }
}

void CropMap(Map& m) {
    int minX = 99999, maxX = -1, minY = 99999, maxY = -1;
    int mh = MapHeight(m);
    int mw = MapWidth(m);
    for (int y = 0; y < mh; y++) {
        for (int x = 0; x < mw; x++) {
            if (m.rows[y][x] != '.') {
                minX = std::min(minX, x);
                maxX = std::max(maxX, x);
                minY = std::min(minY, y);
                maxY = std::max(maxY, y);
            }
        }
    }
    if (minX > maxX) {
        m.rows = std::vector<std::string>(20, std::string(30, '.'));
        FillRect(m.rows, 0, 15, 30, 5, '#');
        return;
    }
    minX = std::max(0, minX - 10);
    minY = std::max(0, minY - 10);
    maxX = std::min(mw - 1, maxX + 10);
    maxY = std::min(mh - 1, maxY + 10);

    int newW = maxX - minX + 1;
    int newH = maxY - minY + 1;

    std::vector<std::string> newRows(newH, std::string(newW, '.'));
    for (int y = minY; y <= maxY; y++) {
        for (int x = minX; x <= maxX; x++) {
            newRows[y - minY][x - minX] = m.rows[y][x];
        }
    }
    m.rows = std::move(newRows);
    
    float offX = static_cast<float>(minX * cfg::TILE);
    float offY = static_cast<float>(minY * cfg::TILE);
    m.playerSpawn.x -= offX;
    m.playerSpawn.y -= offY;
    for (auto& b : m.botSpawns) { b.x -= offX; b.y -= offY; }
    for (auto& mb : m.movingBlocks) {
        for (auto& t : mb.tiles) { t.x -= minX; t.y -= minY; }
    }
}

void PadMapForEditor(Map& m) {
    int curW = MapWidth(m);
    int curH = MapHeight(m);
    int targetW = cfg::EDITOR_MAX_W;
    int targetH = cfg::EDITOR_MAX_H;

    int offX = (targetW - curW) / 2;
    int offY = (targetH - curH) / 2;

    std::vector<std::string> newRows(targetH, std::string(targetW, '.'));
    for (int y = 0; y < curH; y++) {
        for (int x = 0; x < curW; x++) {
            newRows[offY + y][offX + x] = m.rows[y][x];
        }
    }
    m.rows = std::move(newRows);
    float ox = static_cast<float>(offX * cfg::TILE);
    float oy = static_cast<float>(offY * cfg::TILE);
    m.playerSpawn.x += ox;
    m.playerSpawn.y += oy;
    for (auto& b : m.botSpawns) { b.x += ox; b.y += oy; }
    for (auto& mb : m.movingBlocks) {
        for (auto& t : mb.tiles) { t.x += offX; t.y += offY; }
    }
}

std::vector<Map> BuildMaps() {
    std::vector<Map> maps;
    maps.reserve(3);

    {
        Map m;
        m.name = "Sector Alfa";
        m.rows = MakeEmpty(80, 40, '.'); // Massive vertical map
        
        // Boundaries
        FillRect(m.rows, 0, 0, 80, 1, '#'); // ceiling
        FillRect(m.rows, 0, 0, 1, 40, '#'); // left wall
        FillRect(m.rows, 79, 0, 1, 40, '#'); // right wall
        FillRect(m.rows, 0, 39, 80, 1, '#'); // floor

        // Middle towers - thicker
        FillRect(m.rows, 20, 10, 8, 30, '#');
        FillRect(m.rows, 52, 10, 8, 30, '#');

        // Bunkers inside towers
        FillRect(m.rows, 22, 16, 4, 3, '.');
        FillRect(m.rows, 54, 16, 4, 3, '.');
        FillRect(m.rows, 22, 28, 4, 3, '.');
        FillRect(m.rows, 54, 28, 4, 3, '.');

        // Center complex
        FillRect(m.rows, 35, 25, 10, 2, '#');
        FillRect(m.rows, 35, 15, 10, 2, '#');
        FillRect(m.rows, 39, 17, 2, 8, '#'); // Center pillar to block LoS

        // Platforms between towers
        FillRect(m.rows, 28, 28, 7, 1, '=');
        FillRect(m.rows, 45, 28, 7, 1, '=');
        FillRect(m.rows, 28, 18, 7, 1, '=');
        FillRect(m.rows, 45, 18, 7, 1, '=');

        // Ladders inside towers
        FillRect(m.rows, 28, 10, 1, 29, '<');
        FillRect(m.rows, 51, 10, 1, 29, '<');

        // Side floating islands and covers
        FillRect(m.rows, 6, 25, 8, 2, '#');
        FillRect(m.rows, 6, 23, 2, 2, '#'); // Cover
        FillRect(m.rows, 66, 25, 8, 2, '#');
        FillRect(m.rows, 72, 23, 2, 2, '#'); // Cover

        FillRect(m.rows, 8, 14, 6, 2, '#');
        FillRect(m.rows, 66, 14, 6, 2, '#');

        m.playerSpawn = Vector2{40 * cfg::TILE, 38 * cfg::TILE};
        m.botSpawns = {
            Vector2{10 * cfg::TILE, 24 * cfg::TILE},
            Vector2{70 * cfg::TILE, 24 * cfg::TILE},
            Vector2{40 * cfg::TILE, 14 * cfg::TILE},
            Vector2{24 * cfg::TILE, 15 * cfg::TILE},
            Vector2{56 * cfg::TILE, 15 * cfg::TILE}
        };
        maps.push_back(m);
    }

    {
        Map m;
        m.name = "Abismo";
        m.rows = MakeEmpty(90, 50, '.'); // Extremely tall
        
        FillRect(m.rows, 0, 0, 90, 1, '#');
        FillRect(m.rows, 0, 0, 1, 50, '#');
        FillRect(m.rows, 89, 0, 1, 50, '#');
        FillRect(m.rows, 0, 49, 90, 1, '#');

        // Huge central pillar
        FillRect(m.rows, 40, 10, 10, 40, '#');

        // Spiraling platforms upwards
        FillRect(m.rows, 15, 42, 15, 1, '=');
        FillRect(m.rows, 15, 39, 2, 3, '#'); // Cover
        FillRect(m.rows, 60, 36, 15, 1, '=');
        FillRect(m.rows, 73, 33, 2, 3, '#'); // Cover
        FillRect(m.rows, 15, 30, 15, 1, '=');
        FillRect(m.rows, 15, 27, 2, 3, '#'); // Cover
        FillRect(m.rows, 60, 24, 15, 1, '=');
        FillRect(m.rows, 73, 21, 2, 3, '#'); // Cover
        FillRect(m.rows, 15, 18, 15, 1, '=');
        FillRect(m.rows, 28, 15, 2, 3, '#'); // Cover
        FillRect(m.rows, 60, 12, 15, 1, '=');
        FillRect(m.rows, 60, 9, 2, 3, '#'); // Cover

        // Ladders inside the pillar
        FillRect(m.rows, 44, 10, 2, 40, '<');

        // Top arena
        FillRect(m.rows, 30, 9, 30, 1, '#');
        FillRect(m.rows, 10, 6, 10, 1, '=');
        FillRect(m.rows, 70, 6, 10, 1, '=');

        m.playerSpawn = Vector2{20 * cfg::TILE, 48 * cfg::TILE};
        m.botSpawns = {
            Vector2{45 * cfg::TILE, 8 * cfg::TILE},
            Vector2{65 * cfg::TILE, 35 * cfg::TILE},
            Vector2{20 * cfg::TILE, 29 * cfg::TILE},
            Vector2{65 * cfg::TILE, 23 * cfg::TILE},
            Vector2{20 * cfg::TILE, 17 * cfg::TILE},
            Vector2{65 * cfg::TILE, 11 * cfg::TILE}
        };
        maps.push_back(m);
    }

    {
        Map m;
        m.name = "Base Orbital";
        m.rows = MakeEmpty(120, 35, '.'); // Extremely wide
        
        FillRect(m.rows, 0, 0, 120, 1, '#');
        FillRect(m.rows, 0, 0, 1, 35, '#');
        FillRect(m.rows, 119, 0, 1, 35, '#');
        FillRect(m.rows, 0, 34, 120, 1, '#');

        // Left base
        FillRect(m.rows, 0, 18, 30, 17, '#');
        FillRect(m.rows, 15, 15, 3, 3, '#'); // Cover
        // Right base
        FillRect(m.rows, 90, 18, 30, 17, '#');
        FillRect(m.rows, 102, 15, 3, 3, '#'); // Cover
        
        // Mid bridges
        FillRect(m.rows, 40, 26, 40, 1, '=');
        FillRect(m.rows, 55, 24, 10, 2, '#'); // Mid bunker cover lower
        FillRect(m.rows, 45, 18, 30, 1, '=');
        FillRect(m.rows, 58, 15, 4, 3, '#'); // Mid cover higher

        // High sniper perches
        FillRect(m.rows, 15, 8, 8, 1, '#');
        FillRect(m.rows, 97, 8, 8, 1, '#');
        FillRect(m.rows, 55, 6, 10, 1, '#');

        // Ladders for bases
        FillRect(m.rows, 28, 18, 1, 16, '<');
        FillRect(m.rows, 91, 18, 1, 16, '<');

        m.playerSpawn = Vector2{10 * cfg::TILE, 16 * cfg::TILE};
        m.botSpawns = {
            Vector2{105 * cfg::TILE, 16 * cfg::TILE},
            Vector2{60 * cfg::TILE, 5 * cfg::TILE},
            Vector2{19 * cfg::TILE, 7 * cfg::TILE},
            Vector2{101 * cfg::TILE, 7 * cfg::TILE},
            Vector2{60 * cfg::TILE, 25 * cfg::TILE},
            Vector2{60 * cfg::TILE, 17 * cfg::TILE}
        };
        maps.push_back(m);
    }

    {
        Map m;
        m.name = "Torre de Cristal";
        m.rows = MakeEmpty(40, 70, '.');
        FillRect(m.rows, 0, 0, 40, 1, '#');
        FillRect(m.rows, 0, 0, 1, 70, '#');
        FillRect(m.rows, 39, 0, 1, 70, '#');
        FillRect(m.rows, 0, 69, 40, 1, '#');
        
        for(int y=60; y>10; y-=10) {
            FillRect(m.rows, 10, y, 20, 1, '=');
            FillRect(m.rows, 5, y-5, 8, 1, '=');
            FillRect(m.rows, 27, y-5, 8, 1, '=');
        }
        FillRect(m.rows, 18, 10, 4, 60, '<');

        m.playerSpawn = Vector2{20 * cfg::TILE, 68 * cfg::TILE};
        m.botSpawns = { Vector2{10 * cfg::TILE, 15 * cfg::TILE}, Vector2{30 * cfg::TILE, 25 * cfg::TILE}, Vector2{10 * cfg::TILE, 45 * cfg::TILE}, Vector2{30 * cfg::TILE, 55 * cfg::TILE} };
        maps.push_back(m);
    }
    {
        Map m;
        m.name = "Ruinas";
        m.rows = MakeEmpty(100, 30, '.');
        FillRect(m.rows, 0, 0, 100, 1, '#');
        FillRect(m.rows, 0, 0, 1, 30, '#');
        FillRect(m.rows, 99, 0, 1, 30, '#');
        FillRect(m.rows, 0, 29, 100, 1, '#');
        
        for(int x=10; x<90; x+=15) {
            FillRect(m.rows, x, 20, 5, 9, '#');
            FillRect(m.rows, x-2, 14, 9, 1, '=');
        }
        
        m.playerSpawn = Vector2{5 * cfg::TILE, 28 * cfg::TILE};
        m.botSpawns = { Vector2{20 * cfg::TILE, 13 * cfg::TILE}, Vector2{50 * cfg::TILE, 28 * cfg::TILE}, Vector2{80 * cfg::TILE, 13 * cfg::TILE} };
        maps.push_back(m);
    }
    {
        Map m;
        m.name = "Laberinto";
        m.rows = MakeEmpty(60, 40, '.');
        FillRect(m.rows, 0, 0, 60, 1, '#');
        FillRect(m.rows, 0, 0, 1, 40, '#');
        FillRect(m.rows, 59, 0, 1, 40, '#');
        FillRect(m.rows, 0, 39, 60, 1, '#');
        
        FillRect(m.rows, 10, 10, 40, 2, '#');
        FillRect(m.rows, 10, 20, 20, 2, '#');
        FillRect(m.rows, 40, 20, 10, 2, '#');
        FillRect(m.rows, 10, 30, 40, 2, '#');
        FillRect(m.rows, 30, 20, 2, 10, '<');

        m.playerSpawn = Vector2{5 * cfg::TILE, 38 * cfg::TILE};
        m.botSpawns = { Vector2{50 * cfg::TILE, 9 * cfg::TILE}, Vector2{15 * cfg::TILE, 19 * cfg::TILE}, Vector2{45 * cfg::TILE, 29 * cfg::TILE} };
        maps.push_back(m);
    }
    {
        Map m;
        m.name = "Puente Roto";
        m.rows = MakeEmpty(110, 40, '.');
        FillRect(m.rows, 0, 0, 110, 1, '#');
        FillRect(m.rows, 0, 0, 1, 40, '#');
        FillRect(m.rows, 109, 0, 1, 40, '#');
        
        FillRect(m.rows, 0, 35, 40, 5, '#');
        FillRect(m.rows, 70, 35, 40, 5, '#');
        FillRect(m.rows, 45, 25, 20, 1, '=');
        FillRect(m.rows, 35, 15, 10, 1, '=');
        FillRect(m.rows, 65, 15, 10, 1, '=');

        m.playerSpawn = Vector2{10 * cfg::TILE, 34 * cfg::TILE};
        m.botSpawns = { Vector2{100 * cfg::TILE, 34 * cfg::TILE}, Vector2{55 * cfg::TILE, 24 * cfg::TILE}, Vector2{40 * cfg::TILE, 14 * cfg::TILE}, Vector2{70 * cfg::TILE, 14 * cfg::TILE} };
        maps.push_back(m);
    }
    {
        Map m;
        m.name = "Arena Classic";
        m.rows = MakeEmpty(80, 45, '.');
        FillRect(m.rows, 0, 0, 80, 1, '#');
        FillRect(m.rows, 0, 0, 1, 45, '#');
        FillRect(m.rows, 79, 0, 1, 45, '#');
        FillRect(m.rows, 0, 44, 80, 1, '#');
        
        FillRect(m.rows, 15, 30, 15, 1, '=');
        FillRect(m.rows, 50, 30, 15, 1, '=');
        FillRect(m.rows, 30, 20, 20, 1, '=');
        FillRect(m.rows, 15, 10, 10, 1, '=');
        FillRect(m.rows, 55, 10, 10, 1, '=');

        m.playerSpawn = Vector2{40 * cfg::TILE, 43 * cfg::TILE};
        m.botSpawns = { Vector2{20 * cfg::TILE, 29 * cfg::TILE}, Vector2{60 * cfg::TILE, 29 * cfg::TILE}, Vector2{40 * cfg::TILE, 19 * cfg::TILE}, Vector2{20 * cfg::TILE, 9 * cfg::TILE}, Vector2{60 * cfg::TILE, 9 * cfg::TILE} };
        maps.push_back(m);
    }
    {
        Map m;
        m.name = "Volcan";
        m.rows = MakeEmpty(90, 50, '.');
        FillRect(m.rows, 0, 0, 90, 1, '#');
        FillRect(m.rows, 0, 0, 1, 50, '#');
        FillRect(m.rows, 89, 0, 1, 50, '#');
        FillRect(m.rows, 0, 49, 90, 1, '#');
        
        for(int i=0; i<30; i++) {
            FillRect(m.rows, i, 49-i, 1, i, '#');
            FillRect(m.rows, 89-i, 49-i, 1, i, '#');
        }
        FillRect(m.rows, 40, 35, 10, 1, '=');
        FillRect(m.rows, 25, 25, 10, 1, '=');
        FillRect(m.rows, 55, 25, 10, 1, '=');
        FillRect(m.rows, 40, 15, 10, 1, '=');

        m.playerSpawn = Vector2{45 * cfg::TILE, 48 * cfg::TILE};
        m.botSpawns = { Vector2{15 * cfg::TILE, 30 * cfg::TILE}, Vector2{75 * cfg::TILE, 30 * cfg::TILE}, Vector2{45 * cfg::TILE, 34 * cfg::TILE}, Vector2{30 * cfg::TILE, 24 * cfg::TILE}, Vector2{60 * cfg::TILE, 24 * cfg::TILE} };
        maps.push_back(m);
    }
    {
        Map m;
        m.name = "Laboratorio";
        m.rows = MakeEmpty(70, 40, '.');
        FillRect(m.rows, 0, 0, 70, 1, '#');
        FillRect(m.rows, 0, 0, 1, 40, '#');
        FillRect(m.rows, 69, 0, 1, 40, '#');
        FillRect(m.rows, 0, 39, 70, 1, '#');
        
        FillRect(m.rows, 10, 30, 20, 2, '#');
        FillRect(m.rows, 40, 30, 20, 2, '#');
        FillRect(m.rows, 25, 20, 20, 2, '#');
        FillRect(m.rows, 10, 10, 15, 2, '#');
        FillRect(m.rows, 45, 10, 15, 2, '#');

        m.playerSpawn = Vector2{35 * cfg::TILE, 38 * cfg::TILE};
        m.botSpawns = { Vector2{20 * cfg::TILE, 29 * cfg::TILE}, Vector2{50 * cfg::TILE, 29 * cfg::TILE}, Vector2{35 * cfg::TILE, 19 * cfg::TILE}, Vector2{15 * cfg::TILE, 9 * cfg::TILE}, Vector2{55 * cfg::TILE, 9 * cfg::TILE} };
        maps.push_back(m);
    }

    return maps;
}

int MapWidth(const Map& m) {
    int w = 0;
    for (const auto& row : m.rows) w = std::max(w, static_cast<int>(row.size()));
    return w;
}

int MapHeight(const Map& m) { return static_cast<int>(m.rows.size()); }

char TileAt(const Map& m, int tx, int ty) {
    if (tx < 0 || ty < 0 || ty >= MapHeight(m)) return '.';
    const auto& row = m.rows[ty];
    if (tx >= static_cast<int>(row.size())) return '.';
    return row[tx];
}

void DrawMapPreview(const Map& m, Rectangle rect) {
    const float pad = 4.0f;
    rect.x += pad;
    rect.y += pad;
    rect.width -= pad * 2;
    rect.height -= pad * 2;

    const int mw = MapWidth(m);
    const int mh = MapHeight(m);
    if (mw == 0 || mh == 0) return;

    const float cellX = rect.width / static_cast<float>(mw);
    const float cellY = rect.height / static_cast<float>(mh);
    const float cell = std::min(cellX, cellY);
    
    const float w = cell * mw;
    const float h = cell * mh;
    const float ox = rect.x + (rect.width - w) * 0.5f;
    const float oy = rect.y + (rect.height - h) * 0.5f;

    DrawRectangleRounded(rect, 0.18f, 8, Color{16, 14, 20, 160});
    DrawRectangleRoundedLines(rect, 0.18f, 8, Color{70, 70, 82, 255});

    DrawRectangle(static_cast<int>(ox), static_cast<int>(oy), static_cast<int>(w), static_cast<int>(h), Color{22, 20, 28, 255});

    int drawCell = std::max(1, static_cast<int>(std::ceil(cell)));

    for (int y = 0; y < mh; y++) {
        const auto& row = m.rows[y];
        for (int x = 0; x < static_cast<int>(row.size()); x++) {
            char c = row[x];
            if (c == '.') continue;
            Color col = {70, 70, 82, 255};
            if (c == '<') col = {180, 150, 60, 255};
            else if (c == '=') col = {100, 160, 220, 200};
            else if (c == 'M') col = {220, 140, 50, 255};
            DrawRectangle(static_cast<int>(ox + x * cell), static_cast<int>(oy + y * cell), drawCell, drawCell, col);
        }
    }

    const int px = static_cast<int>(std::floor(m.playerSpawn.x / cfg::TILE));
    const int py = static_cast<int>(std::floor(m.playerSpawn.y / cfg::TILE));
    DrawRectangle(static_cast<int>(ox + px * cell), static_cast<int>(oy + py * cell), drawCell, drawCell, Color{60, 210, 130, 255});

    for (const auto& bp : m.botSpawns) {
        const int bx = static_cast<int>(std::floor(bp.x / cfg::TILE));
        const int by = static_cast<int>(std::floor(bp.y / cfg::TILE));
        DrawRectangle(static_cast<int>(ox + bx * cell), static_cast<int>(oy + by * cell), drawCell, drawCell, Color{210, 60, 60, 255});
    }
}

// --- Moving Block Helpers ---

Vector2 GetGroupCenter(const MovingBlock& mb) {
    if (mb.tiles.empty()) return {0, 0};
    float sx = 0, sy = 0;
    for (const auto& t : mb.tiles) {
        sx += t.x * cfg::TILE + cfg::TILE * 0.5f;
        sy += t.y * cfg::TILE + cfg::TILE * 0.5f;
    }
    return {sx / static_cast<float>(mb.tiles.size()), sy / static_cast<float>(mb.tiles.size())};
}

void FindMovingGroups(Map& m) {
    // Preserve existing group endOffsets by matching tile sets
    auto old = m.movingBlocks;
    m.movingBlocks.clear();

    const int mh = MapHeight(m);
    const int mw = MapWidth(m);
    std::vector<std::vector<bool>> visited(mh, std::vector<bool>(mw, false));

    for (int y = 0; y < mh; y++) {
        for (int x = 0; x < mw; x++) {
            if (visited[y][x] || m.rows[y][x] != 'M') continue;
            // BFS flood fill
            MovingBlock group;
            std::queue<TileCoord> q;
            q.push({x, y});
            visited[y][x] = true;
            while (!q.empty()) {
                auto [cx, cy] = q.front(); q.pop();
                group.tiles.push_back({cx, cy});
                const int dx[] = {1, -1, 0, 0};
                const int dy[] = {0, 0, 1, -1};
                for (int d = 0; d < 4; d++) {
                    int nx = cx + dx[d], ny = cy + dy[d];
                    if (nx < 0 || ny < 0 || ny >= mh || nx >= mw) continue;
                    if (visited[ny][nx]) continue;
                    if (m.rows[ny][nx] != 'M') continue;
                    visited[ny][nx] = true;
                    q.push({nx, ny});
                }
            }
            // Try to match an old group with overlapping tiles
            bool matched = false;
            for (const auto& og : old) {
                for (const auto& ot : og.tiles) {
                    for (const auto& nt : group.tiles) {
                        if (ot.x == nt.x && ot.y == nt.y) {
                            group.endOffset = og.endOffset;
                            group.speed = og.speed;
                            matched = true;
                            break;
                        }
                    }
                    if (matched) break;
                }
                if (matched) break;
            }
            if (!matched) {
                group.endOffset = {64.0f, 0.0f};
                group.speed = 40.0f;
            }
            m.movingBlocks.push_back(group);
        }
    }
}

void InitMovingBlocksRuntime(Map& m) {
    for (auto& mb : m.movingBlocks) {
        mb.t = 0.0f;
        mb.dir = 1;
        mb.currentOffset = {0, 0};
        mb.prevOffset = {0, 0};
    }
}

void UpdateMovingBlocks(Map& m, float dt) {
    for (auto& mb : m.movingBlocks) {
        if (mb.tiles.empty()) continue;
        mb.prevOffset = mb.currentOffset;
        float totalDist = Vector2Length(mb.endOffset);
        if (totalDist < 0.001f) continue;
        mb.t += static_cast<float>(mb.dir) * (mb.speed / totalDist) * dt;
        if (mb.t >= 1.0f) { mb.t = 1.0f; mb.dir = -1; }
        if (mb.t <= 0.0f) { mb.t = 0.0f; mb.dir = 1; }
        mb.currentOffset = Vector2Scale(mb.endOffset, mb.t);
    }
}

}  // namespace ac::world

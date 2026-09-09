#include "world/MapIO.h"

#include "core/Config.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace ac::world {

bool SaveMapToFile(const Map& m, const std::string& path) {
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out << m.name << "\n";
    out << static_cast<int>(std::floor(m.playerSpawn.x / cfg::TILE)) << " " << static_cast<int>(std::floor(m.playerSpawn.y / cfg::TILE)) << "\n";
    out << m.botSpawns.size() << "\n";
    for (const auto& b : m.botSpawns) {
        out << static_cast<int>(std::floor(b.x / cfg::TILE)) << " " << static_cast<int>(std::floor(b.y / cfg::TILE)) << "\n";
    }
    int mw = MapWidth(m);
    int mh = MapHeight(m);
    out << mw << " " << mh << "\n";
    for (int y = 0; y < mh; y++) {
        std::string row = (y < static_cast<int>(m.rows.size())) ? m.rows[y] : std::string(mw, '.');
        if (static_cast<int>(row.size()) < mw) row += std::string(mw - row.size(), '.');
        if (static_cast<int>(row.size()) > mw) row.resize(mw);
        out << row << "\n";
    }
    // Save moving blocks
    if (!m.movingBlocks.empty()) {
        out << "MOVING " << m.movingBlocks.size() << "\n";
        for (const auto& mb : m.movingBlocks) {
            out << mb.endOffset.x << " " << mb.endOffset.y << " " << mb.speed << " " << mb.tiles.size() << "\n";
            for (const auto& t : mb.tiles) {
                out << t.x << " " << t.y << "\n";
            }
        }
    }
    return true;
}

bool LoadMapFromFile(const std::string& path, Map& outMap) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;

    Map m = MakeBlankMap("Custom");
    std::string line;

    if (!std::getline(in, m.name)) return false;

    int px = 0, py = 0;
    if (!std::getline(in, line)) return false;
    {
        std::stringstream ss(line);
        ss >> px >> py;
    }
    m.playerSpawn = Vector2{static_cast<float>(px * cfg::TILE), static_cast<float>(py * cfg::TILE)};

    size_t botCount = 0;
    if (!std::getline(in, line)) return false;
    {
        std::stringstream ss(line);
        ss >> botCount;
    }
    m.botSpawns.clear();
    for (size_t i = 0; i < botCount; i++) {
        if (!std::getline(in, line)) return false;
        int bx = 0, by = 0;
        std::stringstream ss(line);
        ss >> bx >> by;
        m.botSpawns.push_back(Vector2{static_cast<float>(bx * cfg::TILE), static_cast<float>(by * cfg::TILE)});
    }

    int w = 0, h = 0;
    if (!std::getline(in, line)) return false;
    {
        std::stringstream ss(line);
        ss >> w >> h;
    }
    if (w <= 0 || h <= 0) return false;

    m.rows.clear();
    for (int y = 0; y < h; y++) {
        if (!std::getline(in, line)) line.clear();
        if (static_cast<int>(line.size()) < w) line += std::string(w - static_cast<int>(line.size()), '.');
        if (static_cast<int>(line.size()) > w) line.resize(w);
        m.rows.push_back(line);
    }

    // Try to load moving blocks (optional section)
    m.movingBlocks.clear();
    while (std::getline(in, line)) {
        if (line.substr(0, 7) == "MOVING ") {
            int count = 0;
            std::stringstream ss(line.substr(7));
            ss >> count;
            for (int i = 0; i < count; i++) {
                MovingBlock mb;
                if (!std::getline(in, line)) break;
                std::stringstream mbs(line);
                int tileCount = 0;
                mbs >> mb.endOffset.x >> mb.endOffset.y >> mb.speed >> tileCount;
                for (int j = 0; j < tileCount; j++) {
                    if (!std::getline(in, line)) break;
                    TileCoord tc;
                    std::stringstream tcs(line);
                    tcs >> tc.x >> tc.y;
                    mb.tiles.push_back(tc);
                }
                m.movingBlocks.push_back(mb);
            }
        }
    }

    outMap = std::move(m);
    return true;
}

std::vector<std::string> ListMapFiles() {
    std::vector<std::string> files;
    try {
        for (const auto& e : std::filesystem::directory_iterator(std::filesystem::current_path())) {
            if (!e.is_regular_file()) continue;
            const auto p = e.path();
            if (p.extension() == ".acmap") files.push_back(p.filename().string());
        }
    } catch (...) {
    }
    std::sort(files.begin(), files.end());
    return files;
}

}  // namespace ac::world

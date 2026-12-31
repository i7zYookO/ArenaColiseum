#pragma once
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <cmath>
#include <cstdlib>
namespace ac {
inline std::filesystem::path UserDataDir() {
#if defined(__APPLE__)
    const char* base = std::getenv("HOME");  // the folder of the app
    auto p = base ? std::filesystem::path(base)/"Documents" : std::filesystem::path("userdata");
#else
    const char* base = std::getenv("LOCALAPPDATA");
    auto p = base ? std::filesystem::path(base)/"ArenaColiseum" : std::filesystem::path("userdata");
#endif
    std::error_code ec; std::filesystem::create_directories(p,ec); return p;
}
struct Settings {
    float uiScale{1}, music{0.7f}, sfx{0.8f};
    void Load() {
        std::ifstream in(UserDataDir()/"settings.txt");
        float u,m,s;
        if (in>>u>>m>>s && std::isfinite(u) && std::isfinite(m) && std::isfinite(s)) {
            uiScale=std::clamp(u,0.75f,1.15f); music=std::clamp(m,0.0f,1.0f); sfx=std::clamp(s,0.0f,1.0f);
        }
    }
    bool Save() const {
        auto temp=UserDataDir()/"settings.tmp";
        { std::ofstream out(temp); out<<uiScale<<' '<<music<<' '<<sfx; if (!out) return false; }
        std::error_code ec;
        std::filesystem::copy_file(temp,UserDataDir()/"settings.txt",std::filesystem::copy_options::overwrite_existing,ec);
        return !ec;
    }
};
}

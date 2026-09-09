#pragma once
#include "raylib.h"
#include "core/Settings.h"
#include <array>
namespace ac::render {
inline constexpr const char* CosmeticNames[]={"player.png","rifle.png","sniper.png","shotgun.png","launcher.png"};
inline Texture2D LoadCosmetic(const std::filesystem::path& path,int width,int height) {
    if (!std::filesystem::exists(path)) return {};
    std::error_code ec;
    if (std::filesystem::file_size(path,ec)>1024*1024 || ec) return {};
    Image img=LoadImage(path.string().c_str());
    Texture2D t{};
    if (img.data && img.width==width && img.height==height) { t=LoadTextureFromImage(img); SetTextureFilter(t,TEXTURE_FILTER_POINT); }
    if(img.data) UnloadImage(img); return t;
}
struct Cosmetics {
    std::array<Texture2D,5> published{}, local{};
    void ReloadLocal() {
        for(int i=0;i<5;++i) {
            if(local[i].id) UnloadTexture(local[i]);
            local[i]=LoadCosmetic(UserDataDir()/"cosmetics"/CosmeticNames[i],i?32:16,16);
        }
    }
    void Load() {
        for(int i=0;i<5;++i) published[i]=LoadCosmetic(std::filesystem::path("assets/cosmetics")/CosmeticNames[i],i?32:16,16);
        ReloadLocal();
    }
    Texture2D Get(int i,bool online) const { return !online && local[i].id?local[i]:published[i]; }
    void Unload() {
        for(auto& t:published) { if(t.id) UnloadTexture(t); t={}; }
        for(auto& t:local) { if(t.id) UnloadTexture(t); t={}; }
    }
};
}

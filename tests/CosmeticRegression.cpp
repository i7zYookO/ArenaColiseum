#include "app/CosmeticEditor.h"
#include "render/Cosmetics.h"
#include <filesystem>
#include <iostream>
#include <stdexcept>
namespace ac::app {
struct CosmeticRegression {
    static int Run() {
#ifdef _WIN32
        auto temp=std::filesystem::temp_directory_path()/"ArenaCosmeticRegression";
        _putenv_s("LOCALAPPDATA",temp.string().c_str());
#endif
        SetConfigFlags(FLAG_WINDOW_HIDDEN); InitWindow(320,180,"Cosmetic regression");
        auto target=LoadRenderTexture(320,180);
        CosmeticEditor editor; editor.Open();
        std::filesystem::create_directories("reports/screenshots");
        try {
            for(int i=0;i<5;++i) {
                editor.selected_=i; editor.Load();
                editor.Remember(); editor.pixels_[0]=RED;
                editor.Update(.016f,{{277,136},true,false}); // undo
                if(editor.pixels_[0].r==RED.r && editor.pixels_[0].a==RED.a) throw std::runtime_error("undo did not restore pixel");
                editor.pixels_[0]=BLUE;
                editor.Update(.016f,{{277,110},true,false}); // save
                auto file=UserDataDir()/"cosmetics"/render::CosmeticNames[i];
                Image saved=LoadImage(file.string().c_str());
                if(!saved.data || saved.width!=(i?32:16) || saved.height!=16) throw std::runtime_error("saved cosmetic dimensions");
                auto first=GetImageColor(saved,0,0); UnloadImage(saved);
                if(first.b!=BLUE.b || first.a!=BLUE.a) throw std::runtime_error("saved pixel mismatch");
                BeginTextureMode(target); editor.Draw(); EndTextureMode();
                Image img=LoadImageFromTexture(target.texture); ImageFlipVertical(&img);
                ExportImage(img,("reports/screenshots/admin_"+std::to_string(i)+".png").c_str()); UnloadImage(img);
            }
            editor.releaseView_=true;
            BeginTextureMode(target); editor.Draw(); EndTextureMode();
            Image img=LoadImageFromTexture(target.texture); ImageFlipVertical(&img); ExportImage(img,"reports/screenshots/admin_release.png"); UnloadImage(img);
            std::cout<<"PASS: five cosmetic slots, undo, PNG save/reload, editor and publication renders\n";
            UnloadRenderTexture(target); CloseWindow(); return 0;
        } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; UnloadRenderTexture(target); CloseWindow(); return 1; }
    }
};
}
int main() { return ac::app::CosmeticRegression::Run(); }

#pragma once
#include "raylib.h"
#include "ui/Widgets.h"
#include "core/UpdateService.h"
#include <array>
#include <vector>
#include <string>
namespace ac::app {
class CosmeticEditor {
public:
    void Open();
    bool Update(float dt,const ac::ui::UIContext& ui); // true = back
    void Draw();
private:
    friend struct CosmeticRegression;
    void Load();
    void Remember();
    std::array<Color,512> pixels_{};
    std::vector<std::array<Color,512>> undo_;
    int selected_{0}, color_{1};
    bool stroke_{false};
    bool releaseView_{false};
    bool publishing_{false};
    ac::AuthorJob publication_;
    ac::ui::Button release_{{240,4,74,22},"Release"};
    ac::ui::Button includePng_{{60,50,200,22},"Incluir mis PNG en el juego"};
    ac::ui::Button package_{{60,80,200,22},"Compilar ZIP publico"};
    ac::ui::Button publish_{{60,110,200,22},"Subir release a GitHub"};
    std::string message_;
    ac::ui::Button back_{{240,151,74,23},"Volver"}, save_{{240,99,74,23},"Guardar"}, undoButton_{{240,125,74,23},"Deshacer"};
    ac::ui::Button previous_{{6,4,27,22},"<"}, next_{{189,4,27,22},">"};
};
}

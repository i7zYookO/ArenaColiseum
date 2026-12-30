#include "app/GameApp.h"
#include <algorithm>
namespace ac::app {
void GameApp::ApplySettings() {
    ui::buttonScale=settings_.uiScale;
    if (assets_.menuMusicLoaded) SetMusicVolume(assets_.menuMusic,settings_.music);
    for (Sound s : {assets_.sfxShootRifle,assets_.sfxShootSniper,assets_.sfxShootShotgun,assets_.sfxShootGrenade,
                    assets_.sfxJump,assets_.sfxHit,assets_.sfxPickup,assets_.sfxMenuBlip})
        if (s.frameCount) SetSoundVolume(s,settings_.sfx);
}
void GameApp::UpdateOptions(float dt, const ui::UIContext& context) {
    float* values[]={&settings_.uiScale,&settings_.music,&settings_.sfx};
    for (int i=0;i<3;++i) {
        int direction=0;
        if (ui::UpdateButton(optMinus_[i],context,false,dt)) direction=-1;
        if (ui::UpdateButton(optPlus_[i],context,false,dt)) direction=1;
        if (direction) {
            *values[i]=std::clamp(*values[i]+direction*0.05f,i==0?0.75f:0.0f,i==0?1.15f:1.0f);
            ApplySettings();
            if (!settings_.Save()) { menuMsg_="No se pudieron guardar las opciones"; menuMsgT_=4; }
            PlayMenuBlip();
        }
    }
    if (ui::UpdateButton(optClose_,context,false,dt) || IsKeyPressed(KEY_ESCAPE)) optionsOpen_=false;
    if (ui::UpdateButton(optExit_,context,false,dt)) { optionsOpen_=false; scene_=Scene::Home; }
}
void GameApp::RenderOptions() {
    DrawRectangle(0,0,320,180,{8,10,18,255});
    render::DrawTextShadow("OPCIONES",120,10,14,RAYWHITE);
    render::DrawTextShadow("Ajustes guardados automaticamente",67,30,10,GRAY);
    const char* labels[]={"UI / botones","Musica","Efectos SFX"};
    float values[]={settings_.uiScale,settings_.music,settings_.sfx};
    for(int i=0;i<3;++i) {
        render::DrawTextShadow(labels[i],44,54+30*i,10,RAYWHITE);
        render::DrawTextShadow(TextFormat("%.0f%%",values[i]*100),143,56+30*i,10,SKYBLUE);
        ui::DrawButton(optMinus_[i],false); ui::DrawButton(optPlus_[i],false);
    }
    ui::DrawButton(optClose_,false); ui::DrawButton(optExit_,false);
}
}

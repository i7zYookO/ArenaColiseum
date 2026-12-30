// GameApp_Render.cpp - All rendering
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#ifdef Rectangle
#undef Rectangle
#endif
#endif
#include "net/NetHost.h"
#include "net/NetClient.h"
#include "app/GameApp.h"
#include "raymath.h"
#include "core/MathUtil.h"
#include "core/Viewport.h"
#include "world/Collision.h"
#include <algorithm>
#include <cmath>
using namespace ac::cfg;
namespace ac::app {

namespace {

bool IsMenuScene(Scene scene) {
    return scene == Scene::MenuMain || scene == Scene::MenuName ||
           scene == Scene::MenuPlay || scene == Scene::MenuMap ||
           scene == Scene::MenuDifficulty || scene == Scene::MenuMultiplayer ||
           scene == Scene::Lobby;
}

int MenuDepth(Scene scene) {
    switch (scene) {
        case Scene::MenuMain:        return 0;
        case Scene::MenuName:
        case Scene::MenuPlay:        return 1;
        case Scene::MenuMultiplayer:
        case Scene::MenuMap:         return 2;
        case Scene::Lobby:
        case Scene::MenuDifficulty:  return 3;
        default:                     return -1;
    }
}

int TransitionDirection(Scene from, Scene to) {
    if (!IsMenuScene(from) || !IsMenuScene(to)) return 0;
    int fromDepth = MenuDepth(from);
    int toDepth = MenuDepth(to);
    if (toDepth == fromDepth) return 0;
    // The old page exits left when advancing and right when going back.
    return toDepth > fromDepth ? -1 : 1;
}

float SmoothStep(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

}  // namespace

void GameApp::RenderMenu() {
    for(size_t i=0;i<menuStars_.size();i++){
        float a=0.15f+0.25f*std::sin(menuTime_*0.9f+(float)i);
        DrawPixelV({std::floor(menuStars_[i].x),std::floor(menuStars_[i].y)},ColorAlpha(RAYWHITE,a));
    }
    float bob=std::sin(menuTime_*2.5f)*3;
    if (scene_ != Scene::Lobby) {
        render::DrawTextShadow("ARENA COLISEUM",46,(int)(20+bob),28,{255, 235, 120, 255});
        render::DrawTextShadow("Platformer + Proyectiles",88,49,10,{210,210,220,255});
    }
    if(scene_==Scene::MenuName){
        render::DrawTextShadow("Tu Nombre y Color", 88, 68, 12, {255,235,120,255});
        render::DrawTextShadow("Nombre:", 84, 86, 10, {180,180,190,255});
        DrawRectangle(84,96,152,16, typingName_ ? Color{60,60,80,255}:Color{40,40,55,255});
        DrawRectangleLines(84,96,152,16, typingName_ ? Color{120,180,255,255}:Color{80,80,100,255});
        std::string nameDisplay = playerName_;
        if (typingName_ && ((int)(menuTime_*2)%2==0)) nameDisplay += '|';
        render::DrawTextShadow(nameDisplay.c_str(), 88, 99, 10, RAYWHITE);
        render::DrawTextShadow("Color:", 84, 112, 10, {180,180,190,255});
        for (int i = 0; i < kNumPlayerColors; i++) {
            float sx = 97.0f + i*16.0f;
            DrawRectangle((int)sx, 122, 14, 14, kPlayerColors[i]);
            if (i == playerColorIdx_)
                DrawRectangleLines((int)sx-1, 121, 16, 16, RAYWHITE);
            else
                DrawRectangleLines((int)sx, 122, 14, 14, {80,80,80,200});
        }
        // Mini player preview with selected color
        Color pc = kPlayerColors[playerColorIdx_];
        DrawRectangle(246, 92, 12, 14, pc);
        DrawRectangle(248, 88, 8, 6, {pc.r,pc.g,pc.b,200});
        render::DrawTextShadow("Tu", 244, 108, 10, {180,180,190,255});
        ui::DrawButton(btnContinue_, false);
        ui::DrawButton(btnBack_, false);
    } else if(scene_==Scene::MenuMain){
        DrawUpdateCloud();
#ifndef ARENA_VERSION_STRING
#define ARENA_VERSION_STRING "desarrollo"
#endif
        const char* versionLabel = "Version " ARENA_VERSION_STRING;
        render::DrawTextShadow(versionLabel, VIRTUAL_W - MeasureText(versionLabel, 10) - 5,
                               VIRTUAL_H - 12, 10, {255,235,120,255});
#ifdef ARENA_ADMIN
        ui::DrawButton(btnAdmin_,false);
#endif
        ui::DrawButton(btnPlay_,false);
        ui::DrawButton(btnMultiplayer_,false);
        ui::DrawButton(btnOptions_,false);
        ui::DrawButton(btnEditor_,false);
        ui::DrawButton(btnQuit_,false);
    } else if(scene_==Scene::MenuMultiplayer){
        const bool connecting = netClient_ &&
            (netClient_->GetState() == net::ClientState::Connecting ||
             netClient_->GetState() == net::ClientState::AwaitingLobby);
        render::DrawTextShadow("Cooperativo LAN / WLAN", 91, 68, 10, {190, 190, 200, 255});
        ui::DrawButton(btnHost_,connecting);
        ui::DrawButton(btnJoin_,connecting);
        // Numeric IPv4 endpoint input field
        render::DrawTextShadow("Servidor:", 84, 124, 10, {180,180,190,255});
        DrawRectangle(84, 135, 152, 16, typingIP_ ? Color{60,60,80,255} : Color{40,40,55,255});
        DrawRectangleLines(84, 135, 152, 16, typingIP_ ? Color{120,180,255,255} : Color{80,80,100,255});
        if (joinIP_.empty())
            render::DrawTextShadow("IPv4 o IPv4:puerto", 88, 138, 10, {135,135,155,255});
        else
            render::DrawTextShadow(joinIP_.c_str(), 88, 138, 10, RAYWHITE);
        if (!lobbyStatus_.empty()) {
            std::string status = lobbyStatus_;
            if (connecting) status += std::string((static_cast<int>(menuTime_ * 3.0f) % 3) + 1, '.');
            render::DrawTextShadow(status.substr(0, 36).c_str(), 82, 158, 10, {255,200,100,255});
        }
        ui::DrawButton(btnBack_,false);
    } else if(scene_==Scene::Lobby){
        render::DrawTextShadow("LOBBY", 120, 28, 16, {255,235,120,255});
        render::DrawTextShadow(lobbyStatus_.substr(0, 47).c_str(), 18, 45, 10, {220,220,230,255});
        // Player list box
        DrawRectangle(60, 56, 200, 66, Color{30,30,45,220});
        DrawRectangleLines(60, 56, 200, 66, Color{100,100,145,255});
        render::DrawTextShadow("Jugadores conectados:", 68, 59, 10, {205,205,225,255});
        if (isHosting_ && netHost_) {
            Color hc = kPlayerColors[netHost_->GetHostColor()];
            DrawRectangle(64, 72, 6, 9, hc);
            render::DrawTextShadow(("1. " + playerName_ + " (Host, Tu)").c_str(), 73, 71, 10, hc);
            auto& players = netHost_->GetPlayers();
            for (int i = 0; i < (int)players.size() && i < 3; i++) {
                Color pc2 = kPlayerColors[players[i].colorIdx % kNumPlayerColors];
                DrawRectangle(64, 84 + i*12, 6, 9, pc2);
                char buf[64];
                snprintf(buf, sizeof(buf), "%d. %s", players[i].slot + 1, players[i].name.c_str());
                render::DrawTextShadow(buf, 73, 83 + i*12, 10, pc2);
            }
            // A 25.x address usually belongs to a virtual LAN adapter.
            std::string ip = netHost_->GetLocalIP();
            bool isVirtualLan = (ip.size() > 3 && ip[0]=='2' && ip[1]=='5' && ip[2]=='.');
            std::string ipLabel = isVirtualLan ? "IP virtual: " : "IP local: ";
            const std::string tailscaleIp = netHost_->GetTailscaleIP();
            if (tailscaleIp.empty()) {
                render::DrawTextShadow((ipLabel + ip).c_str(), 68, 124, 10, {135,210,255,255});
            } else {
                const std::string both = "Casa: " + ip + "  Tailscale: " + tailscaleIp;
                const int width = static_cast<int>(MeasureTextEx(GetFontDefault(), both.c_str(), 10, 1).x);
                render::DrawTextShadow(both.c_str(), (cfg::VIRTUAL_W - width) / 2, 124, 10, {135,210,255,255});
            }
            // Start button and back
            btnLobbyStart_.rect = {84,138,152,20};
            ui::DrawButton(btnLobbyStart_, false);
            if (netHost_->GetPlayerCount() < 2)
                render::DrawTextShadow("Falta otro jugador", 94, 160, 10, {235,210,115,255});
        }
        if (isClient_ && netClient_) {
            auto& info = netClient_->GetLobbyInfo();
            int row = 0;
            for (int i = 0; i < net::MAX_PLAYERS; i++) {
                if ((info.activePlayerMask & (1u << i)) == 0) continue;
                Color pc2 = kPlayerColors[info.colors[i] % kNumPlayerColors];
                DrawRectangle(64, 72 + row*12, 6, 9, pc2);
                char buf[64];
                bool isMe = (i == info.yourSlot);
                snprintf(buf, sizeof(buf), "%d. %s%s", i+1, info.names[i], isMe ? " (Tu)" : "");
                render::DrawTextShadow(buf, 73, 71 + row*12, 10, isMe ? RAYWHITE : pc2);
                ++row;
            }
            render::DrawTextShadow("Esperando al Host...", 105, 130, 10, {200,200,215,255});
        }
        ui::DrawButton(btnBack_,false);
    } else if(scene_==Scene::MenuPlay){
        btnContinue_.rect={84,80,152,22}; btnContinue_.text="Map";
        ui::DrawButton(btnEndless_,false);
        ui::DrawButton(btnContinue_,false);ui::DrawButton(btnBack_,false);
    } else if(scene_==Scene::MenuMap){
        Rectangle gp{8,60,cfg::VIRTUAL_W-16,84};
        ui::DrawPanel(gp);
        
        BeginScissorMode((int)gp.x,(int)gp.y,(int)gp.width,(int)gp.height);
        int cols = 3;
        float thumbW = 86;
        float thumbH = 54;
        float paddingX = 8;
        float paddingY = 12;
        float startX = 16;
        float startY = 66 - mapGridScroll_;
        
        for (size_t i = 0; i < maps_.size(); i++) {
            int col = i % cols;
            int row = i / cols;
            Rectangle r{startX + col*(thumbW+paddingX), startY + row*(thumbH+paddingY), thumbW, thumbH};
            if (r.y + thumbH > 60 && r.y < 144) {
                bool sel = ((int)i == selectedMap_);
                DrawRectangleRounded(r, 0.1f, 4, {30, 30, 40, 255});
                if (sel) DrawRectangleRoundedLines(r, 0.1f, 4, {255, 235, 120, 255});
                else DrawRectangleRoundedLines(r, 0.1f, 4, {100, 100, 110, 255});
                
                // Draw miniature map preview
                Rectangle prev{r.x+2, r.y+2, r.width-4, r.height-14};
                world::DrawMapPreview(maps_[i], prev);
                
                // Draw map name
                render::DrawTextShadow(maps_[i].name.c_str(), (int)r.x+4, (int)r.y+(int)r.height-11, 10, sel ? Color{255, 235, 120, 255} : RAYWHITE);
            }
        }
        EndScissorMode();
        
        ui::DrawButton(btnImport_,false);ui::DrawButton(btnBack_,false);ui::DrawButton(btnNext_,false);
        if(!menuMsg_.empty()) render::DrawTextShadow(menuMsg_.c_str(),18,170,10,{255,230,140,255});
        if(mapPickerOpen_){
            DrawRectangle(0,0,VIRTUAL_W,VIRTUAL_H,{0,0,0,160});
            Rectangle box{56,54,208,112};
            DrawRectangleRounded(box,0.18f,10,{18,16,22,255});DrawRectangleRoundedLines(box,0.18f,10,{90,90,104,255});
            render::DrawTextShadow("Importar mapa",66,62,12,RAYWHITE);
            Rectangle inp{66,80,188,16};DrawRectangleRounded(inp,0.22f,8,{28,26,36,255});DrawRectangleRoundedLines(inp,0.22f,8,{70,70,82,255});
            render::DrawTextShadow(mapPickerFilename_.c_str(),72,83,10,RAYWHITE);
            Rectangle lst{66,98,188,40};DrawRectangleRounded(lst,0.18f,8,{16,14,20,160});DrawRectangleRoundedLines(lst,0.18f,8,{70,70,82,255});
            float rh=11;int mr=(int)(lst.height/rh);
            for(int i=0;i<mr;i++){int idx=mapPickerScroll_+i;if(idx>=(int)mapPickerFiles_.size())break;
                Rectangle r{lst.x+4,lst.y+2+i*rh,lst.width-8,rh};
                bool sel=idx==mapPickerPick_;
                if(sel) DrawRectangle((int)r.x,(int)r.y,(int)r.width,(int)r.height,{34,32,46,255});
                render::DrawTextShadow(mapPickerFiles_[idx].c_str(),(int)(r.x+2),(int)(r.y+1),10,{210,210,220,255});}
            ui::DrawButton(pickOk_,false);ui::DrawButton(pickCancel_,false);
        }
    } else if(scene_==Scene::MenuDifficulty){
        Rectangle lp{12,66,150,84},rp{168,66,140,84};
        ui::DrawPanel(lp);ui::DrawPanel(rp);
        render::DrawTextShadow("Dificultad",(int)(lp.x+10),(int)(lp.y+2),10,{190,190,200,255});
        ui::DrawButton(btnEasy_,selectedDifficulty_==game::Difficulty::Easy);
        ui::DrawButton(btnMed_,selectedDifficulty_==game::Difficulty::Medium);
        ui::DrawButton(btnHard_,selectedDifficulty_==game::Difficulty::Hard);
        render::DrawTextShadow("Mapa",(int)(rp.x+10),(int)(rp.y+2),10,{190,190,200,255});
        Rectangle prev{rp.x+8,rp.y+16,rp.width-16,rp.height-24};
        BeginScissorMode((int)prev.x,(int)prev.y,(int)prev.width,(int)prev.height);
        if(gameMode_==GameMode::Endless) {
            render::DrawTextShadow("ENDLESS",(int)prev.x+10,(int)prev.y+10,12,SKYBLUE);
            render::DrawTextShadow("Mapa procedural",(int)prev.x+8,(int)prev.y+28,10,LIGHTGRAY);
        } else world::DrawMapPreview(maps_[selectedMap_],prev);EndScissorMode();
        ui::DrawButton(btnBack_,false);ui::DrawButton(btnStart_,false);
    }
}

void GameApp::RenderEditor() {
    BeginMode2D(editCam_);
    // Draw tiles
    int h = world::MapHeight(editMap_);
    int w = world::MapWidth(editMap_);
    for(int y=0;y<h;y++){const auto&row=editMap_.rows[y];for(int x=0;x<w;x++){
        char c = row[x];
        if(c=='#') DrawTexture(assets_.tile,x*TILE,y*TILE,WHITE);
        else if(c=='<') DrawTexture(assets_.ladder,x*TILE,y*TILE,WHITE);
        else if(c=='=') DrawTexture(assets_.platform,x*TILE,y*TILE,WHITE);
        else if(c=='M') DrawTexture(assets_.movingTile,x*TILE,y*TILE,WHITE);
    }}
    // Draw moving block arrows and ghosts
    for(int i=0;i<(int)editMap_.movingBlocks.size();i++){
        const auto& mb = editMap_.movingBlocks[i];
        if(mb.tiles.empty()) continue;
        Vector2 center = world::GetGroupCenter(mb);
        Vector2 endpoint = Vector2Add(center, mb.endOffset);
        // Arrow line
        DrawLineEx(center, endpoint, 1.5f, Color{255, 200, 60, 180});
        // Arrow head
        Vector2 dir = Vector2Subtract(endpoint, center);
        if(Vector2LengthSqr(dir) > 1.0f) {
            dir = Vector2Normalize(dir);
            Vector2 perp = {-dir.y, dir.x};
            Vector2 a1 = Vector2Add(endpoint, Vector2Scale(Vector2Add(Vector2Scale(dir,-6),Vector2Scale(perp,3)),1));
            Vector2 a2 = Vector2Add(endpoint, Vector2Scale(Vector2Add(Vector2Scale(dir,-6),Vector2Scale(perp,-3)),1));
            DrawTriangle(endpoint, a2, a1, Color{255, 200, 60, 200});
        }
        // Endpoint circle (draggable)
        bool dragging = (draggingArrow_ && dragGroupIdx_ == i);
        Color epColor = dragging ? Color{255, 255, 100, 255} : Color{255, 200, 60, 220};
        DrawCircleV(endpoint, 4.0f, epColor);
        DrawCircleLines((int)endpoint.x, (int)endpoint.y, 4, Color{255, 235, 120, 255});
        // Ghost silhouette at destination
        for(const auto& t : mb.tiles) {
            float gx = t.x * TILE + mb.endOffset.x;
            float gy = t.y * TILE + mb.endOffset.y;
            DrawRectangle((int)gx, (int)gy, TILE, TILE, Color{220, 140, 50, 60});
            DrawRectangleLines((int)gx, (int)gy, TILE, TILE, Color{220, 140, 50, 100});
        }
    }
    DrawRectangle((int)editMap_.playerSpawn.x,(int)editMap_.playerSpawn.y,12,14,{60,210,130,255});
    for(const auto&b:editMap_.botSpawns) DrawRectangle((int)b.x,(int)b.y,12,14,{210,80,90,255});
    Viewport vp=ComputeViewport(GetScreenWidth(),GetScreenHeight());
    Vector2 mv=GetMouseVirtual(vp);mv.x=std::clamp(mv.x,0.0f,(float)VIRTUAL_W);mv.y=std::clamp(mv.y,0.0f,(float)VIRTUAL_H);
    Vector2 mw=GetScreenToWorld2D(mv,editCam_);
    int tx=(int)std::floor(mw.x/TILE),ty=(int)std::floor(mw.y/TILE);
    if(tx>=0&&ty>=0&&tx<cfg::EDITOR_MAX_W&&ty<cfg::EDITOR_MAX_H) DrawRectangleLines(tx*TILE,ty*TILE,TILE,TILE,{255,235,120,255});
    EndMode2D();
    DrawRectangle(0,0,VIRTUAL_W,50,{0,0,0,90});
    if(editorTab_==EditorTab::Build){
        ui::DrawButton(edBlock_,editorTool_==EditorTool::Block);
        ui::DrawButton(edErase_,editorTool_==EditorTool::Erase);
        ui::DrawButton(edStair_,editorTool_==EditorTool::Stair);
        ui::DrawButton(edPlatform_,editorTool_==EditorTool::Platform);
        ui::DrawButton(edMoving_,editorTool_==EditorTool::Moving);
    }
    else if(editorTab_==EditorTab::Entities){ui::DrawButton(edPlayer_,editorTool_==EditorTool::PlayerSpawn);ui::DrawButton(edBot_,editorTool_==EditorTool::BotSpawn);}
    else{ui::DrawButton(edNew_,false);ui::DrawButton(edSave_,false);ui::DrawButton(edLoad_,false);ui::DrawButton(edTest_,false);ui::DrawButton(edPan_,editorTool_==EditorTool::Pan);ui::DrawButton(edBackBtn_,false);}
    DrawRectangle(0,152,VIRTUAL_W,28,{0,0,0,90});
    ui::DrawButton(edTabBuild_,editorTab_==EditorTab::Build);ui::DrawButton(edTabEntities_,editorTab_==EditorTab::Entities);ui::DrawButton(edTabSystem_,editorTab_==EditorTab::System);
    render::DrawTextShadow(editorFilename_.c_str(),8,170,10,{210,210,220,255});
    if(!editorMsg_.empty()) render::DrawTextShadow(editorMsg_.c_str(),200,170,10,{255,230,140,255});
    if(editorDialogOpen_){
        DrawRectangle(0,0,VIRTUAL_W,VIRTUAL_H,{0,0,0,160});
        Rectangle box{56,54,208,112};DrawRectangleRounded(box,0.18f,10,{18,16,22,255});DrawRectangleRoundedLines(box,0.18f,10,{90,90,104,255});
        render::DrawTextShadow(editorDialogSave_?"Guardar mapa":"Cargar mapa",66,62,12,RAYWHITE);
        Rectangle inp{66,80,188,16};DrawRectangleRounded(inp,0.22f,8,{28,26,36,255});DrawRectangleRoundedLines(inp,0.22f,8,{70,70,82,255});
        render::DrawTextShadow(editorFilename_.c_str(),72,83,10,RAYWHITE);
        Rectangle lst{66,98,188,40};DrawRectangleRounded(lst,0.18f,8,{16,14,20,160});DrawRectangleRoundedLines(lst,0.18f,8,{70,70,82,255});
        float rh=11;int mr=(int)(lst.height/rh);
        for(int i=0;i<mr;i++){int idx=editorFileScroll_+i;if(idx>=(int)editorFiles_.size())break;
            Rectangle r{lst.x+4,lst.y+2+i*rh,lst.width-8,rh};bool sel=idx==editorFilePick_;
            if(sel) DrawRectangle((int)r.x,(int)r.y,(int)r.width,(int)r.height,{34,32,46,255});
            render::DrawTextShadow(editorFiles_[idx].c_str(),(int)(r.x+2),(int)(r.y+1),10,{210,210,220,255});}
        ui::DrawButton(edOk_,false);ui::DrawButton(edCancel_,false);
    }
}

void GameApp::RenderPlaying() {
    Viewport vp=ComputeViewport(GetScreenWidth(),GetScreenHeight());
    Vector2 mv=GetMouseVirtual(vp);mv.x=std::clamp(mv.x,0.0f,(float)VIRTUAL_W);mv.y=std::clamp(mv.y,0.0f,(float)VIRTUAL_H);

    Camera2D c2=cam_;
    if(camShake_>0){float s=camShake_*1.6f;c2.target.x+=(float)GetRandomValue(-1000,1000)/1000.0f*s;c2.target.y+=(float)GetRandomValue(-1000,1000)/1000.0f*s;}
    // Snap only the render camera; simulation remains sub-pixel smooth while
    // sprites no longer shimmer against the low-resolution pixel grid.
    c2.target.x = std::round(c2.target.x);
    c2.target.y = std::round(c2.target.y);
    BeginMode2D(c2);
    int mh=world::MapHeight(currentMap_);
    // Draw static tiles (skip M — they're drawn as moving entities)
    for(int y=0;y<mh;y++){const auto&row=currentMap_.rows[y];for(int x=0;x<(int)row.size();x++){
        char c = row[x];
        if(c=='#') DrawTexture(assets_.tile,x*TILE,y*TILE,WHITE);
        else if(c=='<') DrawTexture(assets_.ladder,x*TILE,y*TILE,WHITE);
        else if(c=='=') DrawTexture(assets_.platform,x*TILE,y*TILE,WHITE);
        // 'M' tiles rendered below as moving blocks
    }}
    // Draw moving blocks at interpolated positions
    for(const auto& mb : currentMap_.movingBlocks) {
        for(const auto& t : mb.tiles) {
            float dx = t.x * TILE + mb.currentOffset.x;
            float dy = t.y * TILE + mb.currentOffset.y;
            DrawTexture(assets_.movingTile, (int)dx, (int)dy, WHITE);
        }
    }
    // Aim lines
    if (!shieldActive_ || shieldHp_ <= 0.0f) {
        game::WeaponSpec ws=game::GetWeaponSpec(playerWeapon_,params_);
        if(playerWeapon_==game::WeaponType::Shotgun){
            // Filled cone preview with gradient fade
            Vector2 dir = Vector2Subtract(aimEnd_, aimStart_);
            float dist = Vector2Length(dir);
            if(dist > 1.0f) {
                Vector2 nd = Vector2Normalize(dir);
                // Draw filled cone using multiple triangle strips
                const int segments = 12;
                float maxDist = std::min(dist, 420.0f);
                for(int i = 0; i < segments; i++) {
                    float t0 = (float)i / segments;
                    float t1 = (float)(i+1) / segments;
                    float d0 = maxDist * t0;
                    float d1 = maxDist * t1;
                    float w0 = d0 * std::tan(ws.spreadRad);
                    float w1 = d1 * std::tan(ws.spreadRad);
                    Vector2 perp = {-nd.y, nd.x};
                    Vector2 p0 = Vector2Add(aimStart_, Vector2Scale(nd, d0));
                    Vector2 p1L = Vector2Add(Vector2Add(aimStart_, Vector2Scale(nd, d1)), Vector2Scale(perp, -w1));
                    Vector2 p1R = Vector2Add(Vector2Add(aimStart_, Vector2Scale(nd, d1)), Vector2Scale(perp, w1));
                    Vector2 p0L = Vector2Add(p0, Vector2Scale(perp, -w0));
                    Vector2 p0R = Vector2Add(p0, Vector2Scale(perp, w0));
                    unsigned char alpha = (unsigned char)(60 * (1.0f - t1));
                    Color col = {160, 160, 170, alpha}; // Grayish transparent
                    DrawTriangle(p0L, p1L, p0R, col);
                    DrawTriangle(p0R, p1L, p1R, col);
                }
            }
        } else if(playerWeapon_==game::WeaponType::Launcher){
            Vector2 pc{player_.pos.x+player_.size.x*0.5f,player_.pos.y+player_.size.y*0.5f};
            Vector2 mw2=GetScreenToWorld2D(mv,c2);
            Vector2 muzzle=ui::GetWeaponMuzzlePosition(playerWeapon_,pc,mw2);
            Vector2 dir=Vector2Subtract(mw2,muzzle);
            if(Vector2LengthSqr(dir)>0.0001f){
                float dist = Vector2Length(dir);
                float lSpeed = std::clamp(dist * 2.5f, 100.0f, 900.0f);
                dir=Vector2Normalize(dir);
                ent::DrawGrenadeTrajectory(currentMap_,muzzle,Vector2Scale(dir,lSpeed),420);
            }
        } else {
            float thick=playerWeapon_==game::WeaponType::Sniper?1.8f:1.0f;
            DrawLineEx(aimStart_,aimEnd_,thick,ColorAlpha({255,235,120,255},0.7f));
            DrawCircleV(aimEnd_,2,aimHit_?Color{255,235,120,255}:Color{210,210,220,255});
        }
    }
    // Player
    if(player_.alive){
        float t=player_.hitT>0?math::EaseOutCubic(math::Saturate(player_.hitT/0.16f)):0;
        Color tint=math::LerpColor(WHITE,{255,140,140,255},t);
        // Ladder tint
        if(playerOnLadder_) tint = math::LerpColor(tint, {200,220,255,255}, 0.3f);
        Texture2D ptex=cosmetics_.Get(0,isHosting_||isClient_);
        if(!ptex.id) ptex=playerTex_.id?playerTex_:assets_.player;
        DrawTexture(ptex,(int)(player_.pos.x-2),(int)(player_.pos.y-2),tint);
        Vector2 pc{player_.pos.x+player_.size.x*0.5f,player_.pos.y+player_.size.y*0.5f};
        
        if (shieldActive_ && shieldHp_ > 0.0f) {
            Vector2 bd = Vector2Subtract(playerAimPoint_, pc);
            Vector2 shieldDir = Vector2LengthSqr(bd)<0.0001f?Vector2{1,0}:Vector2Normalize(bd);
            Vector2 perp = {-shieldDir.y, shieldDir.x};
            Vector2 pCenter = Vector2Add(pc, Vector2Scale(shieldDir, 14.0f));
            Vector2 pTop = Vector2Add(Vector2Add(pc, Vector2Scale(shieldDir, 10.0f)), Vector2Scale(perp, 12.0f));
            Vector2 pBot = Vector2Add(Vector2Add(pc, Vector2Scale(shieldDir, 10.0f)), Vector2Scale(perp, -12.0f));
            
            float sAlpha = 0.4f + 0.6f * (shieldHp_ / 100.0f);
            Color sc = ColorAlpha({100, 200, 255, 255}, sAlpha);
            DrawLineEx(pTop, pCenter, 3.0f, sc);
            DrawLineEx(pCenter, pBot, 3.0f, sc);
        } else {
            ui::DrawWeaponWorld(playerWeapon_,pc,playerAimPoint_,cosmetics_.Get((int)playerWeapon_+1,isHosting_||isClient_));
        }
        
        // Dash trail
        if(dashing_) DrawRectangle((int)(player_.pos.x-facing_*6),(int)(player_.pos.y+2),8,10,{255,235,120,60});
    }
    // Network peers are interpolated from the host snapshot and use their
    // lobby color/name, so each machine sees the same co-op team.
    if (isHosting_ || isClient_) {
        const int localSlot = isClient_ && netClient_
            ? std::clamp<int>(netClient_->GetMySlot(), 0, net::MAX_PLAYERS - 1)
            : 0;
        for (int slot = 0; slot < net::MAX_PLAYERS; ++slot) {
            if (slot == localSlot || !networkPlayerActive_[slot]) continue;
            const ent::Actor& remote = networkPlayers_[slot];
            if (!remote.alive) continue;

            int colorIndex = slot % kNumPlayerColors;
            std::string displayName = "Jugador " + std::to_string(slot + 1);
            if (isClient_ && netClient_) {
                const auto& lobby = netClient_->GetLobbyInfo();
                if ((lobby.activePlayerMask & (1u << slot)) != 0) {
                    colorIndex = lobby.colors[slot] % kNumPlayerColors;
                    if (lobby.names[slot][0] != '\0') displayName = lobby.names[slot];
                }
            } else if (isHosting_ && netHost_) {
                for (const auto& peer : netHost_->GetPlayers()) {
                    if (peer.slot != slot) continue;
                    colorIndex = peer.colorIdx % kNumPlayerColors;
                    displayName = peer.name;
                    break;
                }
            }

            Texture2D texture=cosmetics_.Get(0,true);
            if(!texture.id) texture=playerPaletteTex_[colorIndex];
            if (texture.id) DrawTexture(texture, (int)(remote.pos.x - 2), (int)(remote.pos.y - 2), WHITE);
            const Vector2 center{remote.pos.x + remote.size.x * 0.5f,
                                 remote.pos.y + remote.size.y * 0.5f};
            if (networkShieldActive_[slot]) {
                Vector2 d=Vector2Subtract(networkAim_[slot],center);
                d=Vector2LengthSqr(d)<0.001f?Vector2{1,0}:Vector2Normalize(d);
                Vector2 perp{-d.y,d.x}, tip=Vector2Add(center,Vector2Scale(d,14)), base=Vector2Add(center,Vector2Scale(d,10));
                DrawLineEx(Vector2Add(base,Vector2Scale(perp,12)),tip,2,SKYBLUE);
                DrawLineEx(tip,Vector2Add(base,Vector2Scale(perp,-12)),2,SKYBLUE);
            } else {
                const auto weapon = static_cast<game::WeaponType>(
                    std::min<uint8_t>(networkWeapons_[slot], game::WEAPON_COUNT - 1));
                ui::DrawWeaponWorld(weapon, center, networkAim_[slot],cosmetics_.Get((int)weapon+1,true));
            }
            const float hpFraction = std::clamp(remote.hp / (float)std::max(1, params_.playerHp), 0.0f, 1.0f);
            DrawRectangle((int)remote.pos.x, (int)remote.pos.y - 5, 12, 2, Color{30, 24, 30, 220});
            DrawRectangle((int)remote.pos.x, (int)remote.pos.y - 5,
                          (int)std::round(12.0f * hpFraction), 2, Color{70, 220, 135, 255});
            const std::string shortName = displayName.substr(0, 12);
            const int nameX = (int)remote.pos.x - 2;
            const int nameY = (int)remote.pos.y - 16;
            DrawRectangle(nameX - 1, nameY - 1, MeasureText(shortName.c_str(), 10) + 2, 11,
                          {8, 8, 14, 180});
            render::DrawTextShadow(shortName.c_str(), nameX, nameY, 10, kPlayerColors[colorIndex]);
        }
    }
    // Bots
    for(const auto&b:bots_){if(!b.alive)continue;
        float t=b.hitT>0?math::EaseOutCubic(math::Saturate(b.hitT/0.12f)):0;
        Color tint=math::LerpColor(WHITE,{255,200,200,255},t);
        DrawTexture(assets_.bot,(int)(b.pos.x-2),(int)(b.pos.y-2),tint);}
    // Projectiles
    for(const auto&p:projectiles_){const Texture2D&t=p.fromPlayer?assets_.bulletPlayer:assets_.bulletBot;
        DrawTexture(t,(int)(p.pos.x-2),(int)(p.pos.y-2),WHITE);}
    // Grenades
    for(const auto&g:grenades_){if(!g.active)continue;DrawTexture(assets_.grenade,(int)(g.pos.x-3),(int)(g.pos.y-3),WHITE);}
    // Explosions
    for(const auto&ex:explosions_){if(!ex.active)continue;float t=1-(ex.life/ex.maxLife);
        DrawCircleV(ex.pos,(int)ex.radius,{255,160,60,(unsigned char)(180*(1-t))});
        DrawCircleLines((int)ex.pos.x,(int)ex.pos.y,(int)ex.radius,{255,220,80,(unsigned char)(255*(1-t))});}
    // Pickups
    for(const auto& p : pickups_) {
        if(!p.active) continue;
        float floatY = std::sin(p.floatT * 4.0f) * 2.0f;
        DrawCircleV({p.pos.x, p.pos.y + floatY}, p.radius, {50, 255, 100, 255});
        DrawCircleLines((int)p.pos.x, (int)(p.pos.y + floatY), (int)p.radius, {200, 255, 200, 255});
        DrawLine((int)p.pos.x-3, (int)(p.pos.y + floatY), (int)p.pos.x+3, (int)(p.pos.y + floatY), WHITE);
        DrawLine((int)p.pos.x, (int)(p.pos.y + floatY)-3, (int)p.pos.x, (int)(p.pos.y + floatY)+3, WHITE);
    }
    ent::DrawParticles(particles_);
    EndMode2D();
    // HUD
    int ba=0;for(const auto&b:bots_)if(b.alive)ba++;
    int onlinePlayers=0;
    if (isHosting_ || isClient_)
        for (bool active : networkPlayerActive_) if (active) ++onlinePlayers;
    // Never shrink HUD text below the native font size. Compact UI still
    // reduces button geometry; values above 100% enlarge the HUD as requested.
    const float readableHudScale = std::max(1.0f, settings_.uiScale);
    Camera2D hudLeft{{0,0},{0,0},0,readableHudScale};
    Camera2D hudRight{{320,0},{320,0},0,readableHudScale};
    BeginMode2D(hudLeft);
    ui::DrawHealthBar(player_.hp,params_.playerHp,8,6,80,10);
    if (isHosting_ || isClient_)
        render::DrawTextShadow(TextFormat("Jugadores: %d",onlinePlayers),8,22,10,RAYWHITE);
    else
        render::DrawTextShadow(TextFormat("Bots: %d",ba),8,22,10,RAYWHITE);
    if(gameMode_==GameMode::Endless)
        render::DrawTextShadow(TextFormat("Score: %d",endlessState_.score),8,34,10,{255,235,120,255});
    else
        render::DrawTextShadow(TextFormat("%.12s | %s",currentMap_.name.c_str(),game::DifficultyName(selectedDifficulty_)),8,34,10,{210,210,220,255});
    EndMode2D();
    BeginMode2D(hudRight);
    int wi2=(int)playerWeapon_;
    game::WeaponSpec wsp=game::GetWeaponSpec(playerWeapon_,params_);
    float rp=reloading_?1.0f-(reloadTimer_/wsp.reloadTime):0;
    ui::DrawWeaponHUD(playerWeapon_,{(float)VIRTUAL_W-136,4,128,24},ammo_,reloading_,rp);
    ui::DrawAmmoDisplay(ammo_[wi2],wsp.magSize,VIRTUAL_W-136,32,reloading_,rp);
    
    EndMode2D();
    BeginMode2D(hudLeft);
    // Shield HUD
    if (shieldCd_ > 0.0f) {
        float sp = 1.0f - (shieldCd_ / 30.0f);
        render::DrawTextShadow(TextFormat("Escudo: %.0f%%", sp*100), 8, 46, 10, {180, 180, 190, 255});
    } else {
        render::DrawTextShadow(TextFormat("Escudo: %.0f/100", shieldHp_), 8, 46, 10, {100, 200, 255, 255});
    }

    // Dash cooldown indicator
    if(dashCd_>0){float dp=1-(dashCd_/0.8f);render::DrawTextShadow(TextFormat("Dash: %.0f%%",dp*100),8,58,10,{180,180,190,255});}
    else render::DrawTextShadow("Dash: LISTO",8,58,10,{120,220,160,255});
    if(playerOnLadder_) render::DrawTextShadow("ESCALERA",8,70,10,{180,150,60,255});
    EndMode2D();
    if (isHosting_ || isClient_) {
        const char* role = isHosting_ ? "HOST LAN" : "CLIENTE LAN";
        render::DrawTextShadow(role, 8, 86, 10, isHosting_ ? Color{255,235,120,255} : Color{120,200,255,255});
        if (!player_.alive)
            render::DrawTextShadow("Reapareciendo...", 112, 88, 12, {255,235,120,255});
    }
    if(scene_==Scene::GameOver || onlineGameOver_){
        bool win=onlineGameOver_ ? onlineVictory_ : player_.alive;
        render::DrawTextShadow(win?"VICTORIA":"DERROTA",120,74,16,win?Color{80,220,140,255}:Color{230,80,90,255});
        render::DrawTextShadow(onlineGameOver_ ? "ESC: opciones / salir" : "R: reiniciar | ESC: menu",
                               onlineGameOver_ ? 104 : 84,102,10,RAYWHITE);
        if(gameMode_==GameMode::Endless) render::DrawTextShadow(TextFormat("Score final: %d",endlessState_.score),100,118,10,{255,235,120,255});
    }
    if (!chatOpen_)
        render::DrawTextShadow("WASD | Espacio | Shift | R | T chat | ESC",4,169,10,{225,225,235,255});

    // Chat overlay (bottom-left)
    {
        const int maxVisible = 4;
        int total = (int)chatMessages_.size();
        int start = std::max(0, total - maxVisible);
        int count = total - start;
        if (count > 0 || chatOpen_) {
            int boxY = 146 - count * 11;
            DrawRectangle(3, boxY - 2, 230, count * 11 + 4, {0,0,0,150});
            for (int i = 0; i < count; i++) {
                const auto& e = chatMessages_[start + i];
                char buf[80];
                snprintf(buf, sizeof(buf), "%s: %s", e.sender.c_str(), e.text.c_str());
                render::DrawTextShadow(buf, 5, boxY + i*11, 10, {235,235,245,255});
            }
        }
        if (chatOpen_) {
            DrawRectangle(3, 148, 230, 16, {20,20,40,235});
            DrawRectangleLines(3, 148, 230, 16, {100,150,255,255});
            std::string display = "> " + chatInput_;
            if ((int)(menuTime_*2)%2==0) display += '|';
            render::DrawTextShadow(display.substr(0, 38).c_str(), 5, 151, 10, {190,225,255,255});
            render::DrawTextShadow("Enter: enviar | Esc: cancelar", 3, 168, 10, {185,185,205,255});
        }
    }
    // Crosshair
    float cs2=4+0.8f*std::sin(menuTime_*10);
    DrawLine((int)(mv.x-cs2),(int)mv.y,(int)(mv.x+cs2),(int)mv.y,{255,235,120,255});
    DrawLine((int)mv.x,(int)(mv.y-cs2),(int)mv.x,(int)(mv.y+cs2),{255,235,120,255});
}

void GameApp::Render() {
    // Preserve the last completed frame before drawing a newly selected scene.
    // Scene state changes stay immediate; only their presentation is blended.
    if (hasRenderedFrame_ && scene_ != renderedScene_ && transitionRt_.id) {
        BeginTextureMode(transitionRt_);
        ClearBackground(BLANK);
        Rectangle oldSource{0, 0, (float)rt_.texture.width, -(float)rt_.texture.height};
        Rectangle oldTarget{0, 0, (float)VIRTUAL_W, (float)VIRTUAL_H};
        DrawTexturePro(rt_.texture, oldSource, oldTarget, {0, 0}, 0.0f, WHITE);
        EndTextureMode();

        sceneTransitionDirection_ = TransitionDirection(renderedScene_, scene_);
        sceneTransitionT_ = sceneTransitionDuration_;
    }
    renderedScene_ = scene_;

    BeginTextureMode(rt_);
    float flash=hitFlash_>0?math::EaseOutCubic(math::Saturate(hitFlash_/0.12f)):0;
    Color bgA=math::LerpColor({18,16,22,255},{40,16,16,255},flash);
    Color bgB=math::LerpColor({24,22,32,255},{70,24,24,255},flash);
    for(int y=0;y<VIRTUAL_H;y+=4){float t=(float)y/(VIRTUAL_H-1);DrawRectangle(0,y,VIRTUAL_W,4,math::LerpColor(bgA,bgB,t));}
    bool isMenu=(scene_==Scene::MenuMain||scene_==Scene::MenuName||scene_==Scene::MenuPlay||scene_==Scene::MenuMap||scene_==Scene::MenuDifficulty||scene_==Scene::MenuMultiplayer||scene_==Scene::Lobby);
    if(isMenu) RenderMenu();
    else if(scene_==Scene::Editor) RenderEditor();
#ifdef ARENA_ADMIN
    else if (scene_==Scene::Cosmetics) cosmeticEditor_.Draw();
#endif
    else RenderPlaying();
    if (optionsOpen_) RenderOptions();
    EndTextureMode();
    BeginDrawing();
    ClearBackground(BLACK);
    Viewport vp=ComputeViewport(GetScreenWidth(),GetScreenHeight());
    Rectangle src{0,0,(float)rt_.texture.width,-(float)rt_.texture.height};
    DrawTexturePro(rt_.texture,src,vp.dest,{0,0},0,WHITE);

    if (sceneTransitionT_ > 0.0f && transitionRt_.id) {
        float progress = 1.0f - sceneTransitionT_ / sceneTransitionDuration_;
        float reveal = SmoothStep(progress);
        float oldAlpha = 1.0f - reveal;

        Rectangle transitionSrc{0, 0,
                                (float)transitionRt_.texture.width,
                                -(float)transitionRt_.texture.height};
        Rectangle transitionDest = vp.dest;
        transitionDest.x += sceneTransitionDirection_ * vp.dest.width * 0.035f * reveal;

        BeginScissorMode((int)vp.dest.x, (int)vp.dest.y,
                         (int)vp.dest.width, (int)vp.dest.height);
        DrawTexturePro(transitionRt_.texture, transitionSrc, transitionDest,
                       {0, 0}, 0.0f, ColorAlpha(WHITE, oldAlpha));

        // A very light midpoint veil makes unrelated screens (game/editor/menu)
        // blend cleanly without hiding the pixel art at either endpoint.
        float veil = std::sin(std::clamp(progress, 0.0f, 1.0f) * PI) * 0.12f;
        DrawRectangleRec(vp.dest, ColorAlpha(BLACK, veil));
        EndScissorMode();
    }
    EndDrawing();
    hasRenderedFrame_ = true;
}

}  // namespace ac::app

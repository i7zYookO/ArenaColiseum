// Winsock must come before windows.h / raylib
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#ifdef Rectangle
#undef Rectangle
#endif
#ifdef ShowCursor
#undef ShowCursor
#endif
#endif
#include "net/NetHost.h"
#include "net/NetClient.h"
#include "app/GameApp.h"
#include "raymath.h"
#include "core/MathUtil.h"
#include "core/Viewport.h"
#include "world/MapIO.h"
#include "world/Collision.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <system_error>

using namespace ac::cfg;

namespace ac::app {

void GameApp::InitAmmo() {
    for (int i = 0; i < 4; i++) {
        auto wt = static_cast<game::WeaponType>(i);
        ammo_[i] = game::GetWeaponSpec(wt, params_).magSize;
    }
    reloading_ = false; reloadTimer_ = 0;
}

void GameApp::Init() {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(VIRTUAL_W * 4, VIRTUAL_H * 4, "Arena Coliseum");
    ToggleBorderlessWindowed();
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);
    rt_ = LoadRenderTexture(VIRTUAL_W, VIRTUAL_H);
    SetTextureFilter(rt_.texture, TEXTURE_FILTER_POINT);
    transitionRt_ = LoadRenderTexture(VIRTUAL_W, VIRTUAL_H);
    SetTextureFilter(transitionRt_.texture, TEXTURE_FILTER_POINT);
    assets_.Load();
    cosmetics_.Load();
    settings_.Load(); ApplySettings();
#ifndef ARENA_ADMIN
    updater_.Check();
#endif
    for (int i = 0; i < kNumPlayerColors; ++i)
        playerPaletteTex_[i] = render::MakeDudeTexture(kPlayerColors[i], kPlayerAccents[i]);
    maps_ = world::BuildMaps();
    params_ = game::GetDifficultyParams(selectedDifficulty_);
    currentMap_ = maps_[0];
    cam_.zoom = 1.0f;
    cam_.offset = Vector2{VIRTUAL_W*0.5f, VIRTUAL_H*0.5f};
    editCam_.zoom = 1.0f;
    editCam_.offset = Vector2{VIRTUAL_W*0.5f, VIRTUAL_H*0.5f};
    editCam_.target = Vector2{cfg::EDITOR_MAX_W*TILE*0.5f, cfg::EDITOR_MAX_H*TILE*0.5f};
    hasCustomMap_ = world::LoadMapFromFile("custom_map.acmap", customMap_);
    if (hasCustomMap_) maps_.push_back(customMap_);
    editMap_ = hasCustomMap_ ? customMap_ : maps_[0];
    world::PadMapForEditor(editMap_);
    if (!hasCustomMap_) world::StampDefaultFloor(editMap_);
    world::FindMovingGroups(editMap_);
    for (size_t i = 0; i < menuStars_.size(); i++) {
        menuStars_[i] = Vector2{(float)GetRandomValue(0,VIRTUAL_W-1),(float)GetRandomValue(0,VIRTUAL_H-1)};
        menuStarSpd_[i] = (float)GetRandomValue(10,45)/10.0f;
    }
}

void GameApp::Shutdown() {
    LeaveOnlineSession();
    if (playerTex_.id) { UnloadTexture(playerTex_); playerTex_ = {}; }
    for (auto& texture : playerPaletteTex_) {
        if (texture.id) UnloadTexture(texture);
        texture = {};
    }
    cosmetics_.Unload();
    assets_.Unload();
    if (transitionRt_.id) UnloadRenderTexture(transitionRt_);
    UnloadRenderTexture(rt_);
    CloseWindow();
}

static Vector2 FindRandomSpawnOnPlatform(const world::Map& map, Vector2 fallback) {
    int W = world::MapWidth(map); int H = world::MapHeight(map);
    std::vector<Vector2> candidates;
    for (int ty = 1; ty < H; ++ty)
        for (int tx = 0; tx < W; ++tx)
            if ((world::IsSolid(map,tx,ty)||world::IsPlatform(map,tx,ty)) && !world::IsSolid(map,tx,ty-1))
                candidates.push_back({(float)(tx*cfg::TILE),(float)(ty*cfg::TILE-14.0f)});
    if (candidates.empty()) return fallback;
    return candidates[GetRandomValue(0,(int)candidates.size()-1)];
}

void GameApp::ResetRun() {
    // Regenerate player texture with selected color
    if (playerTex_.id) { UnloadTexture(playerTex_); playerTex_ = {}; }
    playerTex_ = render::MakeDudeTexture(kPlayerColors[playerColorIdx_], kPlayerAccents[playerColorIdx_]);

    chatMessages_.clear(); chatOpen_ = false; chatInput_.clear();
    params_ = game::GetDifficultyParams(selectedDifficulty_);
    projectiles_.clear(); particles_.clear(); grenades_.clear(); explosions_.clear(); pickups_.clear();
    
    if (gameMode_ == GameMode::Endless) {
        world::InitEndless(currentMap_, endlessState_);
        endlessSpawnTimer_ = 0;
    } else {
        currentMap_ = maps_[selectedMap_];
    }
    world::FindMovingGroups(currentMap_);
    world::InitMovingBlocksRuntime(currentMap_);
    player_ = {};
    player_.pos = currentMap_.playerSpawn;
    player_.size = Vector2{12,14};
    const bool onlineMatch = isHosting_ || isClient_;
    if (gameMode_ == GameMode::Arena && !onlineMatch) {
        for (int i = 0; i < 4; i++) {
            float px = (float)GetRandomValue(20, world::MapWidth(currentMap_)*cfg::TILE - 20);
            pickups_.push_back({Vector2{px, 40.0f}, 6.0f, 20, true, 0.0f});
        }
    }
    playerAimPoint_={player_.pos.x+100,player_.pos.y+7};
    player_.hp = params_.playerHp;
    player_.alive = true;
    coyoteT_=0; jumpBufT_=0; jumpHeld_=false;
    jumpsLeft_=2; wallSliding_=false; wallDir_=0;
    dashCd_=0; dashTimer_=0; dashing_=false; facing_=1;
    playerOnLadder_=false; playerLadderIgnore_=false;
    playerDropDown_=false; dropDownTimer_=0;
    camShake_=0; camShakeT_=0; hitFlash_=0;
    cam_.target = Vector2{player_.pos.x+player_.size.x*0.5f, player_.pos.y+player_.size.y*0.5f};
    if (gameMode_ == GameMode::Arena && !onlineMatch) ent::SpawnBots(bots_, currentMap_, params_);
    else bots_.clear();
    InitAmmo();
    playerWeapon_ = game::WeaponType::Rifle;
    networkPlayers_ = {};
    networkAim_ = {};
    networkWeapons_ = {};
    networkPlayerActive_ = {};
    networkShieldActive_ = {};
    networkShootCd_ = {};
    networkShieldHp_.fill(100.0f);
    networkShieldCd_ = {}; networkShieldQuiet_ = {}; networkInputAge_ = {}; networkLastSequence_ = {};
    networkRespawnTimer_ = {};
    shieldHp_ = 100; shieldCd_ = 0; shieldNoDamageTimer_ = 0; shieldActive_ = false;
    netSnapshotAccumulator_ = 0.0f;
    netServerTick_ = 0;
    netInputSequence_ = 0;
    netLastAppliedTick_ = 0;
    onlineGameOver_ = false;
    onlineVictory_ = false;

    if (isHosting_) {
        networkPlayers_[0] = player_;
        networkPlayerActive_[0] = true;
    } else if (isClient_ && netClient_) {
        const int slot = std::clamp<int>(netClient_->GetMySlot(), 0, net::MAX_PLAYERS - 1);
        player_.pos.x += static_cast<float>(slot * 14);
        world::ClampToMap(currentMap_, player_.pos);
        cam_.target = Vector2{player_.pos.x + player_.size.x * 0.5f,
                              player_.pos.y + player_.size.y * 0.5f};
        networkPlayers_[slot] = player_;
        networkPlayerActive_[slot] = true;
    }
    scene_ = Scene::Playing;
}

void GameApp::LeaveOnlineSession() {
    if (netHost_) {
        netHost_->Stop();
        netHost_.reset();
    }
    if (netClient_) {
        netClient_->Disconnect(false);
        netClient_.reset();
    }
    isHosting_ = false;
    isClient_ = false;
    joinInfoSent_ = false;
    networkPlayerActive_.fill(false);
    onlineGameOver_ = false;
}

void GameApp::Run() {
    Init();
    while (!WindowShouldClose()) {
        float dt = std::min(GetFrameTime(),0.05f);
        if (IsKeyPressed(KEY_F11)) ToggleBorderlessWindowed();
        Viewport vp = ComputeViewport(GetScreenWidth(), GetScreenHeight());
        menuTime_ += dt;
        updater_.Poll(dt);
        sceneTransitionT_ = std::max(0.0f, sceneTransitionT_ - dt);
        ent::UpdateParticles(particles_, dt);
        menuMsgT_ = std::max(0.0f, menuMsgT_-dt);
        if (menuMsgT_ <= 0) menuMsg_.clear();

        ui::UIContext ui;
        ui.mouse = GetMouseVirtual(vp);
        ui.mouse.x = std::clamp(ui.mouse.x, 0.0f, (float)VIRTUAL_W);
        ui.mouse.y = std::clamp(ui.mouse.y, 0.0f, (float)VIRTUAL_H);
        // A click that opened the new screen must not also activate a control
        // while the previous screen is still visually fading away.
        ui.mousePressed = sceneTransitionT_ <= 0.0f && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        ui.modalOpen = mapPickerOpen_ || editorDialogOpen_;

        bool isMenu = (scene_==Scene::MenuMain||scene_==Scene::MenuName||scene_==Scene::MenuPlay||scene_==Scene::MenuMap||scene_==Scene::MenuDifficulty||scene_==Scene::MenuMultiplayer||scene_==Scene::Lobby);
        if (isMenu) {
            // Play/update menu music
            if (assets_.menuMusicLoaded) {
                if (!IsMusicStreamPlaying(assets_.menuMusic)) PlayMusicStream(assets_.menuMusic);
                UpdateMusicStream(assets_.menuMusic);
            }
            for (size_t i = 0; i < menuStars_.size(); i++) {
                menuStars_[i].x -= menuStarSpd_[i]*18.0f*dt;
                menuStars_[i].y += std::sin(menuTime_*0.8f+(float)i)*0.02f;
                if (menuStars_[i].x < -2) { menuStars_[i].x = (float)(VIRTUAL_W+2); menuStars_[i].y = (float)GetRandomValue(0,VIRTUAL_H-1); }
            }
        } else {
            if (assets_.menuMusicLoaded && IsMusicStreamPlaying(assets_.menuMusic)) StopMusicStream(assets_.menuMusic);
        }

        bool toggledOptions = false;
        if (IsKeyPressed(KEY_ESCAPE) && !chatOpen_ && (scene_==Scene::Playing || scene_==Scene::GameOver || scene_==Scene::MenuMain)) {
            optionsOpen_ = !optionsOpen_; toggledOptions = true;
        }
        const bool optionsWereOpen = optionsOpen_;
        if (optionsOpen_ && !toggledOptions) UpdateOptions(dt,ui);
        // Consume the click/key that closes the modal. Otherwise it can also
        // activate the main-menu button occupying the same screen position.
        if (optionsWereOpen || optionsOpen_ || toggledOptions) {
            if (scene_==Scene::Playing && (isHosting_ || isClient_)) UpdatePlaying(dt,ui);
        } else if (scene_==Scene::MenuMain||scene_==Scene::MenuName||scene_==Scene::MenuPlay||scene_==Scene::MenuMap||scene_==Scene::MenuDifficulty||scene_==Scene::MenuMultiplayer||scene_==Scene::Lobby)
            UpdateMenu(dt, ui);
#ifdef ARENA_ADMIN
        else if (scene_==Scene::Cosmetics) {
            if (cosmeticEditor_.Update(dt,ui)) { cosmetics_.ReloadLocal(); scene_=Scene::MenuMain; }
        }
#endif
        else if (scene_==Scene::Editor)
            UpdateEditor(dt, ui);
        else if (scene_==Scene::Playing)
            UpdatePlaying(dt, ui);
        else if (scene_==Scene::GameOver) {
            if (IsKeyPressed(KEY_R)) ResetRun();
            if (IsKeyPressed(KEY_ESCAPE)) { LeaveOnlineSession(); scene_ = Scene::MenuMain; }
        }
        if (quitRequested_) break;
        if (scene_==Scene::MenuMap||scene_==Scene::MenuDifficulty) currentMap_ = maps_[selectedMap_];
        Render();
    }
    Shutdown();
}

void GameApp::PlayMenuBlip() {
    if (assets_.sfxMenuBlip.frameCount > 0) PlaySound(assets_.sfxMenuBlip);
}

void GameApp::PasteToString(std::string& s, size_t maxLen, bool ipv4EndpointOnly) {
    const char* clip = GetClipboardText();
    if (!clip) return;
    for (const char* p = clip; *p; ++p) {
        if (s.size() >= maxLen) break;
        char c = *p;
        bool ok = ipv4EndpointOnly
            ? ((c >= '0' && c <= '9') || c == '.' ||
               (c == ':' && s.find(':') == std::string::npos))
            : (c >= 32 && c < 127);
        if (ok) s += c;
    }
}

bool GameApp::ParseJoinEndpoint(const std::string& endpoint, std::string& host, uint16_t& port) {
    host.clear();
    port = net::DEFAULT_PORT;
    if (endpoint.empty()) return false;

    const size_t colon = endpoint.find(':');
    const std::string candidateHost = endpoint.substr(0, colon);
    if (candidateHost.empty()) return false;
    for (const char c : candidateHost)
        if ((c < '0' || c > '9') && c != '.') return false;

    if (colon == std::string::npos) {
        host = candidateHost;
        return true;
    }
    if (colon + 1 == endpoint.size() ||
        endpoint.find(':', colon + 1) != std::string::npos)
        return false;

    const std::string portText = endpoint.substr(colon + 1);
    unsigned int parsedPort = 0;
    const auto result = std::from_chars(
        portText.data(), portText.data() + portText.size(), parsedPort);
    if (result.ec != std::errc{} ||
        result.ptr != portText.data() + portText.size() ||
        parsedPort < 1 || parsedPort > 65535)
        return false;

    host = candidateHost;
    port = static_cast<uint16_t>(parsedPort);
    return true;
}

GameApp::GameApp() = default;
GameApp::~GameApp() = default;

void GameApp::UpdateMenu(float dt, const ui::UIContext& ui) {
    if (scene_ == Scene::MenuMain) {
        if (ui.mousePressed && CheckCollisionPointRec(ui.mouse,{286,4,30,30})) {
#ifdef ARENA_ADMIN
            menuMsg_="Admin: usa Release para publicar"; menuMsgT_=3;
#else
            if (updater_.state==ac::UpdateService::State::Outdated) {
                if (updater_.LaunchUpdater()) quitRequested_=true;
            } else updater_.Check();
#endif
            return;
        }
        if (ui::UpdateButton(btnPlay_, ui, false, dt)||IsKeyPressed(KEY_ENTER)) { PlayMenuBlip(); gameMode_=GameMode::Arena; scene_=Scene::MenuPlay; }
        if (ui::UpdateButton(btnMultiplayer_, ui, false, dt)) { PlayMenuBlip(); scene_=Scene::MenuName; }
#ifdef ARENA_ADMIN
        if (ui::UpdateButton(btnAdmin_,ui,false,dt)) { cosmeticEditor_.Open(); scene_=Scene::Cosmetics; }
#endif
        if (ui::UpdateButton(btnOptions_, ui, false, dt)) { PlayMenuBlip(); optionsOpen_=true; }
        if (ui::UpdateButton(btnEditor_, ui, false, dt)) { PlayMenuBlip(); scene_ = Scene::Editor; }
        if (ui::UpdateButton(btnQuit_, ui, false, dt)) { PlayMenuBlip(); quitRequested_ = true; }
    } else if (scene_ == Scene::MenuName) {
        // Name input
        if (typingName_) {
            int key = GetCharPressed();
            while (key > 0) {
                if (playerName_.size() < 15 && key >= 32 && key < 127) playerName_ += (char)key;
                key = GetCharPressed();
            }
            if (IsKeyPressed(KEY_BACKSPACE) && !playerName_.empty()) playerName_.pop_back();
            if (IsKeyPressed(KEY_ENTER)) typingName_ = false;
            if ((IsKeyDown(KEY_LEFT_CONTROL)||IsKeyDown(KEY_RIGHT_CONTROL)) && IsKeyPressed(KEY_V))
                PasteToString(playerName_, 15, false);
        }
        Rectangle nameRect{84,96,152,16};
        if (CheckCollisionPointRec(ui.mouse, nameRect) && ui.mousePressed) typingName_ = true;
        else if (ui.mousePressed) typingName_ = false;

        // Color swatches — 8 squares centered horizontally
        for (int i = 0; i < kNumPlayerColors; i++) {
            Rectangle sr{97.0f + i*16.0f, 122.0f, 14.0f, 14.0f};
            if (CheckCollisionPointRec(ui.mouse, sr) && ui.mousePressed) {
                playerColorIdx_ = i; PlayMenuBlip();
            }
        }
        btnContinue_.rect = {84,144,152,20}; btnContinue_.text="Continuar";
        if (ui::UpdateButton(btnContinue_, ui, false, dt)||IsKeyPressed(KEY_ENTER)) {
            PlayMenuBlip();
            if (playerName_.empty()) playerName_ = "Jugador";
            typingName_ = false;
            scene_ = Scene::MenuMultiplayer;
        }
        if (ui::UpdateButton(btnBack_, ui, false, dt)||IsKeyPressed(KEY_ESCAPE)) {
            PlayMenuBlip(); scene_ = Scene::MenuMain;
        }
    } else if (scene_ == Scene::MenuMultiplayer) {
        bool connecting = netClient_ &&
            (netClient_->GetState() == net::ClientState::Connecting ||
             netClient_->GetState() == net::ClientState::AwaitingLobby);

        // Finish the ENet handshake incrementally so the window keeps drawing
        // and responding while an unreachable host times out.
        if (connecting) {
            netClient_->Poll();
            if (netClient_->GetState() == net::ClientState::AwaitingLobby &&
                !joinInfoSent_) {
                netClient_->SendJoinInfo(playerName_, (uint8_t)playerColorIdx_);
                joinInfoSent_ = true;
            }
            // LobbyUpdate and GameStart can arrive in the same Poll(). Treat
            // both as a completed join; the Lobby scene will apply GameStart
            // on its next update instead of leaving the client in this menu.
            if (netClient_->GetState() == net::ClientState::InLobby ||
                netClient_->GetState() == net::ClientState::Playing) {
                if (!joinInfoSent_)
                    netClient_->SendJoinInfo(playerName_, (uint8_t)playerColorIdx_);
                joinInfoSent_ = true;
                lobbyStatus_ = "Conectado!";
                scene_ = Scene::Lobby;
                return;
            }
            if (netClient_->GetState() == net::ClientState::Disconnected) {
                lobbyStatus_ = netClient_->GetLastError();
                netClient_.reset();
                isClient_ = false;
                connecting = false;
            }
        }

        // LAN connections use a numeric IPv4, which is parsed without a DNS
        // lookup. This also makes it clear that 127.0.0.1 is not for another PC.
        if (typingIP_ && !connecting) {
            int key = GetCharPressed();
            while (key > 0) {
                const bool validChar = (key >= '0' && key <= '9') || key == '.' ||
                    (key == ':' && joinIP_.find(':') == std::string::npos);
                if (validChar && joinIP_.size() < 21) joinIP_ += (char)key;
                key = GetCharPressed();
            }
            if (IsKeyPressed(KEY_BACKSPACE) && !joinIP_.empty()) joinIP_.pop_back();
            if (IsKeyPressed(KEY_ENTER)) typingIP_ = false;
            if ((IsKeyDown(KEY_LEFT_CONTROL)||IsKeyDown(KEY_RIGHT_CONTROL)) && IsKeyPressed(KEY_V))
                PasteToString(joinIP_, 21, true);
        }
        Rectangle ipRect{84,135,152,16};
        if (!connecting && CheckCollisionPointRec(ui.mouse, ipRect) && ui.mousePressed) typingIP_ = true;
        else if (ui.mousePressed && !CheckCollisionPointRec(ui.mouse, ipRect)) typingIP_ = false;

        if (!connecting && ui::UpdateButton(btnHost_, ui, false, dt)) {
            PlayMenuBlip();
            // The LAN MVP uses a built-in deterministic setup so every peer
            // is guaranteed to own the same map data.
            selectedMap_ = 0;
            selectedDifficulty_ = game::Difficulty::Medium;
            netHost_ = std::make_unique<net::NetHost>();
            netHost_->SetHostName(playerName_);
            netHost_->SetHostColor((uint8_t)playerColorIdx_);
            if (netHost_->Start()) {
                isHosting_ = true; isClient_ = false;
                lobbyStatus_ = "Esperando jugadores en puerto 7777...";
                scene_ = Scene::Lobby;
            } else {
                lobbyStatus_ = netHost_->GetLastError(); netHost_.reset();
            }
        }
        if (!connecting && ui::UpdateButton(btnJoin_, ui, false, dt)) {
            PlayMenuBlip();
            std::string host;
            uint16_t port = net::DEFAULT_PORT;
            if (!ParseJoinEndpoint(joinIP_, host, port)) {
                lobbyStatus_ = "Servidor invalido";
            } else {
                netClient_ = std::make_unique<net::NetClient>();
                lobbyStatus_ = "Conectando a " + joinIP_;
                if (netClient_->BeginConnect(host, port)) {
                    isClient_ = true;
                    isHosting_ = false;
                    joinInfoSent_ = false;
                    typingIP_ = false;
                    connecting = true;
                } else {
                    lobbyStatus_ = netClient_->GetLastError(); netClient_.reset();
                }
            }
        }
        if (ui::UpdateButton(btnBack_, ui, false, dt)||IsKeyPressed(KEY_ESCAPE)) {
            PlayMenuBlip();
            if (connecting) {
                LeaveOnlineSession();
                lobbyStatus_ = "Conexion cancelada";
            } else {
                scene_ = Scene::MenuName;
            }
        }
    } else if (scene_ == Scene::Lobby) {
        // Poll network
        if (isHosting_ && netHost_) {
            netHost_->Poll();
            lobbyStatus_ = "Jugadores: " + std::to_string(netHost_->GetPlayerCount()) + "/" + std::to_string(net::MAX_PLAYERS);
            btnLobbyStart_.rect = {84,138,152,20};  // sync with render layout
            if (ui::UpdateButton(btnLobbyStart_, ui, false, dt) && netHost_->GetPlayerCount() >= 2) {
                PlayMenuBlip();
                netHost_->BroadcastGameStart((uint8_t)selectedMap_, (uint8_t)selectedDifficulty_);
                gameMode_ = GameMode::Arena;
                ResetRun();
                lobbyStatus_ = "Partida iniciada!";
            }
        }
        if (isClient_ && netClient_) {
            netClient_->Poll();
            if (netClient_->GetState() == net::ClientState::Disconnected) {
                lobbyStatus_ = "Desconectado del servidor";
                netClient_.reset();
                isClient_ = false;
                scene_ = Scene::MenuMultiplayer;
            } else {
                auto& info = netClient_->GetLobbyInfo();
                lobbyStatus_ = "Lobby: " + std::to_string(info.playerCount) + "/" + std::to_string(net::MAX_PLAYERS) + " jugadores | Tu slot: " + std::to_string(info.yourSlot + 1);
            }
            if (netClient_ && netClient_->HasGameStarted()) {
                PlayMenuBlip();
                const auto& start = netClient_->GetGameStartInfo();
                if (start.mapIndex < maps_.size()) selectedMap_ = start.mapIndex;
                if (start.difficulty <= static_cast<uint8_t>(game::Difficulty::Hard))
                    selectedDifficulty_ = static_cast<game::Difficulty>(start.difficulty);
                gameMode_ = GameMode::Arena;
                ResetRun();
            }
        }
        if (ui::UpdateButton(btnBack_, ui, false, dt)||IsKeyPressed(KEY_ESCAPE)) {
            PlayMenuBlip();
            LeaveOnlineSession();
            scene_ = Scene::MenuMultiplayer;
        }
    } else if (scene_ == Scene::MenuPlay) {
        btnContinue_.rect={84,80,152,22}; btnContinue_.text="Map";
        if (ui::UpdateButton(btnEndless_,ui,false,dt)) { gameMode_=GameMode::Endless; scene_=Scene::MenuDifficulty; }
        if (ui::UpdateButton(btnContinue_, ui, false, dt)||IsKeyPressed(KEY_ENTER)) { PlayMenuBlip(); gameMode_=GameMode::Arena; scene_ = Scene::MenuMap; }
        if (ui::UpdateButton(btnBack_, ui, false, dt)||IsKeyPressed(KEY_ESCAPE)) { PlayMenuBlip(); scene_ = Scene::MenuMain; }
    } else if (scene_ == Scene::MenuMap) {
        if (mapPickerOpen_) {
            ui::UpdateTextInput(mapPickerFilename_, 28);
            Rectangle lr{66,98,188,40}; float rh=11; int mr=(int)(lr.height/rh);
            int ms=std::max(0,(int)mapPickerFiles_.size()-mr);
            float wh=GetMouseWheelMove();
            if (wh!=0&&CheckCollisionPointRec(ui.mouse,lr)) mapPickerScroll_=std::clamp(mapPickerScroll_-(wh>0?1:-1),0,ms);
            for (int i=0;i<mr;i++) { int idx=mapPickerScroll_+i; if(idx>=(int)mapPickerFiles_.size()) break;
                Rectangle r{lr.x,lr.y+i*rh,lr.width,rh};
                if (CheckCollisionPointRec(ui.mouse,r)&&ui.mousePressed) { mapPickerFilename_=mapPickerFiles_[idx]; mapPickerPick_=idx; }
            }
            if (ui::UpdateButton(pickCancel_,ui,false,dt,true)||IsKeyPressed(KEY_ESCAPE)) mapPickerOpen_=false;
            if (ui::UpdateButton(pickOk_,ui,false,dt,true)||IsKeyPressed(KEY_ENTER)) {
                world::Map ld; if(!mapPickerFilename_.empty()&&world::LoadMapFromFile(mapPickerFilename_,ld)){
                    customMap_=ld;hasCustomMap_=true;if(maps_.size()>=4)maps_[3]=customMap_;else maps_.push_back(customMap_);
                    selectedMap_=3;menuMsg_="Mapa importado";menuMsgT_=1;
                } else {menuMsg_="No se pudo importar";menuMsgT_=1.2f;}
                mapPickerOpen_=false;
            }
        } else {
            float wh=GetMouseWheelMove();
            if (wh!=0) mapGridScroll_=std::clamp(mapGridScroll_-(wh>0?20.0f:-20.0f),0.0f,200.0f);
            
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
                // Only interact if within the visible list area (roughly y=60 to 140)
                if (r.y + thumbH > 60 && r.y < 140) {
                    if (CheckCollisionPointRec(ui.mouse, r) && ui.mousePressed) {
                        selectedMap_ = (int)i;
                    }
                }
            }
            
            btnImport_.rect={126,154,68,18};
            if (ui::UpdateButton(btnImport_,ui,false,dt)) {
                mapPickerOpen_=true;mapPickerFiles_=world::ListMapFiles();
                mapPickerPick_=mapPickerFiles_.empty()?-1:0;mapPickerScroll_=0;
                mapPickerFilename_=mapPickerPick_>=0?mapPickerFiles_[0]:"custom_map.acmap";
            }
            if (!mapPickerOpen_) {
                if (ui::UpdateButton(btnNext_,ui,false,dt)||IsKeyPressed(KEY_ENTER)) { PlayMenuBlip(); scene_=Scene::MenuDifficulty; }
                if (ui::UpdateButton(btnBack_,ui,false,dt)||IsKeyPressed(KEY_ESCAPE)) { PlayMenuBlip(); scene_=Scene::MenuPlay; }
            }
        }
    } else if (scene_ == Scene::MenuDifficulty) {
        Rectangle lp{12,66,150,84};
        btnEasy_.rect={lp.x+8,lp.y+18,lp.width-16,18}; btnMed_.rect={lp.x+8,lp.y+42,lp.width-16,18};
        btnHard_.rect={lp.x+8,lp.y+62,lp.width-16,18};
        if (ui::UpdateButton(btnEasy_,ui,selectedDifficulty_==game::Difficulty::Easy,dt)) { PlayMenuBlip(); selectedDifficulty_=game::Difficulty::Easy; }
        if (ui::UpdateButton(btnMed_,ui,selectedDifficulty_==game::Difficulty::Medium,dt)) { PlayMenuBlip(); selectedDifficulty_=game::Difficulty::Medium; }
        if (ui::UpdateButton(btnHard_,ui,selectedDifficulty_==game::Difficulty::Hard,dt)) { PlayMenuBlip(); selectedDifficulty_=game::Difficulty::Hard; }
        if (ui::UpdateButton(btnStart_,ui,false,dt)||IsKeyPressed(KEY_ENTER)) { PlayMenuBlip(); ResetRun(); }
        if (ui::UpdateButton(btnBack_,ui,false,dt)||IsKeyPressed(KEY_ESCAPE)) { PlayMenuBlip(); scene_=gameMode_==GameMode::Endless?Scene::MenuPlay:Scene::MenuMap; }
    }
}

void GameApp::UpdateEditor(float dt, ui::UIContext& ui) {
    editorMsgT_=std::max(0.0f,editorMsgT_-dt);
    if (editorMsgT_<=0) editorMsg_.clear();
    bool mouseDown=sceneTransitionT_<=0.0f && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    bool mouseDownR=sceneTransitionT_<=0.0f && IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
    float cs=220;
    if (IsKeyDown(KEY_LEFT)) editCam_.target.x-=cs*dt;
    if (IsKeyDown(KEY_RIGHT)) editCam_.target.x+=cs*dt;
    if (IsKeyDown(KEY_UP)) editCam_.target.y-=cs*dt;
    if (IsKeyDown(KEY_DOWN)) editCam_.target.y+=cs*dt;
    float wh=GetMouseWheelMove();
    if (wh!=0) editCam_.zoom=std::clamp(editCam_.zoom+wh*0.15f,0.5f,3.0f);
    if (!editorDialogOpen_) {
        ui.modalOpen=false;
        if (ui::UpdateButton(edTabBuild_,ui,editorTab_==EditorTab::Build,dt)) editorTab_=EditorTab::Build;
        if (ui::UpdateButton(edTabEntities_,ui,editorTab_==EditorTab::Entities,dt)) editorTab_=EditorTab::Entities;
        if (ui::UpdateButton(edTabSystem_,ui,editorTab_==EditorTab::System,dt)) editorTab_=EditorTab::System;
        if (editorTab_==EditorTab::Build) {
            edBlock_.rect={8,8,56,18}; edErase_.rect={68,8,48,18};
            edStair_.rect={120,8,56,18}; edPlatform_.rect={180,8,52,18}; edMoving_.rect={236,8,52,18};
            if (ui::UpdateButton(edBlock_,ui,editorTool_==EditorTool::Block,dt)) editorTool_=EditorTool::Block;
            if (ui::UpdateButton(edErase_,ui,editorTool_==EditorTool::Erase,dt)) editorTool_=EditorTool::Erase;
            if (ui::UpdateButton(edStair_,ui,editorTool_==EditorTool::Stair,dt)) editorTool_=EditorTool::Stair;
            if (ui::UpdateButton(edPlatform_,ui,editorTool_==EditorTool::Platform,dt)) editorTool_=EditorTool::Platform;
            if (ui::UpdateButton(edMoving_,ui,editorTool_==EditorTool::Moving,dt)) editorTool_=EditorTool::Moving;
        } else if (editorTab_==EditorTab::Entities) {
            edPlayer_.rect={8,8,120,18}; edBot_.rect={136,8,88,18};
            if (ui::UpdateButton(edPlayer_,ui,editorTool_==EditorTool::PlayerSpawn,dt)) editorTool_=EditorTool::PlayerSpawn;
            if (ui::UpdateButton(edBot_,ui,editorTool_==EditorTool::BotSpawn,dt)) editorTool_=EditorTool::BotSpawn;
        } else {
            edNew_.rect={8,8,64,18};edSave_.rect={76,8,64,18};edLoad_.rect={144,8,64,18};
            edTest_.rect={212,8,64,18};edPan_.rect={280,8,32,18};edBackBtn_.rect={280,30,32,16};
            if (ui::UpdateButton(edPan_,ui,editorTool_==EditorTool::Pan,dt)) editorTool_=EditorTool::Pan;
            if (ui::UpdateButton(edNew_,ui,false,dt)) {
                editMap_=world::MakeBlankMap("Custom"); world::StampDefaultFloor(editMap_);
                editMap_.movingBlocks.clear();
                editCam_.target={cfg::EDITOR_MAX_W*TILE*0.5f,cfg::EDITOR_MAX_H*TILE*0.5f}; editorMsg_="Nuevo mapa"; editorMsgT_=1;
            }
            if (ui::UpdateButton(edSave_,ui,false,dt)){editorDialogOpen_=true;editorDialogSave_=true;editorFiles_=world::ListMapFiles();editorFilePick_=-1;editorFileScroll_=0;}
            if (ui::UpdateButton(edLoad_,ui,false,dt)){editorDialogOpen_=true;editorDialogSave_=false;editorFiles_=world::ListMapFiles();editorFilePick_=-1;editorFileScroll_=0;}
            if (ui::UpdateButton(edTest_,ui,false,dt)||IsKeyPressed(KEY_ENTER)){
                world::CropMap(editMap_);
                customMap_=editMap_;
                world::PadMapForEditor(editMap_);
                hasCustomMap_=true;
                if(maps_.size()>=4) maps_[3]=customMap_;
                else maps_.push_back(customMap_);
                selectedMap_=3;
                gameMode_=GameMode::Arena;
                ResetRun();
            }
            if (ui::UpdateButton(edBackBtn_,ui,false,dt)||IsKeyPressed(KEY_ESCAPE)) scene_=Scene::MenuMain;
        }
        if (IsKeyPressed(KEY_ESCAPE)) scene_=Scene::MenuMain;
    }
    if (editorDialogOpen_) {
        ui.modalOpen=true;
        ui::UpdateTextInput(editorFilename_,28);
        if (ui::UpdateButton(edCancel_,ui,false,dt,true)||IsKeyPressed(KEY_ESCAPE)) editorDialogOpen_=false;
        Rectangle lr{66,98,188,40};float rh=11;int mr=(int)(lr.height/rh);
        int ms2=std::max(0,(int)editorFiles_.size()-mr);
        float w2=GetMouseWheelMove();
        if(w2!=0&&CheckCollisionPointRec(ui.mouse,lr)) editorFileScroll_=std::clamp(editorFileScroll_-(w2>0?1:-1),0,ms2);
        for(int i=0;i<mr;i++){int idx=editorFileScroll_+i;if(idx>=(int)editorFiles_.size())break;
            Rectangle r{lr.x,lr.y+i*rh,lr.width,rh};
            if(CheckCollisionPointRec(ui.mouse,r)&&ui.mousePressed){editorFilename_=editorFiles_[idx];editorFilePick_=idx;}
        }
        if (ui::UpdateButton(edOk_,ui,false,dt,true)||IsKeyPressed(KEY_ENTER)) {
            if (!editorFilename_.empty()) {
                if (editorDialogSave_) {
                    editMap_.name="Custom";
                    world::CropMap(editMap_);
                    if (world::SaveMapToFile(editMap_,editorFilename_)){editorMsg_="Guardado";editorMsgT_=1;
                        world::Map ld;if(world::LoadMapFromFile(editorFilename_,ld)){customMap_=ld;hasCustomMap_=true;if(maps_.size()>=4)maps_[3]=customMap_;else maps_.push_back(customMap_);}
                        editorFiles_=world::ListMapFiles();
                    } else {editorMsg_="Error";editorMsgT_=1;}
                    world::PadMapForEditor(editMap_);
                } else {
                    world::Map ld;if(world::LoadMapFromFile(editorFilename_,ld)){editMap_=ld;editorMsg_="Cargado";editorMsgT_=1;
                        world::PadMapForEditor(editMap_);
                        world::FindMovingGroups(editMap_);
                        customMap_=editMap_;hasCustomMap_=true;if(maps_.size()>=4)maps_[3]=customMap_;else maps_.push_back(customMap_);}
                    else{editorMsg_="Error";editorMsgT_=1;}
                }
            }
            editorDialogOpen_=false;
        }
    } else {
        Vector2 mw=GetScreenToWorld2D(ui.mouse,editCam_);
        int tx=(int)std::floor(mw.x/TILE),ty=(int)std::floor(mw.y/TILE);
        bool inside=tx>=0&&ty>=0&&tx<cfg::EDITOR_MAX_W&&ty<cfg::EDITOR_MAX_H;
        bool overUI=(ui.mouse.y<=50)||(ui.mouse.y>=152);

        // Handle moving block arrow dragging
        if (editorTool_==EditorTool::Moving && !overUI) {
            // Check if clicking near an arrow endpoint
            if (sceneTransitionT_<=0.0f && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !draggingArrow_) {
                for (int i = 0; i < (int)editMap_.movingBlocks.size(); i++) {
                    Vector2 center = world::GetGroupCenter(editMap_.movingBlocks[i]);
                    Vector2 ep = Vector2Add(center, editMap_.movingBlocks[i].endOffset);
                    float dist = Vector2Distance(mw, ep);
                    if (dist < 8.0f) {
                        draggingArrow_ = true;
                        dragGroupIdx_ = i;
                        break;
                    }
                }
            }
            if (draggingArrow_ && sceneTransitionT_<=0.0f && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                if (dragGroupIdx_ >= 0 && dragGroupIdx_ < (int)editMap_.movingBlocks.size()) {
                    Vector2 center = world::GetGroupCenter(editMap_.movingBlocks[dragGroupIdx_]);
                    editMap_.movingBlocks[dragGroupIdx_].endOffset = Vector2Subtract(mw, center);
                }
            }
            if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
                draggingArrow_ = false;
                dragGroupIdx_ = -1;
            }
        } else {
            draggingArrow_ = false;
            dragGroupIdx_ = -1;
        }

        if (!overUI && !draggingArrow_) {
            if (editorTool_==EditorTool::Pan) {
                if(mouseDown&&!editorPanning_){editorPanning_=true;editorPanLast_=mw;}
                if(editorPanning_&&mouseDown){editCam_.target=Vector2Add(editCam_.target,Vector2Subtract(editorPanLast_,mw));}
                if(!mouseDown) editorPanning_=false;
            } else editorPanning_=false;
            if (inside) {
                if(mouseDownR) {
                    char prev = editMap_.rows[ty][tx];
                    editMap_.rows[ty][tx]='.';
                    if (prev == 'M') world::FindMovingGroups(editMap_);
                }
                if(editorTool_==EditorTool::Block&&mouseDown) editMap_.rows[ty][tx]='#';
                if(editorTool_==EditorTool::Erase&&mouseDown) {
                    char prev = editMap_.rows[ty][tx];
                    editMap_.rows[ty][tx]='.';
                    if (prev == 'M') world::FindMovingGroups(editMap_);
                }
                if(editorTool_==EditorTool::Stair&&mouseDown) editMap_.rows[ty][tx]='<';
                if(editorTool_==EditorTool::Platform&&mouseDown) editMap_.rows[ty][tx]='=';
                if(editorTool_==EditorTool::Moving&&mouseDown&&!draggingArrow_) {
                    if (editMap_.rows[ty][tx] != 'M') {
                        editMap_.rows[ty][tx]='M';
                        world::FindMovingGroups(editMap_);
                    }
                }
                if(editorTool_==EditorTool::PlayerSpawn&&ui.mousePressed) editMap_.playerSpawn={(float)(tx*TILE),(float)(ty*TILE)};
                if(editorTool_==EditorTool::BotSpawn&&ui.mousePressed&&editMap_.botSpawns.size()<8) editMap_.botSpawns.push_back({(float)(tx*TILE),(float)(ty*TILE)});
            }
        } else editorPanning_=false;
        if(IsKeyPressed(KEY_X)) editMap_.botSpawns.clear();
    }
}

}  // namespace ac::app

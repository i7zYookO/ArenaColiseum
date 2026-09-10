#include "app/GameApp.h"
#include "net/NetHost.h"
#include "net/NetClient.h"
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <cstdlib>
#include <thread>
#include <chrono>
namespace ac::app {
struct AppRegression {
    static void Require(bool yes,const char* message) { if(!yes) throw std::runtime_error(message); }
    static int Run() {
        // Isolate preferences and cosmetics from the developer's profile.
        auto temp=std::filesystem::temp_directory_path()/"ArenaAppRegression";
#ifdef _WIN32
        _putenv_s("LOCALAPPDATA",temp.string().c_str());
#endif
        SetConfigFlags(FLAG_WINDOW_HIDDEN);
        GameApp app; app.Init();
        try {
            auto requireEndpoint=[&](const char* endpoint,const char* expectedHost,uint16_t expectedPort,bool expectedValid) {
                std::string host;
                uint16_t port=0;
                const bool valid=GameApp::ParseJoinEndpoint(endpoint,host,port);
                Require(valid==expectedValid,"IPv4 endpoint validity");
                if(valid) {
                    Require(host==expectedHost,"IPv4 endpoint host");
                    Require(port==expectedPort,"IPv4 endpoint port");
                }
            };
            requireEndpoint("192.168.1.25","192.168.1.25",net::DEFAULT_PORT,true);
            requireEndpoint("192.168.1.25:7777","192.168.1.25",7777,true);
            requireEndpoint("147.185.221.20:42001","147.185.221.20",42001,true);
            requireEndpoint("192.168.1.25:1","192.168.1.25",1,true);
            requireEndpoint("192.168.1.25:65535","192.168.1.25",65535,true);
            requireEndpoint("255.255.255.255:65535","255.255.255.255",65535,true);
            requireEndpoint("192.168.1.25:0","",0,false);
            requireEndpoint("192.168.1.25:65536","",0,false);
            requireEndpoint("192.168.1.25:abc","",0,false);
            requireEndpoint("192.168.1.25:","",0,false);
            requireEndpoint(":7777","",0,false);
            app.scene_=Scene::MenuMultiplayer;
            app.joinIP_="192.168.1.25:0";
            app.UpdateMenu(.016f,{{160,120},true,false});
            Require(!app.netClient_,"invalid endpoint attempted a connection");
            app.joinIP_.clear();
            app.lobbyStatus_.clear();
            std::filesystem::create_directories("reports/screenshots");
            auto capture=[&](Scene scene,const std::string& name) {
                app.scene_=scene; app.sceneTransitionT_=0; app.hasRenderedFrame_=false;
                app.Render();
                Image img=LoadImageFromTexture(app.rt_.texture); ImageFlipVertical(&img);
                bool ok=ExportImage(img,("reports/screenshots/"+name+".png").c_str()); UnloadImage(img);
                Require(ok,"screenshot export failed");
            };
            for(float scale:{0.75f,1.0f,1.15f}) {
                app.settings_.uiScale=scale; app.ApplySettings();
                std::string suffix=std::to_string((int)(scale*100));
                capture(Scene::MenuMain,"menu_"+suffix);
                app.optionsOpen_=true; capture(Scene::MenuMain,"options_"+suffix); app.optionsOpen_=false;
                app.ResetRun(); capture(Scene::Playing,"hud_"+suffix);
            }
            ui::UIContext click{{160,90},true,false};
            app.scene_=Scene::MenuPlay; app.UpdateMenu(.016f,click);
            Require(app.scene_==Scene::MenuMap,"Play > Map click");
            app.scene_=Scene::MenuPlay; click.mouse={160,123}; app.UpdateMenu(.016f,click);
            Require(app.scene_==Scene::MenuDifficulty && app.gameMode_==GameMode::Endless,"Play > Endless click");
            capture(Scene::MenuDifficulty,"endless_difficulty");
            app.gameMode_=GameMode::Arena; capture(Scene::MenuMap,"map_picker");
            app.mapPickerOpen_=true; capture(Scene::MenuMap,"import_dialog"); app.mapPickerOpen_=false;
            capture(Scene::MenuPlay,"play_modes");
            capture(Scene::MenuName,"identity");
            capture(Scene::MenuMultiplayer,"multiplayer");
            app.netHost_=std::make_unique<net::NetHost>();
            bool lobbyHostStarted=false;
            for(int port=43200;port<43210;++port) {
                if(app.netHost_->Start((uint16_t)port)) { lobbyHostStarted=true; break; }
            }
            Require(lobbyHostStarted,"lobby render host could not bind");
            app.isHosting_=true; app.lobbyStatus_="Jugadores: 1/4";
            capture(Scene::Lobby,"lobby_readable");
            app.LeaveOnlineSession();
            app.scene_=Scene::MenuDifficulty; click.mousePressed=false; app.UpdateMenu(.016f,click);
            capture(Scene::MenuDifficulty,"difficulty");
            app.editorDialogOpen_=true; capture(Scene::Editor,"editor_dialog"); app.editorDialogOpen_=false;
            app.gameMode_=GameMode::Endless; app.ResetRun();
            world::UpdateEndless(app.currentMap_,app.endlessState_,1500);
            app.cam_.target={950,150}; capture(Scene::Playing,"endless_platforms");
            // Exercise the actual host combat loop (not just the damage helper).
            app.gameMode_=GameMode::Arena; app.ResetRun(); app.sceneTransitionT_=0;
            app.bots_.clear();
            app.currentMap_.rows.assign(20,std::string(40,'.'));
            for(int x=0;x<40;++x) app.currentMap_.rows[14][x]='#';
            app.player_.pos={100,100}; app.player_.hp=100; app.optionsOpen_=true;
            ent::Projectile p{}; p.pos={80,107}; p.vel={900,0}; p.radius=1; p.damage=30; p.fromPlayer=true; p.ownerSlot=1; p.life=2;
            app.projectiles_.push_back(p); app.isHosting_=true;
            app.UpdatePlaying(.04f,{{200,107},false,false});
            Require(app.player_.hp==70,"remote shot hits host through actual UpdatePlaying");
            app.isHosting_=false; app.optionsOpen_=false;
            // Real ENet host + two independent clients, using the production combat loop.
            app.ResetRun(); app.optionsOpen_=true; app.sceneTransitionT_=0;
            app.currentMap_.rows.assign(20,std::string(40,'.'));
            for(int x=0;x<40;++x) app.currentMap_.rows[14][x]='#';
            app.currentMap_.playerSpawn={100,210}; app.player_.pos={100,210};
            app.bots_.clear(); ent::Actor survivor{}; survivor.pos={620,210}; survivor.hp=100; survivor.shootCd=1000; app.bots_.push_back(survivor);
            app.netHost_=std::make_unique<net::NetHost>();
            bool started=false; int port=43177;
            for(;port<43190;++port) if(app.netHost_->Start((uint16_t)port)) { started=true; break; }
            Require(started,"test host could not bind"); app.isHosting_=true;
            net::NetClient first,second;
            Require(first.BeginConnect("127.0.0.1",(uint16_t)port)&&second.BeginConnect("127.0.0.1",(uint16_t)port),"connect two clients");
            for(int i=0;i<1000 && (first.GetState()!=net::ClientState::InLobby||second.GetState()!=net::ClientState::InLobby);++i) {
                app.netHost_->Poll(); first.Poll(); second.Poll(); std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            Require(first.GetState()==net::ClientState::InLobby&&second.GetState()==net::ClientState::InLobby,"two-client lobby handshake");
            int firstSlot=first.GetMySlot(),secondSlot=second.GetMySlot();
            Require(firstSlot!=secondSlot && firstSlot>0 && secondSlot>0,"unique assigned slots");
            net::NetPlayerInput one{},two{}; one.posX=200; one.posY=210; one.aimX=100; one.aimY=217;
            two.posX=300; two.posY=210; two.aimX=200; two.aimY=217;
            auto pump=[&](int frames) {
                for(int i=0;i<frames;++i) {
                    ++one.sequence; ++two.sequence; first.SendInput(one); second.SendInput(two);
                    app.UpdatePlaying(1.0f/60,{{0,0},false,false}); first.Poll(); second.Poll();
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                }
            };
            pump(25); one.shield=1; pump(5);
            ent::Shoot(app.projectiles_,{120,217},{1,0},420,40,true,0);
            pump(25);
            Require(app.networkShieldHp_[firstSlot]==60 && app.networkPlayers_[firstSlot].hp==100,"host bullet damages remote facing shield");
            Require(first.HasSnapshot() && first.GetLastSnapshot().players[firstSlot].shieldHp==60,"damaged shield reaches client snapshot");
            one.shield=0; one.shoot=1; pump(35); one.shoot=0; pump(10);
            Require(app.player_.hp<100,"client firing input damages host");
            Require(second.HasSnapshot() && second.GetLastSnapshot().players[0].hp==app.player_.hp,"host health replicated to second observer");
            two.shoot=1; pump(35); two.shoot=0; pump(10);
            Require(app.networkPlayers_[firstSlot].hp<100,"client-to-client damage through host");
            Require(first.GetLastSnapshot().players[firstSlot].hp==app.networkPlayers_[firstSlot].hp,"victim receives authoritative health");
            first.Disconnect(false); second.Disconnect(false);
            app.LeaveOnlineSession(); app.optionsOpen_=false;
            app.Shutdown();
            std::cout<<"PASS: IPv4 endpoint parser, UI navigation, renders at 3 scales, host/client/client combat and shield snapshots over ENet\n";
            return 0;
        } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; app.Shutdown(); return 1; }
    }
};
}
int main() { return ac::app::AppRegression::Run(); }

#pragma once

#include "raylib.h"
#include "core/Config.h"
#include "game/Balance.h"
#include "world/Map.h"
#include "world/Endless.h"
#include "entities/Entities.h"
#include "render/Assets.h"
#include "ui/Widgets.h"
#include <array>
#include <string>
#include <vector>
#include <memory>

// Forward declarations to avoid winsock2/windows.h conflicts
namespace ac::net {
    class NetHost;
    class NetClient;
    static constexpr int MAX_PLAYERS = 4;
}

namespace ac::app {

enum class Scene { MenuMain, MenuPlay, MenuMap, MenuDifficulty, MenuMultiplayer, Lobby, Editor, Playing, GameOver };
enum class EditorTool { Block, Erase, PlayerSpawn, BotSpawn, Pan, Stair, Platform, Moving };
enum class EditorTab { Build, Entities, System };
enum class GameMode { Arena, Endless };

class GameApp {
public:
    void Run();
    ~GameApp();
private:
    void Init();
    void Shutdown();
    void UpdateMenu(float dt, const ac::ui::UIContext& ui);
    void UpdateEditor(float dt, ac::ui::UIContext& ui);
    void UpdatePlaying(float dt, const ac::ui::UIContext& ui);
    void Render();
    void RenderMenu();
    void RenderEditor();
    void RenderPlaying();
    void ResetRun();
    void InitAmmo();

    // Core
    RenderTexture2D rt_{};
    ac::render::Assets assets_;
    float menuTime_{0};

    // Game state
    Scene scene_{Scene::MenuMain};
    GameMode gameMode_{GameMode::Arena};
    std::vector<ac::world::Map> maps_;
    int selectedMap_{0};
    ac::game::Difficulty selectedDifficulty_{ac::game::Difficulty::Medium};
    ac::game::DifficultyParams params_{};
    ac::world::Map currentMap_;
    ac::world::EndlessState endlessState_{};
    float endlessSpawnTimer_{0};

    // Entities
    ac::ent::Actor player_{};
    std::vector<ac::ent::Actor> bots_;
    std::vector<ac::ent::Projectile> projectiles_;
    std::vector<ac::ent::Particle> particles_;
    std::vector<ac::ent::Grenade> grenades_;
    std::vector<ac::ent::Explosion> explosions_;
    std::vector<ac::ent::Pickup> pickups_;

    // Camera
    Camera2D cam_{};
    float camShake_{0}, camShakeT_{0}, hitFlash_{0};

    // Aiming
    Vector2 aimStart_{}, aimEnd_{}, aimEndL_{}, aimEndR_{};
    bool aimHit_{false}, aimHitL_{false}, aimHitR_{false};

    // Weapon
    ac::game::WeaponType playerWeapon_{ac::game::WeaponType::Rifle};
    int ammo_[4]{30,5,8,3};
    bool reloading_{false};
    float reloadTimer_{0};

    // Player movement (Phase 2)
    float coyoteT_{0}, jumpBufT_{0};
    bool jumpHeld_{false};
    int jumpsLeft_{2};
    bool wallSliding_{false};
    int wallDir_{0};
    float dashCd_{0}, dashTimer_{0};
    bool dashing_{false};
    int facing_{1};

    // Shield state
    float shieldHp_{100.0f};
    float shieldCd_{0.0f};
    float shieldNoDamageTimer_{0.0f};
    bool shieldActive_{false};

    // Ladder & platform state
    bool playerOnLadder_{false};
    bool playerLadderIgnore_{false};  // true after jumping off ladder, until W pressed
    bool playerDropDown_{false};
    float dropDownTimer_{0};

    // Menu
    std::array<Vector2,64> menuStars_{};
    std::array<float,64> menuStarSpd_{};
    ac::ui::Button btnPlay_{{84,60,152,20},"Play"};
    ac::ui::Button btnMultiplayer_{{84,84,152,20},"Multijugador"};
    ac::ui::Button btnEndless_{{84,108,152,20},"Modo Endless"};
    ac::ui::Button btnEditor_{{84,132,152,20},"Editor de mapas"};
    ac::ui::Button btnQuit_{{124,156,72,16},"Salir"};
    ac::ui::Button btnHost_{{84,80,152,22},"Hostear Partida"};
    ac::ui::Button btnJoin_{{84,110,152,22},"Unirse a Partida"};
    ac::ui::Button btnLobbyStart_{{84,140,152,22},"Iniciar Partida"};
    std::string joinIP_{"127.0.0.1"};
    bool typingIP_{false};

    // Networking
    std::unique_ptr<ac::net::NetHost> netHost_;
    std::unique_ptr<ac::net::NetClient> netClient_;
    bool isHosting_{false};
    bool isClient_{false};
    std::string lobbyStatus_;
    ac::ui::Button btnContinue_{{84,132,152,22},"Continuar"};
    ac::ui::Button btnBack_{{10,154,88,18},"Atras"};
    ac::ui::Button btnNext_{{222,154,88,18},"Siguiente"};
    float mapGridScroll_{0};
    ac::ui::Button btnEasy_{{170,74,132,20},"Facil"};
    ac::ui::Button btnMed_{{170,98,132,20},"Medio"};
    ac::ui::Button btnHard_{{170,122,132,20},"Hard"};
    ac::ui::Button btnStart_{{84,154,152,20},"Iniciar"};
    ac::ui::Button btnImport_{{170,142,132,20},"Importar"};
    ac::ui::Button pickOk_{{92,126,60,18},"OK"};
    ac::ui::Button pickCancel_{{168,126,60,18},"Cancelar"};

    // Map picker
    bool mapPickerOpen_{false};
    std::string mapPickerFilename_;
    std::vector<std::string> mapPickerFiles_;
    int mapPickerPick_{-1}, mapPickerScroll_{0};
    float menuMsgT_{0};
    std::string menuMsg_;
    ac::world::Map customMap_;
    bool hasCustomMap_{false};

    // Editor
    ac::world::Map editMap_;
    Camera2D editCam_{};
    float editorMsgT_{0};
    std::string editorMsg_;
    EditorTool editorTool_{EditorTool::Block};
    EditorTab editorTab_{EditorTab::Build};
    bool editorDialogOpen_{false}, editorDialogSave_{true};
    std::string editorFilename_{"custom_map.acmap"};
    std::vector<std::string> editorFiles_;
    int editorFilePick_{-1}, editorFileScroll_{0};
    bool editorPanning_{false};
    Vector2 editorPanLast_{};

    // Editor: moving block arrow dragging
    int dragGroupIdx_{-1};
    bool draggingArrow_{false};

    // Editor buttons
    ac::ui::Button edBlock_{{8,8,56,18},"Bloque"};
    ac::ui::Button edErase_{{68,8,48,18},"Borrar"};
    ac::ui::Button edStair_{{120,8,56,18},"Escal."};
    ac::ui::Button edPlatform_{{180,8,52,18},"Plataf."};
    ac::ui::Button edMoving_{{236,8,52,18},"Movil"};
    ac::ui::Button edPlayer_{{8,8,120,18},"Jugador"};
    ac::ui::Button edBot_{{136,8,88,18},"Bot"};
    ac::ui::Button edPan_{{280,8,32,18},"Cam"};
    ac::ui::Button edSave_{{76,8,64,18},"Guardar"};
    ac::ui::Button edLoad_{{144,8,64,18},"Cargar"};
    ac::ui::Button edNew_{{8,8,64,18},"Nuevo"};
    ac::ui::Button edTest_{{212,8,64,18},"Probar"};
    ac::ui::Button edBackBtn_{{280,30,32,16},"X"};
    ac::ui::Button edOk_{{92,126,60,18},"OK"};
    ac::ui::Button edCancel_{{168,126,60,18},"Cancelar"};
    ac::ui::Button edTabBuild_{{8,154,96,18},"Construir"};
    ac::ui::Button edTabEntities_{{112,154,96,18},"Entidades"};
    ac::ui::Button edTabSystem_{{216,154,96,18},"Sistema"};
};

}  // namespace ac::app

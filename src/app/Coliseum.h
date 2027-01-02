#pragma once
// The main game: menus, lobby and Coliseo matches. GameApp owns the window and
// only takes over for the classic modes and the map editor.
#include "app/ArenaEditor.h"
#include "app/News.h"
#include "app/Profile.h"
#include "app/Touch.h"
#include "core/UpdateService.h"
#include "royale/Session.h"
#include "royale/View.h"
#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>
namespace ac::app {

// "192.168.1.20", "example.net:7777"... Returns false when it cannot be an address.
bool ParseEndpoint(const std::string& text, std::string& host, uint16_t& port);

class Coliseum {
public:
    enum class Page { Home, Play, Setup, Online, Custom, Lobby, Character, Draw, Arsenal, Modes, Options, Editor, Ranks, Desk, Playing };
    enum class Action { None, Quit, ClassicArena, Endless, ClassicEditor, Cosmetics };
    struct Pointer { Vector2 at{}; bool pressed{false}, down{false}; };

    Coliseum(Settings& settings, UpdateService& updater) : settings_(settings), updater_(updater), view_(art_, sfx_), session_(arenas_), editor_(art_, ui_) {}
    void Load();
    void Unload();
    void ApplySettings();
    // One frame: input, simulation and drawing to the window. Tests pass their own pointer.
    Action Frame(float dt, const Pointer* fake = nullptr, const std::vector<Finger>* fakeFingers = nullptr);
    void StartNews();
    bool InMenus() const { return page_ != Page::Playing; }
    bool HasSongs() const { return songs_.Has(royale::Scene::Menu); }  // then the old tune of the menu stays quiet
    royale::Art& art() { return art_; }
    const Profile& profile() const { return profile_; }

private:
    friend struct AppRegression;
    void Go(Page page);
    void HomePage(); void SetupPage(); void OnlinePage(); void LobbyPage(); void CharacterPage(); void ArsenalPage(); void ModesPage(); void OptionsPage(); void EditorPage(float dt);
    void PlayingPage(float dt);
    void PauseMenu(); void Results();
    void StartOffline();
    void Background(float dt);
    void Header(const char* title, Page back);
    bool ArenaCard(int id, int arena, Rectangle r, bool selected, bool active = true);
    bool ArenaCard(int id, const royale::Arena& arena, const RenderTexture2D* preview, Rectangle r, bool selected, bool active);
    RenderTexture2D MakePreview(const royale::Arena& arena);
    void ReloadArenas();
    void PickArena(int arena) { profile_.Arena(profile_.mode) = arena; if (arena >= 0) theme_ = static_cast<int>(arenas_[static_cast<size_t>(arena)].theme); }
    std::vector<int> Choices(royale::GameMode mode) const;  // the arenas of that mode; first, a random one
    bool ArenaCard(int id, int arena, royale::GameMode mode, Rectangle r, bool selected, bool active);
    royale::MatchConfig RoomRules();
    void PlayPage(); void CustomPage();
    void Hero(const royale::Outfit& outfit, int color, Vector2 feet, float scale, int pose, bool weapon = false);
    // Wardrobe.cpp: clothes, weapon skins and the drawing of the player.
    // NewsPage.cpp: announcements, songs and events that arrive without a new version.
    void ReadNews(); int Unread() const; int CoinEvent() const; void NewsButton(float x, float y); void NewsBox(); void DropPictures(); void SongNote();
    void NoticeCard(const Notice& n, Texture2D pic, Rectangle r, int language);
    News news_; royale::Songs songs_; std::vector<Texture2D> newsPics_; std::vector<std::string> newsSeen_; int newsAt_{0}; bool newsOpen_{false}, newsShown_{false}, newsWant_{false}; float bossT_{0};
#ifdef ARENA_ADMIN
    void DeskPage(); void TakeFile(const std::string& path);
    NewsDesk desk_; Notice draft_; std::filesystem::path draftFile_; std::string draftHash_, deskNote_, songTitle_, songAuthor_; Texture2D draftPic_{}; int deskTab_{0}, deskList_{0}, draftTongue_{0}, draftDays_{7}, songWhere_{0}, eventTimes_{2}, sure_{0};
#endif
    void DrawPage(); void StudioOffer(); bool studio_{false};
    void Coins(float x, float y, royale::Align align = royale::Align::Left);
    void Wear(int slot, int id);
    // What a match pays.
    struct Pay { int play, kill, boss, win, top3, top10; };
    static constexpr Pay kPay{40, 15, 60, 200, 100, 50};
    void Collect(const royale::Match& m, int me, bool played);
    void Gift();
    // Ranks.cpp: the badges, the table and what a ranked match changes.
    Texture2D Badge(const Rank& rank);
    void DrawBadge(const Rank& rank, Vector2 middle, float scale, float shine = 1);
    void RankBar(const Rank& rank, Rectangle r);
    void RanksPage();
    void SettleRank(const royale::Match& m, int me);
    void RankRise(const Rank& from, const Rank& to, float t, Vector2 at);
    bool RankResult();  // true while it covers the table of the match
    std::array<Texture2D, kTierCount * 4> badges_{};
    Rank rankBefore_{}; Points pointsWhy_{}; int pointsBefore_{0}, pointsWon_{0}, placeWas_{0}; float rankT_{-1}; int rankStep_{0}, rankPage_{0}; Page ranksBack_{Page::Home};
    std::vector<std::pair<std::string, int>> coinLines_;
    // The end: slow motion, the logo, a curtain and then the table.
    static constexpr float kResultsAt = 4.8f, kCurtain = .45f;
    bool Finished() const { return session_.match.over && overTime_ > kResultsAt; }
    void Victory();
    void Curtain();
    int victoryStep_{0};
    std::string GiftText() const;
    // TestPanel.cpp: the panel of the test mode and the weapons of Deathmatch.
    void TestPanel();
    void WeaponPicker();
    void Summon(int kind);
    void ChooseWeapon(int hand, int weapon);
    // Catalog.cpp: everything the game has, by sections.
    enum class Ware { Weapons, Perks, Items, Bosses, Events, Combos };
    struct Shelf { int section{0}, page{0}; };
    std::array<Shelf, 6> shelves_{}, panelShelves_{};
    std::vector<int> Stock(Ware ware, int section) const;
    static const char* SectionName(Ware ware, int section);
    static int SectionCount(Ware ware);
    void Sections(Rectangle r, Ware ware, Shelf& shelf);
    int Drawers(Rectangle r, const std::vector<int>& ids, Shelf& shelf, Vector2 cell, const std::function<void(int, Rectangle, bool)>& paint, int* over = nullptr);
    void Drawer(Ware ware, int id, Rectangle c, bool over, bool chosen);
    void Portrait(int kind, Rectangle box);
    void WeaponNumbers(int id, float x, float y, float w, int columns);
    void Show();  // the music and the announcers of a match
    float fight_{0};
    Rectangle PanelRect() const;
    bool OverPanel() const { return panel_ && CheckCollisionPointRec(ui_.mouse, PanelRect()); }
    void LanguageRow(float x, float y);
    bool ModeCard(int id, royale::GameMode mode, Rectangle r); void ModePage(); void AnyMapStrip(Rectangle r);
    void ChatBox(Rectangle r, bool always);
    void UpdateCloud();
    void AutoUpdate(float dt);
    void AudioOptions(float x, float y, float w);
    void Measure(const royale::Match* match);  // pictures per second, and the automatic graphics
    void Take(int row);  // -1: what is marked in the list
    float countT_{0}; int count_{0}, rate_{0}, struggling_{0}, offers_{0};
    bool Escape() const { return royale::BackPressed() && ui_.focus < 0 && !hud_; }
    // Phones: fingers, the controls on the screen and their editor.
    void ReadFingers(const std::vector<Finger>* fake, float dt);
    void TouchControls(royale::FighterInput& in);
    void HudEditor();
    void HudEditorDrag();
    float PadWidth() const;
    bool touch_{kMobile}, hud_{false}; TouchPad pad_; TouchPad::State now_; TouchPad::Context context_;
    Vector2 lastAim_{1, 0};
    royale::FighterInput ReadControls();
    void EnsurePreview();

    Settings& settings_;
    UpdateService& updater_;
    std::vector<royale::Arena> arenas_;
    royale::Art art_;
    royale::Sfx sfx_;
    royale::View view_;
    royale::Session session_;
    royale::Ui ui_;
    ArenaEditor editor_;
    std::vector<royale::CustomArena> custom_;  // copied after the arenas of the game
    Profile profile_;
    Page page_{Page::Home}, characterBack_{Page::Home}, optionsBack_{Page::Home};
    Action action_{Action::None};
    RenderTexture2D world_{}, canvas_{};
    std::vector<RenderTexture2D> previews_;
    RenderTexture2D guestPreview_{}; int guestVersion_{0}, setupPage_{0}, setupStep_{0};
    bool testing_{false};  // playing the arena of the editor
    float updateT_{-1};    // countdown before updating by itself
    bool updateAsked_{false};
    float time_{0}, fade_{0}, status_{0}, overTime_{0}, chatT_{0};
    std::string notice_, address_, chatText_; int autoJoin_{0};
    int tab_{0}, theme_{0};
    bool paused_{false}, chatting_{false}, recorded_{false}, typing_{false};
    size_t chatSeen_{0};
    // The public server.
    int findMode_{0}, person_{-1};
    Page exit_{Page::Custom};  // where the room was opened from
    bool picking_{false};      // choosing the arena of a room, not of a match offline
    int lastArena_{-1};
    void PersonButtons(int slot, Rectangle r);
    royale::FighterInput counters_{};
    int newRecord_{0};
#ifdef ARENA_ADMIN
    bool admin_{true};
#else
    bool admin_{false};
#endif
    bool panel_{false};             // test panel or weapon picker, over the match
    int panelTab_{0}, panelHand_{0}, panelTip_{-1}; bool panelRemove_{false};
    royale::PerkSort perkSort_{royale::PerkSort::Kind};
    void SortTabs(int id, float x, float y);
    float resend_{0};               // Deathmatch weapons are asked for until the host agrees
    int bossKills_{0}, coinsWon_{0}, giftSlot_{-1}, giftId_{0};
    royale::Outfit trial_;          // what is being tried on
    int slot_{0}, wardrobePage_{0}; bool mineOnly_{false};
    std::string sheet_; std::vector<std::string> undo_; char ink_{'A'}; bool mirror_{true}, fill_{false}, stroke_{false};
};
}  // namespace ac::app

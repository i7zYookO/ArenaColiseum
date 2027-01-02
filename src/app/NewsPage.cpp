// What arrives without a new version: the box of the home page, the songs, the
// events, and the desk where the admin edition writes all of it.
#include "app/Coliseum.h"
#include "core/Settings.h"
#include "royale/ArtKit.h"
#include "royale/Lang.h"
#include "royale/Ui.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iterator>
namespace ac::app {
using namespace royale;
namespace {
Color Alpha(Color c, float a) { c.a = static_cast<unsigned char>(std::clamp(c.a * a, 0.0f, 255.0f)); return c; }
constexpr const char* kNewsSource = "https://raw.githubusercontent.com/i7zYookO/ArenaColiseum/novedades/";
std::string Day(const std::string& d) { return d.size() == 10 ? d.substr(8, 2) + "/" + d.substr(5, 2) : d; }
}  // namespace

void Coliseum::StartNews() {
    const char* other = std::getenv("ARENA_NOVEDADES");  // for tests: another address, or a folder
    news_.Start(other ? other : kNewsSource, UserDataDir() / "novedades");
}
void Coliseum::DropPictures() { for (Texture2D& t : newsPics_) if (t.id) UnloadTexture(t); newsPics_.clear(); }
void Coliseum::ReadNews() {
    if (!news_.Poll()) return;
    DropPictures();
    for (const Notice& n : news_.board.notices) {
        Texture2D t{}; if (!n.image.empty()) { t = LoadTexture((news_.folder / n.image).string().c_str()); if (t.id) SetTextureFilter(t, TEXTURE_FILTER_BILINEAR); }
        newsPics_.push_back(t);
    }
    for (const Tune& t : news_.board.songs) songs_.Add(t);
    newsAt_ = 0; newsSeen_.clear(); std::ifstream in(news_.folder / "vistas.txt"); for (std::string id; std::getline(in, id);) newsSeen_.push_back(id);
    if (!newsShown_ && Unread() >= 0) newsWant_ = true;
}
// The first one that this player has not opened.
int Coliseum::Unread() const {
    for (size_t i = 0; i < news_.board.notices.size(); ++i) if (std::find(newsSeen_.begin(), newsSeen_.end(), news_.board.notices[i].id) == newsSeen_.end()) return static_cast<int>(i);
    return -1;
}
int Coliseum::CoinEvent() const { return news_.board.coins > 1 && Alive(news_.board.coinsUntil) ? news_.board.coins : 1; }

void Coliseum::NewsButton(float x, float y) {
    if (ui_.Button(20, {x, y, 92, 24}, "Novedades")) { newsOpen_ = true; newsAt_ = std::max(0, Unread()); }
    if (Unread() >= 0) { const float r = 4 + .6f * std::sin(time_ * 4); DrawCircleV({x + 90, y + 2}, r + 1, {20, 12, 30, 255}); DrawCircleV({x + 90, y + 2}, r, ink::Bad); }
    if (newsWant_ && updateT_ < 0) { newsWant_ = false; newsShown_ = newsOpen_ = true; newsAt_ = std::max(0, Unread()); }  // new ones open by themselves, once
}
void Coliseum::NewsBox() {
    if (!newsOpen_) return;
    ui_.enabled = true; const auto& list = news_.board.notices; const int n = static_cast<int>(list.size()), times = CoinEvent();
    DrawRectangle(0, 0, kUiW, kUiH, Alpha({10, 6, 22, 255}, .74f)); const Rectangle box{100, 44, 440, 270}; Panel(box, ink::Panel, ink::Gold);
    Title("NOVEDADES", 320, 52, 20);
    if (times > 1) Text(TextFormat("Evento: todas tus monedas x%d hasta el %s", times, Day(news_.board.coinsUntil).c_str()), 320, 78, 10, ink::Gold, Align::Center);
    if (n) {
        newsAt_ = std::clamp(newsAt_, 0, n - 1); const Notice& now = list[static_cast<size_t>(newsAt_)]; const Texture2D pic = static_cast<size_t>(newsAt_) < newsPics_.size() ? newsPics_[static_cast<size_t>(newsAt_)] : Texture2D{};
        if (std::find(newsSeen_.begin(), newsSeen_.end(), now.id) == newsSeen_.end()) { newsSeen_.push_back(now.id); std::ofstream out(news_.folder / "vistas.txt", std::ios::app); out << now.id << "\n"; }
        NoticeCard(now, pic, {box.x + 14, 96, box.width - 28, 172}, CurrentLanguage());
        if (n > 1) {
            if (ui_.Button(21, {box.x + 14, 280, 30, 24}, "<")) newsAt_ = (newsAt_ + n - 1) % n;
            if (ui_.Button(22, {box.x + 92, 280, 30, 24}, ">")) newsAt_ = (newsAt_ + 1) % n;
            Text(TextFormat("%d / %d", newsAt_ + 1, n), box.x + 68, 288, 10, ink::Dim, Align::Center);
        }
    } else Text("Por ahora no hay avisos. Aquí te contamos lo nuevo.", 320, 170, 10, ink::Dim, Align::Center);
    if (ui_.Button(23, {box.x + box.width - 134, 280, 120, 24}, "Cerrar", Look::Primary) || BackPressed()) newsOpen_ = false;
}
// An announcement as the players see it.
void Coliseum::NoticeCard(const Notice& n, Texture2D pic, Rectangle r, int language) {
    const Verbatim own; float x = r.x;
    if (pic.id) {
        const float k = std::min(r.width * .46f / pic.width, r.height / pic.height), w = pic.width * k, h = pic.height * k;
        DrawRectangleRec({r.x - 1, r.y - 1, w + 2, h + 2}, ink::Line); DrawTexturePro(pic, {0, 0, static_cast<float>(pic.width), static_cast<float>(pic.height)}, {r.x, r.y, w, h}, {}, 0, WHITE); x += w + 14;
    }
    const float wide = r.x + r.width - x; const int size = TextWidth(n.Title(language).c_str(), 20) <= wide ? 20 : 10;
    const float used = Wrapped(n.Title(language), {x, r.y, wide, 30}, size, ink::Gold); Wrapped(n.Body(language), {x, r.y + used + 8, wide, r.height - used - 8}, 10, ink::Text);
}

// Which song sounds: a small note at the bottom for a few seconds.
void Coliseum::SongNote() {
    const Tune* t = songs_.Playing(); if (!t || settings_.music <= 0 || songs_.since < .5f || songs_.since > 6.5f) return;
    const float in = std::clamp(std::min(songs_.since - .5f, 6.5f - songs_.since) / .35f, 0.0f, 1.0f), ease = 1 - (1 - in) * (1 - in);
    const Verbatim own; const float w = std::min(300.0f, std::max(TextWidth(t->title.c_str()), TextWidth(t->author.c_str())) + 34); const bool match = page_ == Page::Playing;
    const bool high = match && touch_ && rankT_ < 0; if (high && ease < .5f) return;  // phones: over the two panels, which fill the bottom
    const Rectangle r{rankT_ >= 0 ? 12.0f : match && !high ? 186.0f : std::floor(320 - w * .5f), high ? 280.0f : kUiH - 30 * ease, w, 27};
    Panel(r, Alpha(ink::Panel, .92f), ink::Line);
    const float beat = std::fabs(std::sin(time_ * 5)) * 1.5f, x = r.x + 9, y = r.y + 6 - beat;  // a note that jumps
    DrawRectangleRec({x + 2, y, 1.5f, 11}, ink::Gold); DrawRectangleRec({x + 9, y - 1, 1.5f, 10}, ink::Gold); DrawRectangleRec({x + 2, y - 1, 8.5f, 2.5f}, ink::Gold); DrawEllipse(static_cast<int>(x + 1), static_cast<int>(y + 11), 2.6f, 2, ink::Gold); DrawEllipse(static_cast<int>(x + 8), static_cast<int>(y + 10), 2.6f, 2, ink::Gold);
    Text(t->title.c_str(), r.x + 26, r.y + 3); Text(t->author.c_str(), r.x + 26, r.y + 14, 10, ink::Dim);
}

#ifdef ARENA_ADMIN
namespace {
std::string Hash(const std::string& bytes) { uint64_t h = 1469598103934665603ull; for (const char c : bytes) h = (h ^ static_cast<unsigned char>(c)) * 1099511628211ull; return TextFormat("%08x%08x", static_cast<unsigned>(h >> 32), static_cast<unsigned>(h)); }
}
void Coliseum::DeskPage() {
    const Verbatim own; Header("PUBLICAR NOVEDADES", Page::Home); if (page_ != Page::Desk) return;
    NewsDesk& d = desk_; d.folder = UserDataDir() / "mesa";
    const NewsDesk::State before = d.state; if (d.state == NewsDesk::State::Idle) d.Open(std::getenv("ARENA_NOVEDADES_GIT") ? std::getenv("ARENA_NOVEDADES_GIT") : "");
    d.Poll();
    if (before == NewsDesk::State::Working && d.state == NewsDesk::State::Ready && d.published) { draft_ = {}; draftFile_.clear(); songTitle_.clear(); songAuthor_.clear(); if (draftPic_.id) UnloadTexture(draftPic_); draftPic_ = {}; deskNote_ = "¡Listo! Los jugadores lo ven al abrir el juego, en unos 5 minutos."; sfx_.Play(Snd::Coin); }
    if (d.state == NewsDesk::State::Failed) deskNote_ = d.error;
    const bool free = d.state == NewsDesk::State::Ready; ui_.enabled = ui_.enabled && !d.Busy();
    const auto publish = [&](const Board& next, const std::vector<std::filesystem::path>& files, const std::vector<std::string>& names) { deskNote_ = "Publicando..."; sure_ = 0; d.Publish(next, files, names); };
    const auto confirm = [&](int id, Rectangle r, const char* text, bool ready, Look look = Look::Primary) {  // twice, because everybody sees it
        if (!ui_.Button(id, r, sure_ == id ? "¿Seguro? Lo verán todos" : text, look, false, ready && free)) return false;
        if (sure_ == id) return true; sure_ = id; return false;
    };
    // What is published.
    Panel({20, 50, 236, 272}); Text("Publicado ahora", 32, 60, 10, ink::Gold); float y = 78; const Board& b = d.board; int row = 0;
    const int rows = static_cast<int>(b.notices.size() + b.songs.size()), pages = std::max(1, (rows + 7) / 8); deskList_ = std::min(deskList_, pages - 1);
    const auto line = [&](const std::string& text, const std::string& sub, auto&& edit, auto&& drop) {
        const int at = row++; if (at / 8 != deskList_) return; const int id = 170 + at % 8 * 2; const Rectangle r{28, y, 176, 26}; if (ui_.Hover(r) && ui_.pressed) { ui_.Click(); edit(); }
        DrawRectangleRec(r, ui_.Hover(r) ? ink::PanelLight : Color{26, 21, 48, 255}); std::string cut = text; while (TextWidth(cut.c_str()) > 166 && cut.size() > 4) { cut.pop_back(); while (!cut.empty() && (static_cast<unsigned char>(cut.back()) & 0xC0) == 0x80) cut.pop_back(); }
        Text(cut.c_str(), 33, y + 3); Text(sub.c_str(), 33, y + 14, 10, ink::Dim); if (confirm(id, {208, y + 3, 42, 20}, "Quitar", true, Look::Danger)) drop(); y += 29;
    };
    Board next = b; bool change = false;
    for (size_t i = 0; i < b.notices.size(); ++i) line(b.notices[i].title[0], b.notices[i].until.empty() ? "Aviso, siempre" : !Alive(b.notices[i].until) ? "Aviso, ya terminó" : "Aviso, hasta el " + Day(b.notices[i].until),
        [&] { deskTab_ = 0; draft_ = b.notices[i]; draftFile_.clear(); draftDays_ = draft_.until.empty() ? 0 : 4; if (draftPic_.id) UnloadTexture(draftPic_); draftPic_ = {}; if (!draft_.image.empty()) draftPic_ = LoadTexture((d.folder / draft_.image).string().c_str()); },
        [&] { next.notices.erase(next.notices.begin() + static_cast<long>(i)); change = true; });
    for (size_t i = 0; i < b.songs.size(); ++i) line(b.songs[i].title, "Canción de " + b.songs[i].author, [] {}, [&] { next.songs.erase(next.songs.begin() + static_cast<long>(i)); next.songFiles.erase(next.songFiles.begin() + static_cast<long>(i)); change = true; });
    if (!rows) Text(d.Busy() ? "Leyendo lo publicado..." : free ? "Todavía nada" : "Sin conexión con GitHub", 32, 82, 10, ink::Dim);
    if (pages > 1) { if (ui_.Button(186, {176, 54, 26, 18}, "<")) deskList_ = (deskList_ + pages - 1) % pages; if (ui_.Button(187, {206, 54, 26, 18}, ">")) deskList_ = (deskList_ + 1) % pages; }
    if (change) publish(next, {}, {});
    // What is being written.
    Panel({264, 50, 356, 272}); static const char* const tabs[] = {"Aviso", "Canción", "Evento"}; for (int i = 0; i < 3; ++i) if (ui_.Button(188 + i, {274 + i * 84.0f, 58, 80, 18}, tabs[i], Look::Tab, deskTab_ == i)) { deskTab_ = i; sure_ = 0; draftFile_.clear(); }
    if (IsFileDropped()) { const FilePathList f = LoadDroppedFiles(); if (f.count && !d.Busy()) TakeFile(f.paths[0]); UnloadDroppedFiles(f); }
    const auto days = [&](int id, float at, std::initializer_list<int> options) { float x = 274; for (const int n : options) { if (ui_.Button(id++, {x, at, 62, 18}, n ? TextFormat(n == 1 ? "%d día" : "%d días", n) : "Siempre", Look::Tab, draftDays_ == n)) draftDays_ = n; x += 66; } };
    const auto until = [&] { return draftDays_ ? Today(draftDays_) : std::string(); };
    if (deskTab_ == 0) {
        static const char* const tongues[] = {"ES", "EN", "FR", "DE"}; for (int i = 0; i < 4; ++i) if (ui_.Button(191 + i, {274 + i * 34.0f, 82, 30, 16}, tongues[i], Look::Tab, draftTongue_ == i)) { draftTongue_ = i; ui_.focus = -1; }
        Text("Solo ES es obligatorio", 612, 86, 10, ink::Dim, Align::Right);
        ui_.TextField(195, {274, 104, 336, 18}, draft_.title[draftTongue_], 60, "Título"); ui_.TextField(196, {274, 128, 336, 18}, draft_.body[draftTongue_], 400, "Texto del aviso");
        Panel({274, 152, 336, 96}, {20, 16, 40, 255}); BeginScissorMode(static_cast<int>(274 * layerScale), static_cast<int>(152 * layerScale), static_cast<int>(336 * layerScale), static_cast<int>(96 * layerScale)); NoticeCard(draft_, draftPic_, {282, 160, 320, 80}, draftTongue_); EndScissorMode();
        Text(!draftFile_.empty() || !draft_.image.empty() ? "Imagen puesta" : "Arrastra aquí una imagen PNG (opcional)", 274, 254, 10, ink::Sky);
        if ((!draftFile_.empty() || !draft_.image.empty()) && ui_.Button(197, {540, 250, 70, 16}, "Sin imagen")) { draftFile_.clear(); draft_.image.clear(); if (draftPic_.id) UnloadTexture(draftPic_); draftPic_ = {}; }
        days(198, 272, {0, 1, 3, 7, 30});
        if (ui_.Button(203, {274, 296, 90, 20}, "Empezar otro")) { draft_ = {}; draftFile_.clear(); if (draftPic_.id) UnloadTexture(draftPic_); draftPic_ = {}; sure_ = 0; }
        const bool full = draft_.id.empty() && b.notices.size() >= static_cast<size_t>(kMostNotices); if (full) deskNote_ = "Ya hay 12 avisos: quita uno primero.";
        if (confirm(204, {404, 294, 206, 24}, draft_.id.empty() ? "Publicar aviso" : "Guardar cambios", !draft_.title[0].empty() && !draft_.body[0].empty() && !full)) {
            Notice n = draft_; if (draftDays_ != 4) n.until = until(); std::vector<std::filesystem::path> files; std::vector<std::string> names;
            if (!draftFile_.empty()) { n.image = "aviso-" + draftHash_ + ".png"; files.push_back(draftFile_); names.push_back(n.image); }
            const std::string old = n.id; n.id = Hash(n.title[0] + n.body[0] + Today() + std::to_string(GetRandomValue(0, 1 << 30))).substr(0, 12);  // a changed one counts as new
            const auto at = std::find_if(next.notices.begin(), next.notices.end(), [&](const Notice& e) { return !old.empty() && e.id == old; }); if (at != next.notices.end()) *at = n; else next.notices.insert(next.notices.begin(), n);
            publish(next, files, names);
        }
    } else if (deskTab_ == 1) {
        ui_.TextField(195, {274, 90, 336, 18}, songTitle_, 60, "Nombre de la canción"); ui_.TextField(196, {274, 116, 336, 18}, songAuthor_, 60, "Autor");
        static const char* const where[] = {"Inicio y lobby", "Partidas", "Jefes"}; for (int i = 0; i < 3; ++i) if (ui_.Button(198 + i, {274 + i * 100.0f, 142, 96, 18}, where[i], Look::Tab, songWhere_ == i)) songWhere_ = i;
        Panel({274, 170, 336, 52}, {20, 16, 40, 255}, draftFile_.empty() ? ink::Line : ink::Good); Text(draftFile_.empty() ? "Arrastra aquí la canción en formato OGG (hasta 12 MB)" : draftFile_.filename().string().c_str(), 442, 191, 10, draftFile_.empty() ? ink::Sky : ink::Good, Align::Center);
        Wrapped("Sube solo música que tengas permiso de usar dentro de un juego. El nombre y el autor salen en el aviso de abajo cuando suena.", {274, 232, 336, 40}, 10, ink::Dim);
        if (confirm(204, {404, 294, 206, 24}, "Publicar canción", !songTitle_.empty() && !songAuthor_.empty() && !draftFile_.empty() && b.songs.size() < static_cast<size_t>(kMostSongs))) {
            const std::string name = "cancion-" + draftHash_ + ".ogg"; next.songs.push_back({name, songTitle_, songAuthor_, songWhere_ == 0 ? Scene::Menu : songWhere_ == 1 ? Scene::Fight : Scene::Boss, 1}); next.songFiles.push_back(name); publish(next, {draftFile_}, {name});
        }
    } else {
        const bool on = b.coins > 1 && Alive(b.coinsUntil); Text(on ? TextFormat("Ahora: monedas x%d hasta el %s", b.coins, Day(b.coinsUntil).c_str()) : "Ahora no hay ningún evento", 274, 90, 10, on ? ink::Good : ink::Dim);
        Text("Todos ganan más monedas en sus partidas:", 274, 116); for (int i = 2; i <= 3; ++i) if (ui_.Button(196 + i, {274 + (i - 2) * 66.0f, 132, 62, 18}, i == 2 ? "x2" : "x3", Look::Tab, eventTimes_ == i)) eventTimes_ = i;
        if (!draftDays_ || draftDays_ == 4) draftDays_ = 3;
        days(200, 158, {1, 3, 7, 30});
        if (on && confirm(205, {274, 294, 120, 24}, "Terminar evento", true, Look::Danger)) { next.coins = 1; next.coinsUntil.clear(); publish(next, {}, {}); }
        if (confirm(204, {404, 294, 206, 24}, "Empezar evento", true)) { next.coins = eventTimes_; next.coinsUntil = until(); publish(next, {}, {}); }
    }
    ui_.enabled = true;
    if (d.state == NewsDesk::State::Failed && ui_.Button(206, {20, 330, 110, 20}, "Reintentar")) { deskNote_.clear(); d.Open(); }
    if (!deskNote_.empty()) Text(deskNote_.c_str(), 620, 335, 10, d.state == NewsDesk::State::Failed ? ink::Bad : ink::Good, Align::Right);
}
void Coliseum::TakeFile(const std::string& path) {
    const bool song = deskTab_ == 1; std::ifstream in(std::filesystem::u8path(path), std::ios::binary); const std::string bytes{std::istreambuf_iterator<char>(in), {}}; const std::string hash = Hash(bytes);
    if (deskTab_ == 2 || !SafeFile((song ? "cancion-" : "aviso-") + hash + (song ? ".ogg" : ".png"), bytes)) { deskNote_ = song ? "Tiene que ser un archivo OGG de hasta 12 MB" : "Tiene que ser una imagen PNG de hasta 3 MB y 2048 pixeles"; sfx_.Play(Snd::Block); return; }
    draftFile_ = std::filesystem::u8path(path); draftHash_ = hash; deskNote_.clear(); sfx_.Play(Snd::Pickup);
    if (!song) { if (draftPic_.id) UnloadTexture(draftPic_); const Image img = LoadImageFromMemory(".png", reinterpret_cast<const unsigned char*>(bytes.data()), static_cast<int>(bytes.size())); draftPic_ = LoadTextureFromImage(img); UnloadImage(img); SetTextureFilter(draftPic_, TEXTURE_FILTER_BILINEAR); }
}
#endif
}  // namespace ac::app

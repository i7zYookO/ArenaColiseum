// The news: what is written is read the same, nothing strange gets in, and the
// admin edition publishes to a repository of its own that the game then reads.
#include "app/News.h"
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
using namespace ac::app; namespace fs = std::filesystem;
static void Need(bool ok, const char* what) { if (!ok) { std::cerr << "FALLO: " << what << "\n"; std::exit(1); } }
static std::string Png(unsigned w, unsigned h) { std::string b("\x89PNG\r\n\x1a\n\0\0\0\rIHDR", 16); for (unsigned v : {w, h}) for (int i = 3; i >= 0; --i) b += static_cast<char>(v >> (i * 8)); return b + std::string(40, 'x'); }
int main() {
    Need(SafeName("aviso-12ab.png") && SafeName("cancion-1.ogg") && !SafeName("../a.png") && !SafeName("a/b.png") && !SafeName("x.exe") && !SafeName("a.exe.png") && !SafeName("con:1.png"), "nombres");
    Need(SafeFile("a1.png", Png(640, 360)) && !SafeFile("a1.png", Png(90000, 8)) && !SafeFile("a1.png", "MZ" + std::string(80, 'x')) && !SafeFile("a1.ogg", Png(8, 8)), "contenidos");
    Board b; Notice n; n.id = "a1"; n.title[0] = "Torneo del sábado"; n.title[1] = "Saturday cup"; n.body[0] = "A las 8 = todos\nadentro"; n.until = Today(3); n.image = "aviso-1.png"; b.notices.push_back(n);
    n = {}; n.id = "a2"; n.title[0] = "Viejo"; n.until = Today(-1); b.notices.push_back(n); b.coins = 2; b.coinsUntil = Today(1);
    b.songs.push_back({"", "Una | rara", "Alguien", ac::royale::Scene::Fight, 1}); b.songFiles.push_back("cancion-1.ogg");
    const Board r = ParseBoard(WriteBoard(b)); Need(r.notices.size() == 2 && r.notices[0].title[0] == "Torneo del sábado" && r.notices[0].body[0] == "A las 8 = todos adentro" && r.notices[0].Title(1) == "Saturday cup" && r.notices[0].Title(4) == "Saturday cup" && r.notices[0].Title(0) != r.notices[0].Title(2) && r.coins == 2 && r.songs.size() == 1 && r.songs[0].title == "Una / rara", "ida y vuelta");
    Need(ParseBoard("[evento]\nmonedas=900\nhasta=2099-01-01\n").coins == 3 && ParseBoard("[aviso]\ntitulo=x\nimagen=../../x.png\n").notices[0].image.empty() && ParseBoard(std::string(200000, '[')).notices.empty(), "limites");
    const fs::path base = fs::temp_directory_path() / "arena-novedades-prueba"; std::error_code ec; const auto clear = [&] { if (!fs::exists(base, ec)) return; for (const auto& e : fs::recursive_directory_iterator(base, ec)) fs::permissions(e.path(), fs::perms::owner_all, ec); fs::remove_all(base, ec); };  // git leaves its files read-only
    clear(); fs::create_directories(base / "fuente");
    { std::ofstream(base / "fuente/novedades.txt", std::ios::binary) << WriteBoard(b); std::ofstream(base / "fuente/aviso-1.png", std::ios::binary) << Png(64, 64); std::ofstream(base / "fuente/cancion-1.ogg", std::ios::binary) << "no es una cancion"; }
    const auto read = [&](const fs::path& from, Board& out) { News news; news.Start(from.string(), base / "jugador"); for (int i = 0; i < 300; ++i) { if (news.Poll()) out = news.board; std::this_thread::sleep_for(std::chrono::milliseconds(5)); } };
    Board got; read(base / "fuente", got); Need(got.notices.size() == 1 && got.notices[0].image == "aviso-1.png" && got.songs.empty() && got.coins == 2, "el jugador las lee");
    got = {}; read(base / "no-existe", got); Need(got.notices.empty() && !fs::exists(base / "jugador/aviso-1.png"), "sin novedades no queda nada");
#if defined(ARENA_ADMIN) && defined(_WIN32)
    const std::string remote = (base / "remoto.git").generic_string(); Need(std::system(("git init -q --bare \"" + remote + "\"").c_str()) == 0, "git");
    NewsDesk desk; desk.folder = base / "mesa"; const auto wait = [&] { for (int i = 0; i < 6000 && desk.Busy(); ++i) { desk.Poll(); std::this_thread::sleep_for(std::chrono::milliseconds(10)); } if (desk.state != NewsDesk::State::Ready) std::cerr << desk.error << "\n"; return desk.state == NewsDesk::State::Ready; };
    desk.Open(remote); Need(wait() && desk.board.notices.empty(), "vacio la primera vez");
    b.songs.clear(); b.songFiles.clear(); desk.Publish(b, {base / "fuente/aviso-1.png"}, {"aviso-1.png"}); Need(wait() && desk.published, "publicar");
    desk.Open(); Need(wait() && desk.board.notices.size() == 2 && desk.board.notices[0].image == "aviso-1.png", "volver a abrir");
    Board less = desk.board; less.notices.erase(less.notices.begin()); desk.Publish(less, {}, {}); Need(wait(), "borrar"); desk.Open(); Need(wait() && desk.board.notices.size() == 1 && !fs::exists(base / "mesa/aviso-1.png"), "ya no esta");
    desk.Publish(b, {base / "fuente/cancion-1.ogg"}, {"cancion-1.ogg"}); Need(!wait(), "un archivo malo no se publica");
#endif
    clear(); Need(!fs::exists(base), "limpiar"); std::cout << "OK: novedades\n";
}

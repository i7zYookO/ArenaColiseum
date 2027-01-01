#include "app/News.h"
#include "core/Settings.h"
#include "net/Http.h"
#include <algorithm>
#include <ctime>
#include <fstream>
#include <iterator>
#include <sstream>
#ifdef ARENA_ADMIN
#ifdef _WIN32
#include <windows.h>
#endif
#endif
namespace ac::app {
namespace fs = std::filesystem;
namespace {
constexpr const char* kTongues[4] = {"", ".en", ".fr", ".de"};
constexpr size_t kTextLimit = 64 * 1024, kPictureLimit = 3u << 20, kSongLimit = 12u << 20;
std::string Slurp(const fs::path& file) { std::ifstream in(file, std::ios::binary); return {std::istreambuf_iterator<char>(in), {}}; }
// Through another name, so that a half written file is never read.
bool Spill(const fs::path& file, const std::string& bytes) {
    fs::path part = file; part += ".parte"; { std::ofstream out(part, std::ios::binary); out.write(bytes.data(), static_cast<std::streamsize>(bytes.size())); if (!out) return false; }
    std::error_code ec; fs::rename(part, file, ec); if (ec) { fs::copy_file(part, file, fs::copy_options::overwrite_existing, ec); const bool ok = !ec; fs::remove(part, ec); return ok; }
    return true;
}
bool IsDate(const std::string& s) { return s.size() == 10 && s[4] == '-' && s[7] == '-' && std::count_if(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; }) == 8; }
std::string Clean(std::string s, size_t most) { for (char& c : s) if (static_cast<unsigned char>(c) < 32) c = ' '; if (s.size() > most) { s.resize(most); while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0) == 0x80) s.pop_back(); if (!s.empty() && static_cast<unsigned char>(s.back()) >= 0xC0) s.pop_back(); } return s; }
}  // namespace

const std::string& Notice::Title(int l) const { return l > 0 && l < 4 && !title[l].empty() ? title[l] : l > 0 && !title[1].empty() ? title[1] : title[0]; }
const std::string& Notice::Body(int l) const { return l > 0 && l < 4 && !body[l].empty() ? body[l] : l > 0 && !body[1].empty() ? body[1] : body[0]; }

std::string Today(int days) {
    const std::time_t t = std::time(nullptr) + static_cast<std::time_t>(days) * 86400; std::tm d{};
#ifdef _WIN32
    localtime_s(&d, &t);
#else
    localtime_r(&t, &d);
#endif
    char text[16]; std::strftime(text, sizeof(text), "%Y-%m-%d", &d); return text;
}
bool SafeName(const std::string& n) {
    if (n.size() < 5 || n.size() > 64 || n[0] == '.') return false;
    if (!std::all_of(n.begin(), n.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.'; }) || std::count(n.begin(), n.end(), '.') != 1) return false;
    const std::string end = n.substr(n.size() - 4); return end == ".png" || end == ".ogg";
}
bool SafeFile(const std::string& name, const std::string& b) {
    if (!SafeName(name)) return false;
    if (name.substr(name.size() - 4) == ".ogg") return b.size() > 64 && b.size() <= kSongLimit && b.compare(0, 4, "OggS") == 0;
    if (b.size() < 33 || b.size() > kPictureLimit || b.compare(0, 8, "\x89PNG\r\n\x1a\n") != 0) return false;
    const auto number = [&](size_t at) { unsigned v = 0; for (size_t i = 0; i < 4; ++i) v = v << 8 | static_cast<unsigned char>(b[at + i]); return v; };
    return number(16) >= 1 && number(16) <= 2048 && number(20) >= 1 && number(20) <= 2048;
}

// Blocks that begin with [aviso], [cancion] or [evento], and then lines of name=value.
Board ParseBoard(const std::string& text) {
    Board b; Notice n; std::string kind, song[4], coins, until;
    const auto close = [&] {
        if (kind == "aviso" && !n.title[0].empty() && b.notices.size() < kMostNotices) b.notices.push_back(n);
        if (kind == "cancion" && SafeName(song[0]) && b.songs.size() < kMostSongs) { royale::Tune t; if (royale::ParseTune(song[0] + "|" + song[1] + "|" + song[2] + "|" + song[3], "", t)) { b.songs.push_back(t); b.songFiles.push_back(song[0]); } }
        if (kind == "evento" && IsDate(until)) { b.coins = std::clamp(std::atoi(coins.c_str()), 1, 3); b.coinsUntil = until; }
        n = {}; for (auto& s : song) s.clear(); coins.clear(); until.clear();
    };
    std::stringstream in(text.substr(0, kTextLimit));
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        if (line[0] == '[') { close(); kind = line.substr(1, line.find(']') - 1); continue; }
        const size_t at = line.find('='); if (at == std::string::npos) continue;
        const std::string key = line.substr(0, at), value = line.substr(at + 1);
        if (key == "id") n.id = Clean(value, 24); else if (key == "imagen") { if (SafeName(value)) n.image = value; } else if (key == "hasta") { if (IsDate(value)) n.until = until = value; }
        else if (key == "monedas") coins = value; else if (key == "archivo") song[0] = value; else if (key == "cancion") song[1] = Clean(value, 60); else if (key == "autor") song[2] = Clean(value, 60); else if (key == "donde") song[3] = value;
        else for (int l = 0; l < 4; ++l) { if (key == std::string("titulo") + kTongues[l]) n.title[l] = Clean(value, 60); if (key == std::string("texto") + kTongues[l]) n.body[l] = Clean(value, 400); }
    }
    close(); return b;
}
std::string WriteBoard(const Board& b) {
    std::ostringstream out; out << "# Novedades de Arena Coliseum. Las escribe el juego desde la edicion de administrador.\n";
    if (b.coins > 1) out << "\n[evento]\nmonedas=" << b.coins << "\nhasta=" << b.coinsUntil << "\n";
    for (const Notice& n : b.notices) {
        out << "\n[aviso]\nid=" << n.id << "\n"; if (!n.until.empty()) out << "hasta=" << n.until << "\n"; if (!n.image.empty()) out << "imagen=" << n.image << "\n";
        for (int l = 0; l < 4; ++l) { if (!n.title[l].empty()) out << "titulo" << kTongues[l] << "=" << Clean(n.title[l], 60) << "\n"; if (!n.body[l].empty()) out << "texto" << kTongues[l] << "=" << Clean(n.body[l], 400) << "\n"; }
    }
    const auto bar = [](std::string s) { std::replace(s.begin(), s.end(), '|', '/'); return Clean(s, 60); };
    for (size_t i = 0; i < b.songs.size(); ++i) out << "\n[cancion]\narchivo=" << b.songFiles[i] << "\ncancion=" << bar(b.songs[i].title) << "\nautor=" << bar(b.songs[i].author) << "\ndonde=" << (b.songs[i].scene == royale::Scene::Menu ? "inicio" : b.songs[i].scene == royale::Scene::Boss ? "jefe" : "pelea") << "\n";
    return out.str();
}

// What was read last time is there at once, also without internet.
void News::Start(const std::string& source, const fs::path& where) {
    Stop(); stop_ = false; folder = where; std::error_code ec; fs::create_directories(folder, ec);
    thread_ = std::thread([this, source] { Read(source); });
}
void News::Stop() { stop_ = true; if (thread_.joinable()) thread_.join(); }
bool News::Poll() { std::lock_guard<std::mutex> hold(lock_); if (!fresh_) return false; fresh_ = false; board = std::move(arrived_); return true; }
void News::Read(std::string source) {
    const bool web = source.rfind("http", 0) == 0; if (!source.empty() && source.back() != '/') source += '/';
    const auto bring = [&](const std::string& name, size_t most, std::string& bytes) {  // 200, or what went wrong
        bytes.clear(); if (!web) { std::error_code ec; if (!fs::exists(source + name, ec)) return 404; bytes = Slurp(source + name); return bytes.size() <= most ? 200 : 0; }
        const int status = net::HttpRequest(source + name, nullptr, 15, [&](const char* data, size_t size) { bytes.append(data, size); return !stop_ && bytes.size() <= most; });
        return stop_ || bytes.size() > most ? 0 : status;
    };
    const auto give = [&](Board b) {
        const auto there = [&](const std::string& name) { std::error_code ec; return fs::exists(folder / name, ec); };
        b.notices.erase(std::remove_if(b.notices.begin(), b.notices.end(), [](const Notice& n) { return !Alive(n.until); }), b.notices.end());
        for (Notice& n : b.notices) if (!n.image.empty() && !there(n.image)) n.image.clear();
        for (size_t i = b.songs.size(); i-- > 0;) { if (there(b.songFiles[i])) { b.songs[i].file = (folder / b.songFiles[i]).string(); continue; } b.songs.erase(b.songs.begin() + static_cast<long>(i)); b.songFiles.erase(b.songFiles.begin() + static_cast<long>(i)); }
        if (!Alive(b.coinsUntil)) b.coins = 1;
        std::lock_guard<std::mutex> hold(lock_); arrived_ = std::move(b); fresh_ = true;
    };
    const fs::path text = folder / "novedades.txt"; give(ParseBoard(Slurp(text)));
    std::string bytes; const int status = bring("novedades.txt", kTextLimit, bytes); if (status != 200 && status != 404) return;
    if (status == 404) bytes.clear();
    const Board b = ParseBoard(bytes); std::vector<std::string> files = b.songFiles; for (const Notice& n : b.notices) if (!n.image.empty()) files.insert(files.begin(), n.image);
    Spill(text, bytes); give(b);
    bool more = false; std::error_code ec;
    for (const std::string& name : files) {  // the name changes when the content does
        if (stop_) return; if (fs::exists(folder / name, ec)) continue;
        std::string content; if (bring(name, kSongLimit, content) == 200 && SafeFile(name, content)) more |= Spill(folder / name, content);
    }
    if (more && !stop_) give(b);
    std::vector<fs::path> old; for (const auto& e : fs::directory_iterator(folder, ec)) { const std::string name = e.path().filename().string(); if (SafeName(name) && std::find(files.begin(), files.end(), name) == files.end()) old.push_back(e.path()); }
    for (const fs::path& f : old) fs::remove(f, ec);
}

#ifdef ARENA_ADMIN
namespace {
#ifdef _WIN32
// A git command without a window. What it writes goes to `out`.
bool Git(const std::wstring& args, const fs::path& index, std::string& out) {
    SECURITY_ATTRIBUTES share{sizeof(share), nullptr, TRUE}; HANDLE read = nullptr, write = nullptr; if (!CreatePipe(&read, &write, &share, 0)) return false;
    SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0);
    std::wstring env; if (wchar_t* all = GetEnvironmentStringsW()) { for (const wchar_t* p = all; *p; p += std::wcslen(p) + 1) if (std::wcsncmp(p, L"GIT_", 4) != 0) env.append(p, std::wcslen(p) + 1); FreeEnvironmentStringsW(all); }
    env += L"GIT_TERMINAL_PROMPT=0"; env += L'\0'; if (!index.empty()) { env += L"GIT_INDEX_FILE=" + index.wstring(); env += L'\0'; } env += L'\0';
    std::wstring line = L"git -c core.autocrlf=false -c core.safecrlf=false " + args; STARTUPINFOW s{}; s.cb = sizeof(s); s.dwFlags = STARTF_USESTDHANDLES; s.hStdOutput = s.hStdError = write; PROCESS_INFORMATION p{};
    const fs::path root(ARENA_SOURCE_DIR);
    const BOOL ok = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT, env.data(), root.c_str(), &s, &p); CloseHandle(write);
    if (!ok) { CloseHandle(read); out = "No se encontró git en esta computadora"; return false; }
    out.clear(); char buffer[4096]; DWORD n = 0; while (ReadFile(read, buffer, sizeof(buffer), &n, nullptr) && n) out.append(buffer, n); CloseHandle(read);
    WaitForSingleObject(p.hProcess, INFINITE); DWORD code = 1; GetExitCodeProcess(p.hProcess, &code); CloseHandle(p.hThread); CloseHandle(p.hProcess);
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
    return code == 0;
}
#else
bool Git(const std::wstring&, const fs::path&, std::string& out) { out = "Solo en Windows"; return false; }
#endif
std::wstring Wide(const std::string& s) { return {s.begin(), s.end()}; }
constexpr wchar_t kHere[] = L"refs/arena/novedades";  // what was fetched
// The desk has a repository of its own, next to its files: the one of the project is only asked for its address and its author.
std::wstring Desk(const fs::path& folder) { return L"--git-dir=\"" + (folder / ".taller").generic_wstring() + L"\" "; }
std::wstring Author() { std::string name, mail, none; if (!Git(L"config user.name", {}, name) || !Git(L"config user.email", {}, mail) || name.empty() || mail.empty()) return L"-c user.name=\"Arena Coliseum\" -c user.email=\"novedades@arena-coliseum.invalid\" ";  // a PC where git has no name yet
    const auto clean = [](std::string s) { s.erase(std::remove(s.begin(), s.end(), '"'), s.end()); return std::wstring(fs::u8path(s).wstring()); }; return L"-c user.name=\"" + clean(name) + L"\" -c user.email=\"" + clean(mail) + L"\" "; }
}  // namespace

// The published branch, unpacked in the folder. Without a branch, an empty board.
bool NewsDesk::Fetch(std::string& parent, Board& into) {
    std::string out; parent.clear(); std::error_code ec; fs::create_directories(folder, ec); const std::wstring desk = Desk(folder);
    if (!fs::exists(folder / ".taller" / "HEAD", ec) && !Git(L"init -q --bare \"" + (folder / ".taller").generic_wstring() + L"\"", {}, out)) { why_ = out.size() < 60 ? out : "Git no pudo empezar"; return false; }
    if (remote_ == "origin" && !Git(L"remote get-url origin", {}, remote_)) { remote_ = "origin"; why_ = "El proyecto no tiene una dirección de GitHub"; return false; }
    if (!Git(L"ls-remote \"" + Wide(remote_) + L"\" refs/heads/novedades", {}, out)) { why_ = "No se pudo llegar a GitHub"; return false; }
    std::vector<fs::path> old; for (const auto& e : fs::directory_iterator(folder, ec)) old.push_back(e.path()); for (const fs::path& f : old) if (f.filename() == "novedades.txt" || SafeName(f.filename().string())) fs::remove(f, ec);
    if (out.find("refs/heads/novedades") == std::string::npos) { into = {}; return true; }
    if (!Git(desk + L"fetch --no-tags \"" + Wide(remote_) + L"\" +refs/heads/novedades:" + kHere, {}, out) || !Git(desk + L"rev-parse " + kHere, {}, parent)) { why_ = "No se pudo bajar lo publicado"; return false; }
    const fs::path index = folder / ".indice"; fs::remove(index, ec);
    if (!Git(desk + L"read-tree " + Wide(parent), index, out) || !Git(desk + L"--work-tree=\"" + folder.generic_wstring() + L"\" -C \"" + folder.generic_wstring() + L"\" checkout-index -a -f --prefix=\"" + (folder.generic_wstring() + L"/") + L"\"", index, out)) { why_ = "No se pudo leer lo publicado"; return false; }
    into = ParseBoard(Slurp(folder / "novedades.txt")); return true;
}
void NewsDesk::Run(std::function<bool()> work, bool publishing) {
    if (Busy()) return; if (thread_.joinable()) thread_.join();
    state = State::Working; done_ = 0; publishing_ = publishing; published = false; why_.clear(); thread_ = std::thread([this, work = std::move(work)] { done_ = work() ? 1 : 2; });
}
void NewsDesk::Open(const std::string& remote) { if (Busy()) return; if (!remote.empty()) remote_ = remote; Run([this] { std::string parent; return Fetch(parent, result_); }, false); }
void NewsDesk::Publish(const Board& next, const std::vector<fs::path>& files, const std::vector<std::string>& names) {
    Run([this, next, files, names] {
        std::string parent, out, tree, commit; Board before; if (!Fetch(parent, before)) return false;
        std::vector<std::string> keep = next.songFiles; for (const Notice& n : next.notices) if (!n.image.empty()) keep.push_back(n.image);
        for (size_t i = 0; i < files.size(); ++i) { const std::string bytes = Slurp(files[i]); if (!SafeFile(names[i], bytes) || !Spill(folder / names[i], bytes)) { why_ = "Ese archivo no sirve: solo PNG de hasta 3 MB y OGG de hasta 12 MB"; return false; } }
        std::error_code ec; std::vector<fs::path> old; for (const auto& e : fs::directory_iterator(folder, ec)) { const std::string name = e.path().filename().string(); if (SafeName(name) && std::find(keep.begin(), keep.end(), name) == keep.end()) old.push_back(e.path()); } for (const fs::path& f : old) fs::remove(f, ec);
        for (const std::string& name : keep) if (!fs::exists(folder / name, ec)) { why_ = "Falta un archivo de lo publicado"; return false; }
        if (!Spill(folder / "novedades.txt", WriteBoard(next))) { why_ = "No se pudo guardar"; return false; }
        const fs::path index = folder / ".indice"; fs::remove(index, ec); why_ = "Git no pudo preparar los archivos";
        // Only the files of the board go in, one by one.
        std::wstring list = L"novedades.txt"; for (const std::string& name : keep) list += L" " + Wide(name);
        const std::wstring desk = Desk(folder);
        if (!Git(desk + L"--work-tree=\"" + folder.generic_wstring() + L"\" -C \"" + folder.generic_wstring() + L"\" add -f -- " + list, index, out) || !Git(desk + L"write-tree", index, tree)) return false;
        if (!Git(Author() + desk + L"commit-tree " + Wide(tree) + (parent.empty() ? L"" : L" -p " + Wide(parent)) + L" -m \"Novedades del juego\"", {}, commit)) return false;
        why_ = "GitHub no aceptó la publicación. ¿Está tu sesión iniciada?";
        if (!Git(desk + L"push \"" + Wide(remote_) + L"\" " + Wide(commit) + L":refs/heads/novedades", {}, out)) return false;  // never by force
        result_ = next; why_.clear(); return true;
    }, true);
}
void NewsDesk::Poll() {
    const int d = done_; if (state != State::Working || !d) return;
    thread_.join(); error = why_; if (d == 1) { board = result_; published = publishing_; } state = d == 1 ? State::Ready : State::Failed;
}
#endif
}  // namespace ac::app

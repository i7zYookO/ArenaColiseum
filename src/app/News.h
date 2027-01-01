#pragma once
// News without a new version: a small text file, pictures and songs that live in
// the "novedades" branch of the public repository. The game reads them when it
// opens; the admin edition writes them.
#include "royale/Songs.h"
#include <atomic>
#include <functional>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
namespace ac::app {
struct Notice {
    std::string id, image, until;             // until: 2027-01-31, or empty for always
    std::string title[4], body[4];            // Spanish, English, French and German
    const std::string& Title(int language) const; const std::string& Body(int language) const;
};
struct Board {
    std::vector<Notice> notices; std::vector<royale::Tune> songs; std::vector<std::string> songFiles;  // as they are in the branch
    int coins{1}; std::string coinsUntil;  // an event: coins times two or three
};
inline constexpr int kMostNotices = 12, kMostSongs = 8;
Board ParseBoard(const std::string& text);
std::string WriteBoard(const Board& board);
bool SafeName(const std::string& name);  // a picture or a song, without folders
bool SafeFile(const std::string& name, const std::string& bytes);  // it is what its name says, and of a reasonable size
std::string Today(int days = 0);
inline bool Alive(const std::string& until) { return until.empty() || until >= Today(); }

class News {
public:
    ~News() { Stop(); }
    void Start(const std::string& source, const std::filesystem::path& folder);
    void Stop();
    bool Poll();  // true once, when there is something new to read
    Board board; std::filesystem::path folder;
private:
    void Read(std::string source);
    std::thread thread_; std::atomic<bool> stop_{false}; std::mutex lock_; Board arrived_; bool fresh_{false};
};
#ifdef ARENA_ADMIN
// Writes the branch with git, as the person that is signed in on this computer.
class NewsDesk {
public:
    enum class State { Idle, Working, Ready, Failed };
    ~NewsDesk() { if (thread_.joinable()) thread_.join(); }
    void Open(const std::string& remote = "");  // brings what is published
    void Publish(const Board& next, const std::vector<std::filesystem::path>& files, const std::vector<std::string>& names);
    void Poll();
    bool Busy() const { return state == State::Working; }
    State state{State::Idle}; std::string error; Board board; bool published{false};
    std::filesystem::path folder;
private:
    void Run(std::function<bool()> work, bool publishing);
    bool Fetch(std::string& parent, Board& into);
    std::thread thread_; std::atomic<int> done_{0}; Board result_; std::string why_, remote_{"origin"}; bool publishing_{false};
};
#endif
}  // namespace ac::app

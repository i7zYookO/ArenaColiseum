#pragma once
#include <filesystem>
#include <string>
namespace ac {
#ifdef ARENA_ADMIN
class AuthorJob {
public:
    ~AuthorJob();
    bool Start(bool publish);
    void Poll();
    int state{0}; // idle, running, success, error
private:
    void* process_{nullptr};
};
#endif
class UpdateService {
public:
    enum class State { Checking, Current, Outdated, Error, Ahead, Installing, Failed, Off };  // the last three: only phones
    ~UpdateService();
    void Check();
    void Poll(float dt);
    bool LaunchUpdater();
    State state{State::Error};
    std::string detail{"Sin comprobar"};
    int progress{0};  // of the download, on a phone
private:
    bool Start(bool check);
    void* process_{nullptr};
    std::filesystem::path statusFile_;
    float age_{0};
};
}

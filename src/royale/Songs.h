#pragma once
// The recorded songs: media/musica/canciones.txt says what each one is, who made
// it and where it plays. Without files the arenas keep their own synthesised music.
#include "raylib.h"
#include <future>
#include <string>
#include <vector>
namespace ac::royale {
enum class Scene { Silence, Menu, Fight, Boss };
struct Tune { std::string file, title, author; Scene scene{Scene::Menu}; float gain{1}; };
// "archivo|titulo|autor|inicio, pelea o jefe|volumen"
bool ParseTune(const std::string& line, const std::string& folder, Tune& out);
std::vector<Tune> ReadTunes(const std::string& folder);
class Songs {
public:
    void Load(const std::string& folder = "media/musica/");
    void Unload();
    void Add(const Tune& track);  // songs that arrive with the news
    bool Has(Scene scene) const;
    // Every frame. Changes of scene fade; each song that ends gives way to another.
    void Update(Scene scene, float volume, float dt);
    void Next();
    const Tune* Playing() const { return now_ >= 0 && music_.stream.buffer ? &tracks_[static_cast<size_t>(now_)] : nullptr; }
    float since{0};  // seconds of the song that plays
    const std::vector<Tune>& tracks() const { return tracks_; }
private:
    struct Ready { std::vector<unsigned char> bytes; ::Music music{}; int track{-1}; };
    void Stop();
    int Pick(Scene scene);
    std::vector<Tune> tracks_; std::vector<int> heard_;
    std::future<Ready> reading_; std::vector<unsigned char> bytes_; ::Music music_{};
    Scene scene_{Scene::Silence}; int now_{-1}; float level_{0}, wait_{0}, length_{0}; bool leaving_{false};
};
}  // namespace ac::royale

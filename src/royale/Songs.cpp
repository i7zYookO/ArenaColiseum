#include "royale/Songs.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <sstream>
namespace ac::royale {
bool ParseTune(const std::string& line, const std::string& folder, Tune& out) {
    std::vector<std::string> parts; std::stringstream in(line); for (std::string p; std::getline(in, p, '|');) parts.push_back(p);
    if (parts.size() < 4 || parts[0].empty() || parts[0][0] == '#' || parts[0].find_first_of("/\\:") != std::string::npos || parts[1].empty()) return false;
    const Scene scene = parts[3] == "inicio" ? Scene::Menu : parts[3] == "pelea" ? Scene::Fight : parts[3] == "jefe" ? Scene::Boss : Scene::Silence;
    if (scene == Scene::Silence) return false;
    const float gain = parts.size() > 4 ? static_cast<float>(std::atof(parts[4].c_str())) : 1;
    out = {folder + parts[0], parts[1], parts[2], scene, gain > 0 && gain <= 3 ? gain : 1}; return true;
}
std::vector<Tune> ReadTunes(const std::string& folder) {
    std::vector<Tune> list; char* text = LoadFileText((folder + "canciones.txt").c_str()); if (!text) return list;
    std::stringstream in(text); UnloadFileText(text); Tune t;
    for (std::string line; std::getline(in, line);) { if (!line.empty() && line.back() == '\r') line.pop_back(); if (ParseTune(line, folder, t)) list.push_back(t); }
    return list;
}
void Songs::Load(const std::string& folder) { tracks_ = ReadTunes(folder); }
void Songs::Add(const Tune& track) { for (const Tune& t : tracks_) if (t.file == track.file) return; tracks_.push_back(track); }
bool Songs::Has(Scene scene) const { return std::any_of(tracks_.begin(), tracks_.end(), [&](const Tune& t) { return t.scene == scene; }); }
void Songs::Stop() {
    if (music_.stream.buffer) { StopMusicStream(music_); UnloadMusicStream(music_); }
    music_ = {}; bytes_.clear(); bytes_.shrink_to_fit(); leaving_ = false; level_ = 0;
}
void Songs::Unload() {
    if (reading_.valid()) { Ready r = reading_.get(); if (r.music.stream.buffer) UnloadMusicStream(r.music); }
    Stop(); tracks_.clear(); now_ = -1; scene_ = Scene::Silence;
}
// Any of that scene, and none again until all of them have been heard.
int Songs::Pick(Scene scene) {
    for (int round = 0; round < 2; ++round) {
        std::vector<int> fresh; for (int i = 0; i < static_cast<int>(tracks_.size()); ++i) if (tracks_[static_cast<size_t>(i)].scene == scene && std::find(heard_.begin(), heard_.end(), i) == heard_.end()) fresh.push_back(i);
        if (!fresh.empty()) { const int one = fresh[static_cast<size_t>(GetRandomValue(0, static_cast<int>(fresh.size()) - 1))]; heard_.push_back(one); return one; }
        heard_.erase(std::remove_if(heard_.begin(), heard_.end(), [&](int i) { return tracks_[static_cast<size_t>(i)].scene == scene && i != now_; }), heard_.end());
        if (round == 0 && std::none_of(tracks_.begin(), tracks_.end(), [&](const Tune& t) { return t.scene == scene && &t - tracks_.data() != now_; })) heard_.erase(std::remove(heard_.begin(), heard_.end(), now_), heard_.end());
    }
    return -1;
}
void Songs::Next() { if (music_.stream.buffer) leaving_ = true; }
void Songs::Update(Scene scene, float volume, float dt) {
    if (!IsAudioDeviceReady() || tracks_.empty()) return;
    dt = std::min(dt, .1f);
    if (scene == Scene::Boss && !Has(scene)) scene = Scene::Fight;
    if (scene != scene_) { scene_ = scene; leaving_ = music_.stream.buffer != nullptr; wait_ = 0; }
    if (reading_.valid() && reading_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        Ready r = reading_.get();
        if (r.music.stream.buffer && scene_ != Scene::Silence && tracks_[static_cast<size_t>(r.track)].scene == scene_) { bytes_ = std::move(r.bytes); music_ = r.music; music_.looping = true; const float once = std::max(1.0f, GetMusicTimeLength(music_)); length_ = once * std::ceil(70 / once); now_ = r.track; since = 0; level_ = 0; SetMusicVolume(music_, 0); PlayMusicStream(music_); }  // short ones go round a few times
        else if (r.music.stream.buffer) UnloadMusicStream(r.music); else wait_ = 5;  // a file that cannot be read: try another in a while
    }
    if (!music_.stream.buffer) {
        wait_ -= dt; if (reading_.valid() || wait_ > 0 || scene_ == Scene::Silence) return;
        const int i = Pick(scene_); if (i < 0) return;
        reading_ = std::async(std::launch::async, [i, file = tracks_[static_cast<size_t>(i)].file] {
            Ready r; r.track = i; int size = 0; unsigned char* data = LoadFileData(file.c_str(), &size); if (!data) return r;
            r.bytes.assign(data, data + size); UnloadFileData(data); r.music = LoadMusicStreamFromMemory(GetFileExtension(file.c_str()), r.bytes.data(), size); return r;
        });
        return;
    }
    since += dt; level_ = std::clamp(level_ + (leaving_ ? -dt / .9f : dt / 1.2f), 0.0f, 1.0f);
    SetMusicVolume(music_, std::clamp(level_ * volume * tracks_[static_cast<size_t>(now_)].gain, 0.0f, 1.0f)); UpdateMusicStream(music_);
    if (since > length_ - .9f) leaving_ = true;
    if (leaving_ && level_ <= 0) { Stop(); wait_ = .6f; }
}
}  // namespace ac::royale

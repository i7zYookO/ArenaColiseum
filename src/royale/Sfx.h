#pragma once
// Sound effects synthesised at start-up: no audio files and a distinct shot
// for every weapon family.
#include "raylib.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <future>
#include <string>
#include <vector>
namespace ac::royale {
enum class Snd : uint8_t { Pistol, Smg, Rifle, Shotgun, Sniper, Heavy, Launcher, Magic, Blast, Hit, Hurt, Block, Break, Jump, AirJump, Dash, Land, Pad,
    Chest, Pickup, Perk, Combo, Kill, Death, Heal, Reload, Zap, Zone, Click, Hover, Win,
    Step, StepSoft, Splash, Swap, Heart, Tick, Crit, Streak, Start, Cheer, Whoosh, Last,
    Laser, Roar, Alarm, Wave, Crumble, Ammo, Coin,
    Laser2, Throw, Ice, Portal, Fanfare, Gong, Applause,
    Goal, Wow, Ooh, Chant, Count };  // the whole stadium: media/publico
class Sfx {
public:
    void Load();
    void Unload();
    void Play(Snd sound, float volume = 1, float pitch = 1, float pan = .5f);
    // The music of an arena, every frame; -1 for silence. A fight and a boss
    // (0 to 1) bring in more of the band.
    void Music(int theme, float volume, float fight = 0, float boss = 0);
    // The announcers say a clip of media/voz, one after the other.
    void Speak(const std::string& clip, int weight = 1);
    void Update();
    bool Speaking() const { return speaking_; }
    float Duck() const { return duck_; }  // the music makes room for the announcers
    bool band{true};  // play the synthesised music; false when there are songs
    float master{.8f}, music{.7f};
    float shots{1}, moves{1}, voice{1};  // parts of the effects: weapons, jumps and steps, announcers
    std::function<void(const std::string&, int)> speaker;  // hears what is asked for
    // The same sounds as raw waves; whoever asks must unload them.
    static Wave Render(Snd sound);
    static Wave RenderAmbient(int theme);
    std::function<void(Snd, float, float, float)> listener;  // hears every sound that is asked for
private:
    static constexpr int kVoices = 5;
    std::array<std::array<Sound, kVoices>, static_cast<size_t>(Snd::Count)> voices_{};
    std::array<int, static_cast<size_t>(Snd::Count)> next_{};
    std::array<double, static_cast<size_t>(Snd::Count)> last_{};
    void Silence();
    struct Line { std::string clip; int weight; double when; };
    std::deque<Line> queue_; Sound voice_{}, crowd_{}; std::future<Sound> reading_, gathering_; bool speaking_{false}; float duck_{1};
    std::array<::Music, 3> stems_{}; std::array<std::vector<unsigned char>, 3> files_; std::array<float, 3> level_{};
    std::future<std::array<std::vector<int16_t>, 3>> writing_; int theme_{-1};
    bool ready_{false};
};
}  // namespace ac::royale

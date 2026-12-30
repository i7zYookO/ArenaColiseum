#pragma once
// Sound effects synthesised at start-up: no audio files and a distinct shot
// for every weapon family.
#include "raylib.h"
#include <array>
#include <cstdint>
#include <functional>
namespace ac::royale {
enum class Snd : uint8_t { Pistol, Smg, Rifle, Shotgun, Sniper, Heavy, Launcher, Magic, Blast, Hit, Hurt, Block, Break, Jump, AirJump, Dash, Land, Pad,
    Chest, Pickup, Perk, Combo, Kill, Death, Heal, Reload, Zap, Zone, Click, Hover, Win,
    Step, StepSoft, Splash, Swap, Heart, Tick, Crit, Streak, Start, Cheer, Whoosh, Last,
    Laser, Roar, Alarm, Wave, Crumble, Ammo, Coin, Count };
class Sfx {
public:
    void Load();
    void Unload();
    void Play(Snd sound, float volume = 1, float pitch = 1, float pan = .5f);
    // Background of an arena, looped; -1 for silence.
    void Ambient(int theme, float volume);
    float master{.8f};
    // The same sounds as raw waves; whoever asks must unload them.
    static Wave Render(Snd sound);
    static Wave RenderAmbient(int theme);
    std::function<void(Snd, float, float, float)> listener;  // hears every sound that is asked for
private:
    static constexpr int kVoices = 5;
    std::array<std::array<Sound, kVoices>, static_cast<size_t>(Snd::Count)> voices_{};
    std::array<int, static_cast<size_t>(Snd::Count)> next_{};
    std::array<double, static_cast<size_t>(Snd::Count)> last_{};
    Sound ambient_{}; int ambientTheme_{-1};
    bool ready_{false};
};
}  // namespace ac::royale

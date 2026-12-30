#include "royale/Sfx.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
namespace ac::royale {
namespace {
constexpr int kRate = 22050;
struct Tone { float seconds, from, to, noise, square, decay; int steps; float stepRatio; float volume; };
// seconds, start Hz, end Hz, noise mix, square mix (rest is sine), decay power, arpeggio steps, ratio per step, volume
constexpr Tone kTones[] = {
    {.12f, 620, 160, .45f, .6f, 2.4f, 1, 1, .55f}, {.08f, 720, 260, .5f, .6f, 2.2f, 1, 1, .42f}, {.13f, 460, 120, .55f, .7f, 2.6f, 1, 1, .55f},
    {.26f, 260, 60, .85f, .4f, 2.4f, 1, 1, .75f}, {.34f, 980, 70, .55f, .5f, 3.2f, 1, 1, .7f}, {.22f, 180, 48, .55f, .8f, 2.2f, 1, 1, .75f},
    {.24f, 150, 420, .6f, .3f, 1.8f, 1, 1, .6f}, {.2f, 880, 330, .05f, .2f, 2.0f, 2, 1.5f, .45f}, {.55f, 130, 28, .92f, .3f, 2.6f, 1, 1, .95f},
    {.06f, 900, 500, .35f, .8f, 1.6f, 1, 1, .38f}, {.16f, 320, 110, .4f, .8f, 1.8f, 1, 1, .6f}, {.12f, 1300, 900, .15f, .3f, 2.4f, 1, 1, .42f},
    {.4f, 1500, 200, .55f, .3f, 2.0f, 3, .8f, .6f}, {.12f, 260, 520, 0, .5f, 1.6f, 1, 1, .3f}, {.14f, 380, 860, 0, .4f, 1.6f, 1, 1, .32f},
    {.16f, 700, 180, .8f, 0, 1.6f, 1, 1, .4f}, {.06f, 150, 70, .7f, .2f, 2.0f, 1, 1, .3f}, {.3f, 220, 980, .05f, .5f, 1.5f, 1, 1, .45f},
    {.5f, 392, 392, 0, .35f, 1.5f, 5, 1.26f, .5f}, {.16f, 520, 780, 0, .5f, 1.4f, 2, 1.5f, .42f}, {.34f, 523, 523, 0, .4f, 1.6f, 4, 1.25f, .48f},
    {.8f, 392, 392, 0, .55f, 1.3f, 8, 1.19f, .6f}, {.3f, 330, 330, .05f, .7f, 1.5f, 3, 1.34f, .55f}, {.7f, 420, 60, .2f, .7f, 1.3f, 5, .84f, .65f},
    {.26f, 600, 900, 0, .1f, 1.4f, 3, 1.25f, .42f}, {.1f, 340, 240, .5f, .6f, 2.0f, 2, 1.6f, .3f}, {.18f, 1800, 300, .6f, .9f, 1.8f, 4, 1.4f, .42f},
    {.9f, 180, 240, .05f, .6f, 1.0f, 3, 1.0f, .5f}, {.07f, 660, 880, 0, .5f, 1.6f, 1, 1, .4f}, {.03f, 520, 560, 0, .4f, 1.4f, 1, 1, .16f},
    {1.4f, 392, 392, 0, .45f, 1.0f, 9, 1.16f, .6f}};
static_assert(sizeof(kTones) / sizeof(kTones[0]) == static_cast<size_t>(Snd::Count), "one tone per sound");
Wave Build(const Tone& t, uint32_t seed) {
    const int n = static_cast<int>(t.seconds * kRate);
    auto* data = static_cast<int16_t*>(MemAlloc(static_cast<unsigned int>(n) * sizeof(int16_t)));
    float phase = 0, hold = 0; int holdLeft = 0; uint32_t r = seed * 2654435761u + 1;
    for (int i = 0; i < n; ++i) {
        const float u = static_cast<float>(i) / n;
        const float step = std::pow(t.stepRatio, std::floor(u * t.steps));
        const float f = t.from * std::pow(t.to / t.from, u) * step;
        phase += f / kRate; phase -= std::floor(phase);
        if (--holdLeft <= 0) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; hold = static_cast<float>(r & 0xffff) / 32768.0f - 1; holdLeft = std::max(1, static_cast<int>(kRate / std::max(800.0f, f * 14))); }
        const float sine = std::sin(phase * 2 * PI), square = phase < .5f ? .7f : -.7f;
        const float stepU = u * t.steps - std::floor(u * t.steps);
        const float env = std::pow(1 - u, t.decay) * std::min(1.0f, i / 40.0f) * (t.steps > 1 ? .55f + .45f * (1 - stepU) : 1);
        const float v = ((sine * (1 - t.square) + square * t.square) * (1 - t.noise) + hold * t.noise) * env * t.volume;
        data[i] = static_cast<int16_t>(std::clamp(v, -1.0f, 1.0f) * 30000);
    }
    return {static_cast<unsigned int>(n), kRate, 16, 1, data};
}
}  // namespace
void Sfx::Load() {
    if (!IsAudioDeviceReady()) return;
    for (size_t s = 0; s < voices_.size(); ++s) {
        Wave w = Build(kTones[s], static_cast<uint32_t>(s) + 5);
        voices_[s][0] = LoadSoundFromWave(w);
        UnloadWave(w);
        for (int v = 1; v < kVoices; ++v) voices_[s][v] = LoadSoundAlias(voices_[s][0]);
    }
    ready_ = true;
}
void Sfx::Unload() {
    if (!ready_) return;
    for (auto& s : voices_) { for (int v = 1; v < kVoices; ++v) UnloadSoundAlias(s[v]); UnloadSound(s[0]); }
    ready_ = false;
}
void Sfx::Play(Snd sound, float volume, float pitch, float pan) {
    const size_t s = static_cast<size_t>(sound);
    if (!ready_ || volume * master < .01f) return;
    const double now = GetTime();
    if (now - last_[s] < .025) return;  // a shotgun or a crowd must not stack the same sound
    last_[s] = now;
    Sound& voice = voices_[s][next_[s]++ % kVoices];
    SetSoundVolume(voice, std::clamp(volume, 0.0f, 1.0f) * master);
    SetSoundPitch(voice, std::clamp(pitch, .4f, 2.5f));
    SetSoundPan(voice, std::clamp(pan, 0.0f, 1.0f));
    PlaySound(voice);
}
}  // namespace ac::royale

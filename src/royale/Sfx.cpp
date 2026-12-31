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
    {1.4f, 392, 392, 0, .45f, 1.0f, 9, 1.16f, .6f},
    {.05f, 210, 90, .75f, .3f, 2.2f, 1, 1, .3f}, {.07f, 130, 70, .9f, 0, 1.8f, 1, 1, .3f}, {.45f, 240, 60, .8f, .1f, 1.7f, 3, .8f, .6f}, {.09f, 420, 640, .25f, .5f, 1.6f, 2, 1.4f, .32f},
    {.34f, 74, 44, .05f, .1f, 1.6f, 2, .92f, .95f}, {.07f, 1040, 1040, 0, .35f, 2.2f, 1, 1, .4f}, {.16f, 1480, 2100, .1f, .3f, 1.8f, 2, 1.33f, .42f}, {.5f, 440, 440, .03f, .55f, 1.3f, 5, 1.26f, .55f},
    {.7f, 262, 262, .04f, .6f, 1.1f, 4, 1.335f, .55f}, {1.5f, 900, 700, .96f, 0, .9f, 1, 1, .5f}, {.3f, 300, 1300, .85f, 0, 1.2f, 1, 1, .35f}, {1.0f, 220, 208, .04f, .8f, 1.0f, 4, 1.06f, .55f},
    {.55f, 1500, 90, .25f, .75f, 1.1f, 1, 1, .7f}, {.9f, 95, 46, .4f, .9f, 1.0f, 2, .82f, .85f}, {.9f, 520, 520, 0, .8f, .7f, 4, 1.12f, .5f}, {2.2f, 260, 120, .97f, 0, .6f, 1, 1, .75f},
    {.35f, 170, 60, .9f, .2f, 1.6f, 3, .85f, .6f}, {.18f, 300, 420, .35f, .7f, 1.6f, 3, 1.3f, .42f}, {.26f, 988, 988, 0, .4f, 1.5f, 2, 1.33f, .42f}};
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
// Six seconds that join without a click: every slow wave completes whole turns.
Wave BuildAmbient(int theme) {
    constexpr int seconds = 6, n = seconds * kRate;
    struct Air { float wind, tone, second, pulse, sparkle, spark; };
    // wind level, two drone notes (Hz), slow swell (turns per loop), how often and how high the small sounds are
    static constexpr Air airs[11] = {{.5f, 98, 147, 2, .2f, 1400}, {.16f, 55, 110, 6, .5f, 1900}, {.3f, 82, 123, 3, 3.4f, 2600}, {.55f, 49, 73, 4, 1.4f, 420}, {.85f, 110, 165, 2, .4f, 3100},
        {.1f, 62, 93, 5, .7f, 1250}, {.75f, 92, 138, 2, .2f, 900}, {.6f, 131, 196, 3, 1.1f, 2300}, {.6f, 69, 98, 1, .5f, 640}, {.14f, 131, 165, 6, 2.2f, 2100}, {.22f, 41, 62, 3, 1.1f, 880}};
    const Air& air = airs[theme];
    auto* data = static_cast<int16_t*>(MemAlloc(n * sizeof(int16_t)));
    std::vector<float> mix(n, 0.0f), noise(n);
    uint32_t r = 77u + static_cast<uint32_t>(theme) * 7919u;
    auto rnd = [&] { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return static_cast<float>(r & 0xffff) / 65535.0f; };
    for (float& v : noise) v = rnd() * 2 - 1;
    float low = 0, lower = 0;
    for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < n; ++i) {  // the first pass only settles the filter, so the ends meet
        const float t = static_cast<float>(i) / n * 2 * PI, open = .035f + .03f * std::sin(t * 2) + .02f * std::sin(t * 3 + 1);
        low += (noise[i] - low) * std::max(.012f, open); lower += (low - lower) * .2f;
        const float swell = .62f + .38f * std::sin(t * air.pulse);
        const float a = std::round(air.tone * seconds) * t, b = std::round(air.second * seconds) * t;
        mix[i] = lower * air.wind * 1.6f + (std::sin(a) + .5f * std::sin(a * 2)) * .05f * swell + std::sin(b) * .035f * (1.3f - swell);
    }
    for (int k = 0; k < static_cast<int>(air.sparkle * seconds); ++k) {
        const int at = static_cast<int>(rnd() * n), len = static_cast<int>(kRate * (.06f + rnd() * .16f)); const float f = air.spark * (.7f + rnd() * .6f), bend = rnd() - .4f, level = .03f + rnd() * .05f;
        for (int i = 0; i < len; ++i) { const float u = static_cast<float>(i) / len; mix[(at + i) % n] += std::sin(2 * PI * f * (1 + bend * u) * i / kRate) * (1 - u) * (1 - u) * std::min(1.0f, i / 60.0f) * level; }
    }
    for (int i = 0; i < n; ++i) data[i] = static_cast<int16_t>(std::clamp(mix[i], -1.0f, 1.0f) * 30000);
    return {static_cast<unsigned int>(n), kRate, 16, 1, data};
}
}  // namespace
Wave Sfx::Render(Snd s) { return Build(kTones[static_cast<size_t>(s)], static_cast<uint32_t>(s) + 5); }
Wave Sfx::RenderAmbient(int theme) { return BuildAmbient(theme); }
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
    Ambient(-1, 0);
    for (auto& s : voices_) { for (int v = 1; v < kVoices; ++v) UnloadSoundAlias(s[v]); UnloadSound(s[0]); }
    ready_ = false;
}
void Sfx::Ambient(int theme, float volume) {
    if (!ready_) return;
    if (theme != ambientTheme_) {
        if (ambientTheme_ >= 0) { StopSound(ambient_); UnloadSound(ambient_); }
        ambientTheme_ = theme;
        if (theme < 0) return;
        Wave w = BuildAmbient(theme); ambient_ = LoadSoundFromWave(w); UnloadWave(w);
    }
    if (theme < 0) return;
    SetSoundVolume(ambient_, std::clamp(volume, 0.0f, 1.0f) * master);
    if (!IsSoundPlaying(ambient_)) PlaySound(ambient_);
}
void Sfx::Play(Snd sound, float volume, float pitch, float pan) {
    const size_t s = static_cast<size_t>(sound);
    if (listener) listener(sound, volume, pitch, pan);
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

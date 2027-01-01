#include "royale/Sfx.h"
#include "royale/Music.h"
#include <chrono>
#include <cstring>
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
    {.35f, 170, 60, .9f, .2f, 1.6f, 3, .85f, .6f}, {.18f, 300, 420, .35f, .7f, 1.6f, 3, 1.3f, .42f}, {.26f, 988, 988, 0, .4f, 1.5f, 2, 1.33f, .42f},
    {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}};  // the last ones are made apart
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
struct Noise { uint32_t r; float operator()() { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return static_cast<float>(r & 0xffff) / 32768.0f - 1; } };
Wave Pack(std::vector<float> v, float peak = .92f) {
    float top = .001f; for (float x : v) top = std::max(top, std::fabs(x));
    auto* data = static_cast<int16_t*>(MemAlloc(static_cast<unsigned int>(v.size() * sizeof(int16_t))));
    for (size_t i = 0; i < v.size(); ++i) data[i] = static_cast<int16_t>(v[i] / top * peak * 32000);
    return {static_cast<unsigned int>(v.size()), kRate, 16, 1, data};
}
// A shot has a crack, a body that falls and a tail that rolls away.
struct Gun { float seconds, crack, body, from, to, tail, dark, ring; };
Wave BuildGun(const Gun& g, uint32_t seed) {
    const int n = static_cast<int>(g.seconds * kRate); std::vector<float> v(static_cast<size_t>(n)); Noise noise{seed * 7919u + 3};
    float low = 0, lower = 0, ph = 0;
    for (int i = 0; i < n; ++i) {
        const float t = i / static_cast<float>(kRate), u = i / static_cast<float>(n), x = noise();
        low += (x - low) * std::clamp(g.dark * (1 - .7f * u), .02f, 1.0f); lower += (low - lower) * .3f;
        ph += (g.to + (g.from - g.to) * std::exp(-t * 34)) / kRate;
        const float hit = (x - low) * g.crack * std::exp(-t * 120), body = std::sin(ph * 2 * PI) * g.body * std::exp(-t * 6 / g.seconds), tail = lower * g.tail * std::exp(-t * 4.5f / g.seconds) * 2, ring = g.ring * std::sin(2 * PI * 2300 * t) * std::exp(-t * 40);
        v[static_cast<size_t>(i)] = std::tanh((hit + body + tail + ring) * 1.9f) * std::min(1.0f, (n - i) / 200.0f);
    }
    return Pack(std::move(v));
}
// People: many hands, or many throats.
Wave BuildCrowd(float seconds, float claps, float voices, float rise, uint32_t seed) {
    const int n = static_cast<int>(seconds * kRate); std::vector<float> v(static_cast<size_t>(n)); Noise noise{seed};
    for (int k = 0; k < static_cast<int>(claps * seconds); ++k) {
        const int at = static_cast<int>((noise() * .5f + .5f) * (n - 700)); const float gain = (.3f + .7f * std::fabs(noise())) * .3f, tone = .3f + .4f * std::fabs(noise()); float a = 0, b = 0;
        for (int i = 0; i < 600; ++i) { const float x = noise(); a += (x - a) * tone; b += (a - b) * .16f; v[static_cast<size_t>(at + i)] += (a - b) * std::exp(-i / 90.0f) * gain; }
    }
    for (int k = 0; k < static_cast<int>(voices); ++k) {  // "eeeh": a buzz through two formants
        const float f = 150 + 210 * std::fabs(noise()), start = .12f * std::fabs(noise()) * seconds, sway = 4 + 2 * noise(); float p = std::fabs(noise()), a1 = 0, a2 = 0, b1 = 0, b2 = 0;
        const float f1 = 560 + 90 * noise(), f2 = 1750 + 260 * noise(), r = .975f, c1 = 2 * r * std::cos(2 * PI * f1 / kRate), c2 = 2 * r * std::cos(2 * PI * f2 / kRate);
        for (int i = static_cast<int>(start * kRate); i < n; ++i) {
            const float t = i / static_cast<float>(kRate) - start; p += f * (1 + .16f * (1 - std::exp(-t * 3)) + .012f * std::sin(t * sway * 6)) / kRate; p -= std::floor(p);
            const float x = (p * 2 - 1) * .5f + noise() * .25f, y1 = x + c1 * a1 - r * r * a2, y2 = x + c2 * b1 - r * r * b2; a2 = a1; a1 = y1; b2 = b1; b1 = y2;
            v[static_cast<size_t>(i)] += (y1 * .05f + y2 * .035f) * std::min(1.0f, t * 6) / std::sqrt(voices) * 1.6f;
        }
    }
    for (int i = 0; i < n; ++i) { const float u = i / static_cast<float>(n); v[static_cast<size_t>(i)] *= std::min(1.0f, u / rise) * std::pow(1 - u, .8f); }
    return Pack(std::move(v));
}
struct Hit { float at, hz, seconds; };
// Brass for the good news of the show.
Wave BuildBrass(std::initializer_list<Hit> notes, float seconds) {
    const int n = static_cast<int>(seconds * kRate); std::vector<float> v(static_cast<size_t>(n));
    for (const Hit& h : notes) for (int k = 0; k < 4; ++k) {
        float p = k * .23f, y = 0; const int a = static_cast<int>(h.at * kRate), len = static_cast<int>(h.seconds * kRate);
        for (int i = 0; i < len && a + i < n; ++i) { const float t = i / static_cast<float>(kRate); p += h.hz * (k == 3 ? .5f : 1 + (k - 1) * .005f) / kRate; p -= std::floor(p); y += ((p * 2 - 1) - y) * (.16f + .34f * std::min(1.0f, t * 14) * std::exp(-t * 2)); v[static_cast<size_t>(a + i)] += y * std::min(1.0f, t * 60) * std::min(1.0f, (len - i) / 900.0f) * .3f; }
    }
    const int d = kRate * 11 / 100; for (int i = d; i < n; ++i) v[static_cast<size_t>(i)] += v[static_cast<size_t>(i - d)] * .3f;
    return Pack(std::move(v));
}
Wave BuildGong() {
    constexpr int n = kRate * 2; std::vector<float> v(n); Noise noise{4242};
    const float parts[8] = {1, 1.48f, 1.93f, 2.41f, 2.97f, 3.62f, 4.31f, 5.2f}; float low = 0;
    for (int i = 0; i < n; ++i) { const float t = i / static_cast<float>(kRate); for (int k = 0; k < 8; ++k) v[static_cast<size_t>(i)] += std::sin(2 * PI * 92 * parts[k] * t + .6f * std::sin(t * (2 + k))) * std::exp(-t * (1.1f + k * .45f)) * (k ? .45f : 1) * std::min(1.0f, t * (90 - k * 8)); low += (noise() - low) * .2f; v[static_cast<size_t>(i)] += low * 2 * std::exp(-t * 26); }
    return Pack(std::move(v));
}
Wave BuildGrowl(float seconds, float from, float to) {
    const int n = static_cast<int>(seconds * kRate); std::vector<float> v(static_cast<size_t>(n)); Noise noise{99}; float p = 0, q = 0, low = 0, y = 0;
    for (int i = 0; i < n; ++i) {
        const float u = i / static_cast<float>(n), t = i / static_cast<float>(kRate), f = (from + (to - from) * u) * (1 + .09f * std::sin(t * 57) + .05f * std::sin(t * 23));
        p += f / kRate; p -= std::floor(p); q += f * .503f / kRate; q -= std::floor(q); low += (noise() - low) * .3f;
        const float x = std::tanh(((p * 2 - 1) + (q * 2 - 1) * .8f + low * 1.5f) * 1.8f); y += (x - y) * (.12f + .3f * std::sin(std::min(1.0f, u * 1.6f) * PI));
        v[static_cast<size_t>(i)] = y * std::min(1.0f, u * 9) * std::pow(1 - u, .7f);
    }
    return Pack(std::move(v));
}
Wave BuildSweep(float seconds, float from, float to, float wobble, float air, bool bell) {
    const int n = static_cast<int>(seconds * kRate); std::vector<float> v(static_cast<size_t>(n)); Noise noise{31}; float p = 0, low = 0;
    for (int i = 0; i < n; ++i) { const float u = i / static_cast<float>(n), t = i / static_cast<float>(kRate); p += from * std::pow(to / from, u) * (1 + .12f * std::sin(t * wobble)) / kRate; low += (noise() - low) * (.1f + .4f * u);
        v[static_cast<size_t>(i)] = (std::sin(p * 2 * PI) + (bell ? .6f * std::sin(p * 5.4f * PI) + .3f * std::sin(p * 9.2f * PI) : .3f * std::sin(p * 4 * PI)) + low * air * 2) * std::min(1.0f, u * 30) * std::pow(1 - u, 1.4f); }
    return Pack(std::move(v), .8f);
}
// Six seconds of stands full of people that join without a click.
Wave BuildAmbient() {
    constexpr int seconds = 6, n = seconds * kRate; std::vector<float> v(n), x(n); Noise noise{77};
    for (float& s : x) s = noise();
    float a = 0, b = 0;
    for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < n; ++i) { const float t = static_cast<float>(i) / n * 2 * PI; a += (x[static_cast<size_t>(i)] - a) * (.1f + .03f * std::sin(t * 3)); b += (a - b) * .03f; v[static_cast<size_t>(i)] = (a - b) * (.75f + .25f * std::sin(t * 2 + 1)); }
    return Pack(std::move(v), .7f);
}
// Recorded by a crowd of AI voices (tools/voces_ia.py); without the file, a synthetic one.
Wave FromStadium(const char* name, float seconds, int people, int pace) {
    const std::string file = std::string("media/publico/") + name + ".ogg"; Wave w{};
    w = LoadWave(file.c_str());
    return w.frameCount ? w : BuildCrowd(seconds, people, pace, .1f, 700 + people);
}
Wave Make(Snd s) {
    const auto seed = static_cast<uint32_t>(s) + 5;
    switch (s) {
        case Snd::Pistol: return BuildGun({.2f, .9f, .7f, 420, 120, .5f, .5f, .1f}, seed);
        case Snd::Smg: return BuildGun({.11f, .9f, .5f, 520, 170, .35f, .6f, .05f}, seed);
        case Snd::Rifle: return BuildGun({.2f, 1.1f, .8f, 360, 90, .7f, .45f, .08f}, seed);
        case Snd::Shotgun: return BuildGun({.42f, 1.2f, 1.1f, 240, 52, 1.2f, .3f, 0}, seed);
        case Snd::Sniper: return BuildGun({.75f, 1.5f, 1, 520, 60, 1, .35f, .3f}, seed);
        case Snd::Heavy: return BuildGun({.34f, .8f, 1.4f, 200, 44, .8f, .24f, .06f}, seed);
        case Snd::Launcher: return BuildGun({.4f, .4f, 1.1f, 90, 230, 1.1f, .3f, 0}, seed);
        case Snd::Blast: return BuildGun({1.0f, .9f, 1.5f, 150, 30, 1.9f, .16f, 0}, seed);
        case Snd::Cheer: return BuildCrowd(2.0f, 60, 26, .12f, 515);
        case Snd::Applause: return BuildCrowd(2.6f, 420, 9, .1f, 919);
        case Snd::Goal: return FromStadium("rugido", 4.5f, 260, 16);
        case Snd::Wow: return FromStadium("guau", 2.4f, 160, 20);
        case Snd::Ooh: return FromStadium("uuh", 2.0f, 120, 14);
        case Snd::Chant: return FromStadium("campeon", 3.5f, 200, 18);
        case Snd::Fanfare: return BuildBrass({{0, 392, .13f}, {.14f, 392, .13f}, {.28f, 523, .16f}, {.45f, 659, .75f}, {.45f, 523, .75f}, {.45f, 392, .75f}}, 1.35f);
        case Snd::Win: return BuildBrass({{0, 392, .18f}, {.2f, 523, .18f}, {.4f, 659, .18f}, {.6f, 784, .4f}, {1.02f, 659, .16f}, {1.2f, 784, 1.3f}, {1.2f, 659, 1.3f}, {1.2f, 523, 1.3f}, {1.2f, 1046, 1.3f}}, 2.7f);
        case Snd::Combo: return BuildBrass({{0, 523, .1f}, {.1f, 659, .1f}, {.2f, 784, .1f}, {.3f, 1046, .6f}, {.3f, 784, .6f}}, 1.05f);
        case Snd::Gong: return BuildGong();
        case Snd::Roar: return BuildGrowl(1.2f, 120, 58);
        case Snd::Laser: return BuildSweep(.6f, 1900, 110, 90, .3f, false);
        case Snd::Laser2: return BuildSweep(.16f, 1700, 420, 0, .1f, false);
        case Snd::Throw: return BuildSweep(.18f, 420, 200, 0, 1.6f, false);
        case Snd::Ice: return BuildSweep(.7f, 1500, 900, 40, .5f, true);
        case Snd::Portal: return BuildSweep(.55f, 170, 900, 60, .5f, false);
        default: return Build(kTones[static_cast<size_t>(s)], seed);
    }
}
Wave Mixed(int theme) {  // what the trailer hears
    const Song song = Compose(theme); const size_t n = song[0].size(); std::vector<float> v(n);
    for (size_t i = 0; i < n; ++i) v[i] = song[0][i] + .8f * song[1][i];
    Wave w = Pack(std::move(v)); w.sampleRate = kMusicRate; return w;
}
// A WAV file in memory: what the streams of raylib know how to read.
std::vector<unsigned char> AsFile(const std::vector<int16_t>& pcm) {
    const uint32_t bytes = static_cast<uint32_t>(pcm.size() * 2); std::vector<unsigned char> f(44 + bytes);
    auto put32 = [&](int at, uint32_t v) { std::memcpy(&f[static_cast<size_t>(at)], &v, 4); }; auto put16 = [&](int at, uint16_t v) { std::memcpy(&f[static_cast<size_t>(at)], &v, 2); };
    std::memcpy(&f[0], "RIFF", 4); put32(4, 36 + bytes); std::memcpy(&f[8], "WAVEfmt ", 8); put32(16, 16); put16(20, 1); put16(22, 1); put32(24, kMusicRate); put32(28, kMusicRate * 2); put16(32, 2); put16(34, 16); std::memcpy(&f[36], "data", 4); put32(40, bytes);
    std::memcpy(&f[44], pcm.data(), bytes); return f;
}
}  // namespace
Wave Sfx::Render(Snd s) { return Make(s); }
Wave Sfx::RenderAmbient(int theme) { return Mixed(theme); }
void Sfx::Load() {
    if (!IsAudioDeviceReady()) return;
    for (size_t s = 0; s < voices_.size(); ++s) {
        Wave w = Make(static_cast<Snd>(s));
        voices_[s][0] = LoadSoundFromWave(w);
        UnloadWave(w);
        for (int v = 1; v < kVoices; ++v) voices_[s][v] = LoadSoundAlias(voices_[s][0]);
    }
    ready_ = true;
}
void Sfx::Unload() {
    if (!ready_) return;
    Silence(); queue_.clear();
    if (speaking_) { UnloadSound(voice_); voice_ = {}; speaking_ = false; }
    if (reading_.valid()) { const Sound s = reading_.get(); if (s.frameCount) UnloadSound(s); }
    if (gathering_.valid()) crowd_ = gathering_.get();
    if (crowd_.frameCount) UnloadSound(crowd_);
    crowd_ = {};
    for (auto& s : voices_) { for (int v = 1; v < kVoices; ++v) UnloadSoundAlias(s[v]); UnloadSound(s[0]); }
    ready_ = false;
}
void Sfx::Music(int theme, float volume, float fight, float boss) {
    if (!ready_) return;
    if (theme != theme_) {
        Silence(); theme_ = theme;
        if (theme >= 0 && band) writing_ = std::async(std::launch::async, [theme] { return Compose(theme); });
    }
    if (theme < 0) return;
    if (writing_.valid() && writing_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        const Song song = writing_.get();
        SetAudioStreamBufferSizeDefault(4096);
        for (size_t s = 0; s < song.size(); ++s) { files_[s] = AsFile(song[s]); stems_[s] = LoadMusicStreamFromMemory(".wav", files_[s].data(), static_cast<int>(files_[s].size())); stems_[s].looping = true; level_[s] = s ? 0.0f : 1.0f; SetMusicVolume(stems_[s], 0); }
        SetAudioStreamBufferSizeDefault(0);
        for (::Music& m : stems_) PlayMusicStream(m);
    }
    {
        if (!crowd_.frameCount && !gathering_.valid()) gathering_ = std::async(std::launch::async, [] { Wave w = LoadWave("media/publico/ambiente.ogg"); if (!w.frameCount) w = BuildAmbient(); const Sound s = LoadSoundFromWave(w); UnloadWave(w); return s; });
    }
    if (gathering_.valid() && gathering_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) crowd_ = gathering_.get();
    const float dt = std::min(.1f, GetFrameTime());

    const float want[kStems] = {.8f, .25f + .75f * std::clamp(fight, 0.0f, 1.0f), std::clamp(boss, 0.0f, 1.0f)};
    for (size_t s = 0; s < stems_.size(); ++s) if (stems_[s].stream.buffer) {
        level_[s] += (want[s] - level_[s]) * std::min(1.0f, dt * (want[s] > level_[s] ? 2.4f : .5f));
        SetMusicVolume(stems_[s], std::clamp(level_[s] * volume * music * duck_, 0.0f, 1.0f)); UpdateMusicStream(stems_[s]);
    }
    if (crowd_.frameCount) { SetSoundVolume(crowd_, std::clamp(volume * master * (.1f + .12f * fight), 0.0f, 1.0f)); if (!IsSoundPlaying(crowd_)) PlaySound(crowd_); }
}
void Sfx::Silence() {
    if (writing_.valid()) writing_.get();
    for (::Music& m : stems_) { if (m.stream.buffer) { StopMusicStream(m); UnloadMusicStream(m); } m = {}; }
    for (auto& f : files_) f.clear();
    if (crowd_.frameCount) StopSound(crowd_);
    queue_.clear(); theme_ = -1;
}
// The announcers never talk over each other. What matters more goes first and
// old news are forgotten.
void Sfx::Speak(const std::string& clip, int weight) {
    if (speaker) speaker(clip, weight);
    if (!ready_ || voice * master < .01f) return;
    if (queue_.size() > 5) { auto low = std::min_element(queue_.begin(), queue_.end(), [](const Line& a, const Line& b) { return a.weight < b.weight; }); if (low->weight >= weight) return; queue_.erase(low); }
    queue_.push_back({clip, weight, GetTime()});
}
void Sfx::Update() {
    duck_ += ((speaking_ ? .42f : 1.0f) - duck_) * std::min(1.0f, std::min(.1f, GetFrameTime()) * 7);
    if (!ready_) return;
    if (speaking_ && !IsSoundPlaying(voice_)) { UnloadSound(voice_); voice_ = {}; speaking_ = false; }
    if (speaking_) { SetSoundVolume(voice_, std::clamp(master * voice * 1.25f, 0.0f, 1.0f)); return; }
    if (reading_.valid()) {
        if (reading_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        voice_ = reading_.get(); if (!voice_.frameCount) { voice_ = {}; return; }
        SetSoundVolume(voice_, std::clamp(master * voice * 1.25f, 0.0f, 1.0f)); PlaySound(voice_); speaking_ = true; return;
    }
    while (!queue_.empty() && GetTime() - queue_.front().when > 3 + 3 * queue_.front().weight) queue_.pop_front();
    if (queue_.empty()) return;
    const std::string file = "media/voz/" + queue_.front().clip + ".ogg"; queue_.pop_front();
    // Aside: opening a recording would stop the picture for a moment on a phone.
    reading_ = std::async(std::launch::async, [file] { Sound s{}; Wave w = LoadWave(file.c_str()); if (w.frameCount) { s = LoadSoundFromWave(w); UnloadWave(w); } return s; });
}
void Sfx::Play(Snd sound, float volume, float pitch, float pan) {
    const size_t s = static_cast<size_t>(sound);
    if (listener) listener(sound, volume, pitch, pan);
    const bool shot = sound <= Snd::Blast || sound == Snd::Laser || sound == Snd::Laser2 || sound == Snd::Throw || sound == Snd::Zap || sound == Snd::Ice || sound == Snd::Reload;
    const bool move = (sound >= Snd::Jump && sound <= Snd::Pad) || sound == Snd::Step || sound == Snd::StepSoft;
    const float loud = master * (shot ? shots : move ? moves : 1);
    if (!ready_ || volume * loud < .01f) return;
    const double now = GetTime();
    if (now - last_[s] < .025) return;  // a shotgun or a crowd must not stack the same sound
    last_[s] = now;
    Sound& one = voices_[s][next_[s]++ % kVoices];
    SetSoundVolume(one, std::clamp(volume, 0.0f, 1.0f) * loud);
    SetSoundPitch(one, std::clamp(pitch, .4f, 2.5f));
    SetSoundPan(one, std::clamp(pan, 0.0f, 1.0f));
    PlaySound(one);
}
}  // namespace ac::royale

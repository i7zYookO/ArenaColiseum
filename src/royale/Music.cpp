#include "royale/Music.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ac::royale {
namespace {
constexpr float kTau = 6.2831853f;
struct Style {
    float bpm; int root;             // MIDI note of the bass
    int scale, drums, lead;          // see the tables below
    std::array<int, 4> chords, more; // degrees of the scale, one per bar: verse and chorus
};
// minor, dorian, phrygian, harmonic minor, mixolydian, major
constexpr int kScales[6][7] = {{0, 2, 3, 5, 7, 8, 10}, {0, 2, 3, 5, 7, 9, 10}, {0, 1, 3, 5, 7, 8, 10}, {0, 2, 3, 5, 7, 8, 11}, {0, 2, 4, 5, 7, 9, 10}, {0, 2, 4, 5, 7, 9, 11}};
// drums: 0 club, 1 broken beat, 2 tribal, 3 march, 4 rock. lead: 0 square, 1 brass, 2 plucked, 3 flute, 4 bells
constexpr Style kStyles[] = {
    {132, 38, 0, 3, 1, {0, 5, 2, 6}, {5, 6, 0, 4}},  // Colosseum: fanfares
    {140, 33, 0, 0, 0, {0, 5, 6, 4}, {3, 5, 6, 6}},  // Neon
    {128, 36, 1, 2, 3, {0, 3, 0, 4}, {5, 3, 0, 6}},  // Jungle
    {144, 31, 2, 4, 1, {0, 1, 0, 6}, {5, 1, 3, 1}},  // Forge
    {136, 40, 3, 1, 4, {0, 5, 3, 4}, {0, 6, 5, 4}},  // Ice
    {142, 35, 1, 1, 0, {0, 2, 3, 5}, {3, 4, 5, 6}},  // Factory
    {130, 38, 2, 2, 2, {0, 1, 0, 1}, {3, 1, 6, 1}},  // Desert
    {138, 43, 5, 0, 1, {0, 4, 5, 3}, {3, 4, 5, 4}},  // Sky: high and bright
    {134, 34, 3, 4, 4, {0, 3, 4, 0}, {5, 3, 4, 4}},  // Castle
    {150, 45, 5, 0, 0, {0, 3, 4, 3}, {5, 3, 0, 4}},  // Candy
    {140, 32, 0, 1, 0, {0, 6, 5, 6}, {2, 3, 5, 4}},  // Space
    {126, 36, 1, 1, 4, {0, 3, 5, 4}, {5, 2, 3, 6}}, {146, 33, 0, 0, 1, {0, 5, 3, 6}, {5, 6, 2, 4}}, {132, 38, 3, 3, 1, {0, 3, 4, 0}, {5, 6, 4, 4}}, {138, 31, 2, 4, 0, {0, 1, 5, 1}, {3, 5, 1, 0}},
    {144, 41, 4, 0, 2, {0, 6, 3, 0}, {4, 3, 6, 4}}, {130, 35, 1, 2, 3, {0, 6, 3, 4}, {2, 3, 5, 6}}, {148, 40, 5, 1, 1, {0, 4, 3, 4}, {5, 3, 1, 4}}, {136, 34, 0, 4, 1, {0, 2, 6, 5}, {5, 6, 0, 6}},
    {142, 37, 3, 0, 4, {0, 5, 4, 4}, {3, 0, 5, 4}}, {134, 39, 4, 2, 2, {0, 3, 6, 4}, {5, 4, 3, 6}}};
constexpr int kBars = 16;

struct Player {
    std::vector<float>* out; int n;
    uint32_t r;
    float Rnd() { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return (r & 0xffff) / 65535.0f; }
    void Add(int i, float v) { (*out)[static_cast<size_t>(i % n)] += v; }
    void Kick(int at, float vol) {
        float ph = 0; const int len = kMusicRate * 26 / 100;
        for (int i = 0; i < len; ++i) { const float u = i / static_cast<float>(len), f = 46 + 150 * std::exp(-u * 16); ph += f / kMusicRate; Add(at + i, (std::sin(ph * kTau) + (i < 90 ? .5f * (1 - i / 90.0f) : 0)) * (1 - u) * (1 - u) * vol); }
    }
    void Snare(int at, float vol, float tone = 190) {
        const int len = kMusicRate * 19 / 100; float low = 0;
        for (int i = 0; i < len; ++i) { const float u = i / static_cast<float>(len), x = Rnd() * 2 - 1; low += (x - low) * .25f; Add(at + i, ((x - low) * std::pow(1 - u, 2.6f) * .8f + std::sin(kTau * tone * i / kMusicRate * (1 - .2f * u)) * std::pow(1 - u, 6.0f) * .8f) * vol); }
    }
    void Clap(int at, float vol) { for (int k = 0; k < 3; ++k) { const int len = kMusicRate * (k == 2 ? 14 : 2) / 100; float a = 0, b = 0; for (int i = 0; i < len; ++i) { const float u = i / static_cast<float>(len), x = Rnd() * 2 - 1; a += (x - a) * .5f; b += (a - b) * .12f; Add(at + k * 330 + i, (a - b) * (1 - u) * (1 - u) * vol * 1.4f); } } }
    void Hat(int at, float vol, float length) { const int len = static_cast<int>(kMusicRate * length); float a = 0; for (int i = 0; i < len; ++i) { const float u = i / static_cast<float>(len), x = Rnd() * 2 - 1, h = x - a; a = x; Add(at + i, h * std::pow(1 - u, 3.0f) * vol * .6f); } }
    void Crash(int at, float vol) { const int len = kMusicRate * 16 / 10; float a = 0; for (int i = 0; i < len; ++i) { const float u = i / static_cast<float>(len), x = Rnd() * 2 - 1, h = x - a * .7f; a = x; Add(at + i, h * std::pow(1 - u, 2.4f) * vol * .5f); } }
    void Tom(int at, float f, float vol) { float ph = 0; const int len = kMusicRate * 28 / 100; for (int i = 0; i < len; ++i) { const float u = i / static_cast<float>(len); ph += f * (1 + .7f * std::exp(-u * 14)) / kMusicRate; Add(at + i, (std::sin(ph * kTau) + .1f * (Rnd() - .5f)) * std::pow(1 - u, 2.2f) * vol); } }
    // Two or three saws a little out of tune through a filter that closes.
    void Saw(int at, int len, float f, float vol, float open, float close, float attack, int voices = 2, float drive = 1) {
        float ph[3] = {0, .37f, .71f}, y = 0, z = 0; const float tune[3] = {1, 1.006f, .994f};
        const int rel = std::min(len, kMusicRate / 25);
        for (int i = 0; i < len; ++i) {
            float x = 0; for (int k = 0; k < voices; ++k) { ph[k] += f * tune[k] / kMusicRate; ph[k] -= std::floor(ph[k]); x += ph[k] * 2 - 1; }
            const float t = i / static_cast<float>(kMusicRate), cut = std::clamp(close + (open - close) * std::exp(-t * 9), .01f, .9f);
            y += (x / voices - y) * cut; z += (y - z) * cut;
            Add(at + i, std::tanh(z * drive) * std::min(1.0f, t / attack) * std::min(1.0f, (len - i) / static_cast<float>(rel)) * vol);
        }
    }
    void Voice(int kind, int at, int len, float f, float vol) {
        if (kind == 1) { Saw(at, len, f, vol * 1.15f, .5f, .2f, .018f, 3); return; }
        float ph = 0; const float decay = kind == 2 ? 7.0f : kind == 4 ? 4.0f : .9f; if (kind == 4) len = std::max(len, kMusicRate / 2);
        const int rel = std::min(len, kMusicRate / 20);
        for (int i = 0; i < len; ++i) {
            const float t = i / static_cast<float>(kMusicRate), vib = kind == 2 || kind == 4 ? 1 : 1 + .006f * std::sin(t * 34) * std::min(1.0f, t * 5);
            ph += f * vib / kMusicRate; const float p = ph - std::floor(ph); float x;
            switch (kind) { case 0: x = (p < .32f ? .62f : -.38f); break; case 2: x = .7f * std::sin(ph * kTau) + .3f * (p * 2 - 1) * std::exp(-t * 16); break; case 3: x = std::sin(ph * kTau) + .22f * std::sin(ph * 2 * kTau); break; default: x = std::sin(ph * kTau) + .4f * std::sin(ph * 2.76f * kTau) * std::exp(-t * 8) + .2f * std::sin(ph * 5.4f * kTau) * std::exp(-t * 14); }
            Add(at + i, x * std::exp(-t * decay) * std::min(1.0f, i / 130.0f) * std::min(1.0f, (len - i) / static_cast<float>(rel)) * vol * .8f);
        }
    }
};
}  // namespace

float SongTempo(int theme) { return kStyles[static_cast<size_t>(theme) % std::size(kStyles)].bpm; }

Song Compose(int theme) {
    const Style& st = kStyles[static_cast<size_t>(theme) % std::size(kStyles)];
    const float step = kMusicRate * 60 / st.bpm / 4;  // a sixteenth
    const int n = static_cast<int>(step * 16 * kBars);
    std::array<std::vector<float>, kStems> mix; for (auto& m : mix) m.assign(static_cast<size_t>(n), 0.0f);
    uint32_t seed = 9973u * static_cast<uint32_t>(theme + 3) + 17;
    Player base{&mix[0], n, seed}, fight{&mix[1], n, seed * 7 + 1}, boss{&mix[2], n, seed * 13 + 5};
    auto at = [&](int bar, float s) { return static_cast<int>((bar * 16 + s) * step); };
    auto note = [&](int degree, int octave) { const int d = ((degree % 7) + 7) % 7, o = octave + (degree - d) / 7; return 440.0f * std::pow(2.0f, (st.root + kScales[st.scale][d] + 12 * o - 69) / 12.0f); };
    auto chord = [&](int bar) { return bar % 16 < 8 ? st.chords[static_cast<size_t>(bar % 4)] : st.more[static_cast<size_t>(bar % 4)]; };

    // Drums.
    static constexpr const char* kicks[5] = {"x...x...x...x...", "x.....x...x.....", "x..x..x...x..x..", "x...x..xx...x.x.", "x.x...x.x.x....."};
    static constexpr const char* snares[5] = {"....x.......x...", "....x..x.x..x...", "....x.......x..x", "x.xxx.x.x.xxxxxx", "....x.......x..."};
    for (int bar = 0; bar < kBars; ++bar) {
        const bool fill = bar % 8 == 7;
        for (int s = 0; s < 16; ++s) {
            if (kicks[st.drums][s] == 'x' && !(fill && s > 11)) base.Kick(at(bar, static_cast<float>(s)), .85f);
            if (snares[st.drums][s] == 'x') { const bool strong = s == 4 || s == 12; base.Snare(at(bar, static_cast<float>(s)), strong ? .5f : .2f, st.drums == 3 ? 230.0f : 190.0f); if (strong) fight.Clap(at(bar, static_cast<float>(s)), .4f); }
            if (st.drums == 2 && (s % 3 == 0 || s == 14)) base.Tom(at(bar, static_cast<float>(s)), s % 2 ? 92.0f : 138.0f, .34f);
            const float swing = s % 2 ? .12f : 0;
            if (s % 2 == 0) base.Hat(at(bar, static_cast<float>(s)), s % 4 == 2 ? .34f : .2f, s % 4 == 2 ? .11f : .04f);
            fight.Hat(at(bar, s + swing), s % 4 == 0 ? .12f : .2f, .03f);
            if (fill && s >= 8) base.Tom(at(bar, static_cast<float>(s)), 190.0f - (s - 8) * 14, .4f);
            if (fill && s >= 12) fight.Snare(at(bar, static_cast<float>(s)), .24f + .06f * (s - 12));
        }
        if (bar % 8 == 0) { base.Crash(at(bar, 0), .4f); boss.Crash(at(bar, 0), .5f); }
        // The boss brings double drums.
        for (int s = 0; s < 16; s += 2) boss.Kick(at(bar, static_cast<float>(s)), s % 4 ? .4f : .3f);
        boss.Tom(at(bar, 0), 58, .8f); boss.Tom(at(bar, 6), 64, .55f); boss.Tom(at(bar, 10), 58, .6f);
    }
    // Bass, chords and a quick arpeggio.
    static constexpr int walks[5][16] = {{-1, -1, 0, -1, -1, -1, 0, -1, -1, -1, 0, -1, -1, 7, 0, 4}, {0, -1, -1, 0, -1, -1, 7, -1, 0, -1, 0, -1, 4, -1, 7, -1}, {0, -1, -1, 0, -1, -1, 0, -1, 0, -1, -1, 4, -1, -1, 7, -1}, {0, -1, 0, -1, 0, -1, 4, -1, 0, -1, 0, -1, 7, -1, 4, -1}, {0, 0, -1, 0, 0, -1, 0, 0, -1, 0, 0, -1, 7, -1, 4, -1}};
    for (int bar = 0; bar < kBars; ++bar) {
        const int c = chord(bar);
        for (int s = 0; s < 16; ++s) if (walks[st.drums][s] >= 0) { const float f = note(c + walks[st.drums][s], 0); base.Saw(at(bar, static_cast<float>(s)), static_cast<int>(step * 1.7f), f, .62f, .34f, .07f, .004f, 2, 1.8f); }
        const int arp[4] = {0, 2, 4, 7};
        for (int s = 0; s < 16; ++s) if ((s * 5 + bar) % 8 != 3) base.Voice(2, at(bar, static_cast<float>(s)), static_cast<int>(step * 1.5f), note(c + arp[(s + (bar % 2 ? s / 4 : 0)) % 4], 3), .1f + (s % 4 == 0 ? .05f : 0));
        for (int s : {0, 3, 6, 10, 13}) if (bar % 4 != 3 || s < 11) for (int k = 0; k < 3; ++k) fight.Saw(at(bar, static_cast<float>(s)), static_cast<int>(step * (s == 0 ? 2.6f : 1.4f)), note(c + k * 2, 2), .17f, .55f, .12f, .006f, 3);
        for (int k = 0; k < 2; ++k) boss.Saw(at(bar, 0), static_cast<int>(step * 15.5f), note(c + k * 4, k ? 1 : 0), .3f, .3f, .22f, .06f, 3, 2.4f);
        for (int s : {0, 4, 7, 12}) boss.Saw(at(bar, static_cast<float>(s)), static_cast<int>(step * 2), note(c, 0), .3f, .7f, .1f, .003f, 2, 3.5f);
    }
    // The tune: a phrase of two bars, answered, and a higher one for the chorus.
    Player luck{&mix[1], n, seed * 31 + 7};
    static constexpr int rhythms[4][9] = {{0, 3, 6, 8, 12, 14, -1, -1, -1}, {0, 2, 4, 7, 10, 12, -1, -1, -1}, {0, 4, 6, 10, 12, -1, -1, -1, -1}, {0, 3, 6, 9, 12, 14, -1, -1, -1}};
    int phrase[2][2][8], beats[2][2]; const int tones[6] = {0, 2, 4, 7, 4, 2};
    for (int part = 0; part < 2; ++part) for (int b = 0; b < 2; ++b) {
        beats[part][b] = static_cast<int>(luck.Rnd() * 3.99f); int walk = static_cast<int>(luck.Rnd() * 3);
        for (int k = 0; k < 8; ++k) { walk = std::clamp(walk + static_cast<int>(luck.Rnd() * 3.99f) - 1 - (walk > 3), 0, 5); phrase[part][b][k] = tones[walk] + (k % 2 && luck.Rnd() > .7f ? 1 : 0); }
    }
    std::vector<float> tune(static_cast<size_t>(n), 0.0f); Player solo{&tune, n, seed + 3};
    for (int bar = 0; bar < kBars; ++bar) {
        const int part = bar < 8 ? 0 : 1, b = bar % 2, c = chord(bar); const int* rh = rhythms[beats[part][b]];
        for (int k = 0; k < 8 && rh[k] >= 0; ++k) {
            const int next = rh[k + 1] >= 0 ? rh[k + 1] : 16; const bool last = bar % 4 == 3 && next == 16;
            const int degree = last ? c + (part ? 4 : 0) : c + phrase[part][b][k];
            solo.Voice(st.lead, at(bar, static_cast<float>(rh[k])), static_cast<int>(step * (next - rh[k]) * (last ? 1.6f : .92f)), note(degree, st.root > 39 ? 2 : 3), .3f);
            if (part) solo.Voice(st.lead == 0 ? 1 : 0, at(bar, static_cast<float>(rh[k])), static_cast<int>(step * (next - rh[k]) * .8f), note(degree - 3, st.root > 39 ? 2 : 3), .1f);
        }
    }
    const int d = static_cast<int>(step * 3);  // echo that keeps the time
    for (int i = 0; i < n; ++i) mix[1][static_cast<size_t>(i)] += tune[static_cast<size_t>(i)] + .34f * tune[static_cast<size_t>((i + n - d) % n)] + .16f * tune[static_cast<size_t>((i + n - 2 * d) % n)];
    Song song;
    const float gain[kStems] = {.62f, .62f, .5f};
    for (int s = 0; s < kStems; ++s) {
        song[static_cast<size_t>(s)].resize(static_cast<size_t>(n));
        for (int i = 0; i < n; ++i) song[static_cast<size_t>(s)][static_cast<size_t>(i)] = static_cast<int16_t>(std::tanh(mix[static_cast<size_t>(s)][static_cast<size_t>(i)] * gain[s] * 1.3f) * 29000);
    }
    return song;
}
}  // namespace ac::royale

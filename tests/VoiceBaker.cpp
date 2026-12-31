// Turns the raw voices of the announcers into the sound of a show: trimmed,
// loud, with the echo of a stadium. ArenaVoiceBaker IN OUT
#include "raylib.h"
#include <cstdint>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
int main(int argc, char** argv) {
    if (argc < 3) return 1;
    SetTraceLogLevel(LOG_WARNING); MakeDirectory(argv[2]);
    FilePathList files = LoadDirectoryFilesEx(argv[1], ".wav", false); float seconds = 0; int bytes = 0;
    for (unsigned int i = 0; i < files.count; ++i) {
        Wave w = LoadWave(files.paths[i]); constexpr int rate = 22050; WaveFormat(&w, rate, 16, 1);
        const auto* in = static_cast<const int16_t*>(w.data); int a = 0, b = static_cast<int>(w.frameCount) - 1;
        while (a < b && std::abs(in[a]) < 500) ++a;
        while (b > a && std::abs(in[b]) < 500) --b;
        const int n = b - a + 1, tail = rate * 28 / 100; std::vector<float> v(static_cast<size_t>(n + tail), 0.0f);
        // Without the lowest part, brighter, and squeezed so it is always heard.
        float low = 0, mid = 0, level = 0;
        for (int k = 0; k < n; ++k) {
            const float x = in[a + k] / 32768.0f; low += (x - low) * .045f; const float high = x - low; mid += (high - mid) * .42f;
            float y = high + (high - mid) * 1.1f; level = std::max(std::fabs(y), level * .9994f); y *= std::min(5.0f, .62f / std::max(.05f, level));
            v[static_cast<size_t>(k)] = std::tanh(y * 1.5f);
        }
        std::vector<float> out = v;
        const struct { float ms, gain; } echoes[] = {{57, .2f}, {113, .15f}, {171, .1f}, {239, .06f}};
        for (auto e : echoes) { const int d = static_cast<int>(e.ms * rate / 1000); float soft = 0; for (size_t k = static_cast<size_t>(d); k < out.size(); ++k) { soft += (v[k - static_cast<size_t>(d)] - soft) * .35f; out[k] += soft * e.gain; } }
        float peak = .01f; for (float x : out) peak = std::max(peak, std::fabs(x));
        auto* data = static_cast<int16_t*>(MemAlloc(static_cast<unsigned int>(out.size() * 2)));
        for (size_t k = 0; k < out.size(); ++k) data[k] = static_cast<int16_t>(out[k] / peak * 30500);
        UnloadWave(w); w = {static_cast<unsigned int>(out.size()), rate, 16, 1, data};
        const char* name = TextFormat("%s/%s.qoa", argv[2], GetFileNameWithoutExt(files.paths[i])); ExportWave(w, name); seconds += out.size() / static_cast<float>(rate); bytes += GetFileLength(name); UnloadWave(w);
    }
    std::printf("%u voces, %.0f s, %d KB\n", files.count, seconds, bytes / 1024); UnloadDirectoryFiles(files);
}

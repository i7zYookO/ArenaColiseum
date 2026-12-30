#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
// H.264 + AAC .mp4 through Windows Media Foundation, so no extra program is needed.
class VideoWriter {
public:
    VideoWriter(const std::string& path, int width, int height, int fps, int rate);
    ~VideoWriter();
    bool ok() const;
    void Frame(const uint8_t* rgba, bool upsideDown);  // top row first unless upsideDown
    void Sound(const std::vector<int16_t>& stereo);
    bool Finish();
private:
    struct Impl; std::unique_ptr<Impl> i_;
};
std::vector<std::vector<uint8_t>> ReadVideo(const std::string& path, double every, int& width, int& height, double& soundPeak);

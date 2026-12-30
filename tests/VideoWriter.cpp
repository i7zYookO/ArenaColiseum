#include "VideoWriter.h"
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <algorithm>
#include <cmath>
#include <cstring>
struct VideoWriter::Impl {
    IMFSinkWriter* w{nullptr}; DWORD video{0}, audio{0}; int width, height, fps, rate; LONGLONG frames{0}, samples{0}; bool ok{false};
    bool Write(DWORD stream, const void* data, DWORD size, LONGLONG at, LONGLONG length, bool flip) {
        IMFMediaBuffer* buffer = nullptr; IMFSample* sample = nullptr; BYTE* to = nullptr;
        bool good = SUCCEEDED(MFCreateMemoryBuffer(size, &buffer)) && SUCCEEDED(buffer->Lock(&to, nullptr, nullptr));
        if (good) {
            if (stream == video) for (int y = 0; y < height; ++y) {  // RGBA to BGRX
                const uint8_t* s = static_cast<const uint8_t*>(data) + static_cast<size_t>(flip ? height - 1 - y : y) * width * 4; uint8_t* d = to + static_cast<size_t>(y) * width * 4;
                for (int x = 0; x < width; ++x, s += 4, d += 4) { d[0] = s[2]; d[1] = s[1]; d[2] = s[0]; d[3] = 255; }
            } else std::memcpy(to, data, size);
            buffer->Unlock(); buffer->SetCurrentLength(size);
            good = SUCCEEDED(MFCreateSample(&sample)) && SUCCEEDED(sample->AddBuffer(buffer)) && SUCCEEDED(sample->SetSampleTime(at)) && SUCCEEDED(sample->SetSampleDuration(length)) && SUCCEEDED(w->WriteSample(stream, sample));
        }
        if (sample) sample->Release();
        if (buffer) buffer->Release();
        return good;
    }
};
VideoWriter::VideoWriter(const std::string& path, int width, int height, int fps, int rate) : i_(new Impl) {
    Impl& i = *i_; i.width = width; i.height = height; i.fps = fps; i.rate = rate;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); MFStartup(MF_VERSION);
    const std::wstring wide(path.begin(), path.end());
    if (FAILED(MFCreateSinkWriterFromURL(wide.c_str(), nullptr, nullptr, &i.w))) return;
    auto type = [&](const GUID& major, const GUID& sub) { IMFMediaType* t = nullptr; MFCreateMediaType(&t); t->SetGUID(MF_MT_MAJOR_TYPE, major); t->SetGUID(MF_MT_SUBTYPE, sub); return t; };
    auto picture = [&](IMFMediaType* t) { MFSetAttributeSize(t, MF_MT_FRAME_SIZE, width, height); MFSetAttributeRatio(t, MF_MT_FRAME_RATE, fps, 1); MFSetAttributeRatio(t, MF_MT_PIXEL_ASPECT_RATIO, 1, 1); t->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive); };
    auto sound = [&](IMFMediaType* t) { t->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2); t->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, rate); t->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16); };
    IMFMediaType* vo = type(MFMediaType_Video, MFVideoFormat_H264); picture(vo); vo->SetUINT32(MF_MT_AVG_BITRATE, 1550000);
    IMFMediaType* vi = type(MFMediaType_Video, MFVideoFormat_RGB32); picture(vi); vi->SetUINT32(MF_MT_DEFAULT_STRIDE, static_cast<UINT32>(width * 4));
    IMFMediaType* ao = type(MFMediaType_Audio, MFAudioFormat_AAC); sound(ao); ao->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 20000);
    IMFMediaType* ai = type(MFMediaType_Audio, MFAudioFormat_PCM); sound(ai); ai->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4); ai->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, rate * 4);
    i.ok = SUCCEEDED(i.w->AddStream(vo, &i.video)) && SUCCEEDED(i.w->SetInputMediaType(i.video, vi, nullptr)) && SUCCEEDED(i.w->AddStream(ao, &i.audio)) && SUCCEEDED(i.w->SetInputMediaType(i.audio, ai, nullptr)) && SUCCEEDED(i.w->BeginWriting());
    for (IMFMediaType* t : {vo, vi, ao, ai}) t->Release();
}
VideoWriter::~VideoWriter() { if (i_->w) i_->w->Release(); MFShutdown(); CoUninitialize(); }
bool VideoWriter::ok() const { return i_->ok; }
void VideoWriter::Frame(const uint8_t* rgba, bool upsideDown) { Impl& i = *i_; i.ok = i.ok && i.Write(i.video, rgba, static_cast<DWORD>(i.width * i.height * 4), i.frames * 10000000 / i.fps, 10000000 / i.fps, upsideDown); ++i.frames; }
void VideoWriter::Sound(const std::vector<int16_t>& s) { Impl& i = *i_; const LONGLONG n = static_cast<LONGLONG>(s.size() / 2); i.ok = i.ok && i.Write(i.audio, s.data(), static_cast<DWORD>(s.size() * 2), i.samples * 10000000 / i.rate, n * 10000000 / i.rate, false); i.samples += n; }
bool VideoWriter::Finish() { return i_->ok && SUCCEEDED(i_->w->Finalize()); }
// Decodes the finished file again: proves it plays and returns one picture every `every` seconds.
std::vector<std::vector<uint8_t>> ReadVideo(const std::string& path, double every, int& width, int& height, double& soundPeak) {
    std::vector<std::vector<uint8_t>> out; soundPeak = 0; CoInitializeEx(nullptr, COINIT_MULTITHREADED); MFStartup(MF_VERSION);
    IMFAttributes* options = nullptr; MFCreateAttributes(&options, 1); options->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, 1);
    IMFSourceReader* r = nullptr; const std::wstring wide(path.begin(), path.end());
    if (SUCCEEDED(MFCreateSourceReaderFromURL(wide.c_str(), options, &r))) {
        auto want = [&](DWORD stream, const GUID& major, const GUID& sub) { IMFMediaType* t = nullptr; MFCreateMediaType(&t); t->SetGUID(MF_MT_MAJOR_TYPE, major); t->SetGUID(MF_MT_SUBTYPE, sub); r->SetCurrentMediaType(stream, nullptr, t); t->Release(); };
        const DWORD v = static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), a = static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM);
        want(v, MFMediaType_Video, MFVideoFormat_RGB32); want(a, MFMediaType_Audio, MFAudioFormat_PCM);
        IMFMediaType* now = nullptr; UINT32 w = 0, h = 0; if (SUCCEEDED(r->GetCurrentMediaType(v, &now))) { MFGetAttributeSize(now, MF_MT_FRAME_SIZE, &w, &h); now->Release(); } width = static_cast<int>(w); height = static_cast<int>(h);
        for (DWORD stream : {v, a}) for (double next = 0;;) {
            DWORD flags = 0; LONGLONG at = 0; IMFSample* s = nullptr; if (FAILED(r->ReadSample(stream, 0, nullptr, &flags, &at, &s)) || (flags & MF_SOURCE_READERF_ENDOFSTREAM)) { if (s) s->Release(); break; }
            if (!s) continue;
            if (stream == a || at / 1e7 >= next) {
                IMFMediaBuffer* b = nullptr; BYTE* p = nullptr; DWORD n = 0; s->ConvertToContiguousBuffer(&b); b->Lock(&p, nullptr, &n);
                if (stream == v) { std::vector<uint8_t> px(p, p + n); for (size_t i = 0; i + 3 < px.size(); i += 4) { std::swap(px[i], px[i + 2]); px[i + 3] = 255; } out.push_back(std::move(px)); next += every; }
                else for (DWORD i = 0; i + 1 < n; i += 2) soundPeak = std::max(soundPeak, std::abs(static_cast<double>(*reinterpret_cast<int16_t*>(p + i))));
                b->Unlock(); b->Release();
            }
            s->Release();
        }
        r->Release();
    }
    options->Release(); MFShutdown(); return out;
}

#pragma once

// FSB5 (FMOD) + FADPCM decoder.
// Layout/algorithm follows vgmstream (fsb5.c / fadpcm_decoder.c).

#include <cstdint>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace FsbDecoder {

namespace detail {
inline uint32_t rd32(const uint8_t* p) { uint32_t v; std::memcpy(&v, p, 4); return v; }
inline uint64_t rd64(const uint8_t* p) { uint64_t v; std::memcpy(&v, p, 8); return v; }
inline int16_t  rd16s(const uint8_t* p) { int16_t v; std::memcpy(&v, p, 2); return v; }
inline int16_t clamp16(int32_t v) { return static_cast<int16_t>(v > 32767 ? 32767 : (v < -32768 ? -32768 : v)); }

// FADPCM frame: 0x8C bytes -> 256 samples for ONE channel.
inline void decodeFrame(const uint8_t* frame, int16_t* out /*256*/) {
    static const int8_t kCoefs[8][2] = { {0,0}, {60,0}, {122,60}, {115,52}, {98,55}, {0,0}, {0,0}, {0,0} };
    uint32_t coefs  = rd32(frame + 0x00);
    uint32_t shifts = rd32(frame + 0x04);
    int32_t hist1 = rd16s(frame + 0x08);
    int32_t hist2 = rd16s(frame + 0x0A);
    int n = 0;
    for (int i = 0; i < 8; ++i) {
        int index = ((coefs >> (i * 4)) & 0x0F) % 0x07;
        int shift = 22 - static_cast<int>((shifts >> (i * 4)) & 0x0F);
        int c1 = kCoefs[index][0];
        int c2 = kCoefs[index][1];
        for (int j = 0; j < 4; ++j) {
            uint32_t nibbles = rd32(frame + 0x0C + 0x10 * i + 0x04 * j);
            for (int k = 0; k < 8; ++k) {
                int32_t sample = (nibbles >> (k * 4)) & 0x0F;
                sample = static_cast<int32_t>(static_cast<uint32_t>(sample) << 28) >> shift;
                sample = (sample - hist2 * c2 + hist1 * c1) >> 6;
                sample = clamp16(sample);
                out[n++] = static_cast<int16_t>(sample);
                hist2 = hist1;
                hist1 = sample;
            }
        }
    }
}
} // namespace detail

// Output is interleaved int16 (channels interleaved).
inline bool decodeFadpcmFile(const std::string& path, std::vector<int16_t>& outPcm, int& outSampleRate, int& outChannels) {
    using namespace detail;
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) return false;
    std::streamsize fileSize = file.tellg();
    if (fileSize < 0x3C + 8) return false;
    file.seekg(0, std::ios::beg);
    std::vector<uint8_t> data(static_cast<size_t>(fileSize));
    if (!file.read(reinterpret_cast<char*>(data.data()), fileSize)) return false;

    if (std::memcmp(data.data(), "FSB5", 4) != 0) return false;
    uint32_t version     = rd32(&data[0x04]);
    uint32_t numStreams  = rd32(&data[0x08]);
    uint32_t shSize      = rd32(&data[0x0C]);
    uint32_t nameSize    = rd32(&data[0x10]);
    uint32_t dataSize    = rd32(&data[0x14]);
    uint32_t codec       = rd32(&data[0x18]);
    if (version != 1 || numStreams < 1 || (codec != 0x10 && codec != 0x02)) return false;

    const size_t baseHeader = 0x3C;
    if (baseHeader + shSize + nameSize > data.size()) return false;

    uint64_t mode = rd64(&data[baseHeader]);
    uint32_t numSamples = static_cast<uint32_t>((mode >> 34) & 0x3FFFFFFF);
    uint32_t dataOffset = static_cast<uint32_t>(((mode >> 7) & 0x07FFFFFF) << 5);

    int channels = 1;
    switch ((mode >> 5) & 0x03) {
        case 0: channels = 1; break;
        case 1: channels = 2; break;
        case 2: channels = 6; break;
        default: channels = 8; break;
    }
    static const int kFreqs[11] = { 4000, 8000, 11000, 11025, 16000, 22050, 24000, 32000, 44100, 48000, 96000 };
    uint32_t fi = static_cast<uint32_t>((mode >> 1) & 0x0F);
    if (fi > 10) return false;
    int sampleRate = kFreqs[fi];

    if (mode & 1) {
        size_t pos = baseHeader + 8;
        size_t maxPos = baseHeader + shSize;
        while (pos + 4 <= maxPos) {
            uint32_t flag = rd32(&data[pos]);
            uint32_t type = (flag >> 25) & 0x7F;
            uint32_t size = (flag >> 1) & 0xFFFFFF;
            bool cont = (flag & 1) != 0;
            if (pos + 4 + size > data.size()) break;
            if (type == 1 && size >= 1) channels = data[pos + 4];
            else if (type == 2 && size >= 4) sampleRate = static_cast<int>(rd32(&data[pos + 4]));
            pos += 4 + size;
            if (!cont) break;
        }
    }
    if (channels < 1 || channels > 2 || sampleRate <= 0 || numSamples == 0) return false;

    size_t streamStart = baseHeader + shSize + nameSize + dataOffset;
    if (streamStart >= data.size()) return false;
    size_t streamEnd = std::min(data.size(), baseHeader + shSize + nameSize + static_cast<size_t>(dataSize));
    if (streamEnd <= streamStart) return false;

    if (codec == 0x02) {
        // PCM16 (little-endian interleaved int16)
        const size_t bytesPerFrame = sizeof(int16_t) * static_cast<size_t>(channels);
        const size_t availFrames = (streamEnd - streamStart) / bytesPerFrame;
        const size_t frames = std::min<size_t>(availFrames, numSamples);
        if (frames == 0) return false;
        const size_t totalSamples = frames * static_cast<size_t>(channels);
        outPcm.resize(totalSamples);
        const uint8_t* src = &data[streamStart];
        for (size_t i = 0; i < totalSamples; ++i) {
            outPcm[i] = rd16s(src + i * 2);
        }
        outSampleRate = sampleRate;
        outChannels = channels;
        return true;
    }

    // FADPCM (codec == 0x10): Frames are interleaved per channel: [ch0 frame][ch1 frame][ch0 frame]...
    const size_t kFrame = 0x8C;
    const int kSamplesPerFrame = 256;
    std::vector<std::vector<int16_t>> chan(channels);
    for (auto& c : chan) c.reserve(numSamples + kSamplesPerFrame);

    size_t pos = streamStart;
    int16_t tmp[256];
    while (pos + kFrame * channels <= streamEnd && chan[0].size() < numSamples) {
        for (int c = 0; c < channels; ++c) {
            decodeFrame(&data[pos], tmp);
            chan[c].insert(chan[c].end(), tmp, tmp + kSamplesPerFrame);
            pos += kFrame;
        }
    }
    if (chan[0].empty()) return false;

    size_t frames = std::min<size_t>(chan[0].size(), numSamples);
    outPcm.resize(frames * channels);
    for (size_t i = 0; i < frames; ++i)
        for (int c = 0; c < channels; ++c)
            outPcm[i * channels + c] = chan[c][i];

    outSampleRate = sampleRate;
    outChannels = channels;
    return true;
}

} // namespace FsbDecoder

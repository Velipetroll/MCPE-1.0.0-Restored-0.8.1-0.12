#pragma once

#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace FsbDecoder {

inline bool decodeFadpcmFile(const std::string& path, std::vector<int16_t>& outPcm, int& outSampleRate, int& outChannels) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) return false;
    std::streamsize fileSize = file.tellg();
    if (fileSize < 68) return false;
    file.seekg(0, std::ios::beg);
    std::vector<uint8_t> data(static_cast<size_t>(fileSize));
    if (!file.read(reinterpret_cast<char*>(data.data()), fileSize)) return false;

    if (std::memcmp(data.data(), "FSB5", 4) != 0) return false;
    uint32_t version = *reinterpret_cast<const uint32_t*>(data.data() + 4);
    uint32_t numSamples = *reinterpret_cast<const uint32_t*>(data.data() + 8);
    uint32_t shSize = *reinterpret_cast<const uint32_t*>(data.data() + 12);
    uint32_t nameSize = *reinterpret_cast<const uint32_t*>(data.data() + 16);
    uint32_t dataSize = *reinterpret_cast<const uint32_t*>(data.data() + 20);
    uint32_t mode = *reinterpret_cast<const uint32_t*>(data.data() + 24);
    if (version != 1 || numSamples < 1 || mode != 16) return false;

    size_t headerSize = 60;
    if (headerSize + shSize + nameSize > data.size()) return false;

    uint64_t meta = *reinterpret_cast<const uint64_t*>(data.data() + headerSize);
    static const int kFreqs[16] = {
        4000, 8000, 11000, 11025, 16000, 22050, 24000, 32000,
        44100, 48000, 44100, 44100, 44100, 44100, 44100, 44100
    };
    int freqIdx = static_cast<int>((meta >> 1) & 0xF);
    int chanIdx = static_cast<int>((meta >> 5) & 0x3);
    outSampleRate = kFreqs[freqIdx];
    outChannels = (chanIdx == 1) ? 2 : 1;
    uint32_t totalSamples = static_cast<uint32_t>(meta >> 34);

    // Parse extra sample header chunks (e.g. type 4 = exact frequency in Hz)
    bool hasNextChunk = (meta & 1) != 0;
    size_t chunkPos = headerSize + 8;
    while (hasNextChunk && chunkPos + 4 <= headerSize + shSize) {
        uint32_t chunkHdr = *reinterpret_cast<const uint32_t*>(data.data() + chunkPos);
        chunkPos += 4;
        hasNextChunk = (chunkHdr & 1) != 0;
        uint32_t chunkSize = (chunkHdr >> 1) & 0xFFFFFF;
        uint32_t chunkType = (chunkHdr >> 25) & 0x7F;
        // Note: in FSB5, bit 0 = has_next, bits 1..24 = size, bits 25..31 = type (or bits 24..30)
        // type 4 is shifted: (chunkHdr >> 24) & 0x7F == 4
        uint32_t cType = (chunkHdr >> 24) & 0x7F;
        if (cType == 4 && chunkSize >= 4 && chunkPos + 4 <= headerSize + shSize) {
            outSampleRate = static_cast<int>(*reinterpret_cast<const uint32_t*>(data.data() + chunkPos));
        }
        chunkPos += chunkSize;
    }

    size_t dataOffset = headerSize + shSize + nameSize;
    if (dataOffset + dataSize > data.size()) dataSize = static_cast<uint32_t>(data.size() - dataOffset);

    static const int16_t kCoefs[8][2] = {
        { 0, 0 }, { 240, 0 }, { 460, -208 }, { 392, -220 },
        { 0, 0 }, { 240, 0 }, { 460, -208 }, { 392, -220 }
    };

    outPcm.clear();
    outPcm.reserve(totalSamples * outChannels);

    const uint8_t* src = data.data() + dataOffset;
    size_t remaining = dataSize;
    while (remaining >= 140 && outPcm.size() < totalSamples * outChannels) {
        uint32_t coefs = *reinterpret_cast<const uint32_t*>(src);
        uint32_t shifts = *reinterpret_cast<const uint32_t*>(src + 4);
        int32_t hist1 = *reinterpret_cast<const int16_t*>(src + 8);
        int32_t hist2 = *reinterpret_cast<const int16_t*>(src + 10);

        for (int g = 0; g < 8; ++g) {
            int cIdx = (coefs >> (g * 4)) & 0x7;
            int shift = 22 - ((shifts >> (g * 4)) & 0xF);
            int16_t c1 = kCoefs[cIdx][0];
            int16_t c2 = kCoefs[cIdx][1];

            for (int i = 0; i < 32; ++i) {
                if (outPcm.size() >= totalSamples * outChannels) break;
                uint8_t byteVal = src[12 + g * 16 + (i >> 1)];
                int32_t nibble = (i & 1) ? (byteVal >> 4) : (byteVal & 0xF);
                if (nibble >= 8) nibble -= 16;

                int32_t sample = (nibble << shift) + ((hist1 * c1 + hist2 * c2) >> 8);
                if (sample > 32767) sample = 32767;
                if (sample < -32768) sample = -32768;
                hist2 = hist1;
                hist1 = sample;
                outPcm.push_back(static_cast<int16_t>(sample));
            }
        }
        src += 140;
        remaining -= 140;
    }

    return !outPcm.empty();
}

} // namespace FsbDecoder

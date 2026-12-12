#pragma once

#include <cstdint>
#include <string>

namespace sazar {

struct WavHeaderInfo {
    bool isValidRiffWave = false;
    uint16_t audioFormat = 0;        // 1 = PCM, 3 = IEEE Float
    uint16_t numChannels = 0;
    uint32_t sampleRate = 0;
    uint32_t byteRate = 0;
    uint16_t blockAlign = 0;
    uint16_t bitsPerSample = 0;
    uint32_t dataChunkBytes = 0;
    bool hasSampleLoop = false;
    uint32_t loopStartSample = 0;
    uint32_t loopEndSample = 0;
    std::string statusMessage;
};

class WavReader {
public:
    // Reads WAV RIFF chunks safely without loading full audio sample buffers into RAM.
    static WavHeaderInfo readHeader(const std::string& filePath);
};

} // namespace sazar

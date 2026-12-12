#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace sazar {

struct LoadedSample {
    bool loaded = false;
    uint32_t sampleRate = 0;
    uint16_t numChannels = 0;
    bool hasLoop = false;
    uint32_t loopStart = 0;
    uint32_t loopEnd = 0;
    // Interleaved float samples in [-1.0, 1.0].
    std::vector<float> samples;
    std::string statusMessage;
};

struct PlaybackVoice {
    bool active = false;
    double position = 0.0;      // Frame index (can be fractional)
    double pitchRatio = 1.0;    // 1.0 = original pitch, 2.0 = one octave up
    float gain = 1.0f;
};

class SampleEngine {
public:
    static LoadedSample loadWavFromFile(const std::string& filePath);

    // Renders stereo (L/R) float frames into outputStereo interleaved [L0, R0, L1, R1, ...].
    static void renderVoiceStereo(const LoadedSample& sample,
                                  PlaybackVoice& voice,
                                  size_t numFrames,
                                  std::vector<float>& outputStereo);
};

} // namespace sazar

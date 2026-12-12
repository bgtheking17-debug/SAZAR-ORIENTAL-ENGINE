#pragma once

#include <cstddef>
#include <vector>

namespace sazar {

struct EffectsParams {
    float gain = 1.0f;          // Linear gain (>= 0.0f)
    float pan = 0.0f;           // -1.0f (left) .. 0.0f (center) .. +1.0f (right)
    float stereoWidth = 1.0f;   // 0.0f (mono) .. 1.0f (normal) .. >1.0f (wider)
    float delayMix = 0.0f;      // 0.0f (dry) .. 1.0f (wet)
    float delayFeedback = 0.25f;
    size_t delaySamples = 4410;
};

struct DelayLineState {
    std::vector<float> bufferL;
    std::vector<float> bufferR;
    size_t writePos = 0;
};

class EffectsEngine {
public:
    static void resetDelay(DelayLineState& state, size_t maxDelaySamples = 88200);

    // Modifies interleaved stereo frames [L0, R0, L1, R1, ...] in-place.
    static void processStereoInPlace(std::vector<float>& stereoFrames,
                                     size_t numFrames,
                                     const EffectsParams& params,
                                     DelayLineState& delayState);
};

} // namespace sazar

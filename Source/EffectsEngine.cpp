#include "EffectsEngine.h"

#include <algorithm>
#include <cmath>

namespace sazar {

void EffectsEngine::resetDelay(DelayLineState& state, size_t maxDelaySamples) {
    const size_t safeCap = std::max<size_t>(1, maxDelaySamples);
    state.bufferL.assign(safeCap, 0.0f);
    state.bufferR.assign(safeCap, 0.0f);
    state.writePos = 0;
}

void EffectsEngine::processStereoInPlace(std::vector<float>& stereoFrames,
                                         size_t numFrames,
                                         const EffectsParams& params,
                                         DelayLineState& delayState) {
    if (numFrames == 0 || stereoFrames.size() < numFrames * 2U) {
        return;
    }

    if (delayState.bufferL.empty() || delayState.bufferR.size() != delayState.bufferL.size()) {
        resetDelay(delayState, 88200);
    }

    const size_t cap = delayState.bufferL.size();
    const float clampedPan = std::clamp(params.pan, -1.0f, 1.0f);
    const float panAngle = (clampedPan + 1.0f) * 0.25f * 3.14159265358979323846f;
    const float panGainL = std::cos(panAngle);
    const float panGainR = std::sin(panAngle);

    const float width = std::max(0.0f, params.stereoWidth);
    const float gain = std::max(0.0f, params.gain);
    const float mix = std::clamp(params.delayMix, 0.0f, 1.0f);
    const float fb = std::clamp(params.delayFeedback, 0.0f, 0.9f);

    const size_t delayLen = std::clamp<size_t>(params.delaySamples, 1, cap - 1);

    for (size_t i = 0; i < numFrames; ++i) {
        float l = stereoFrames[i * 2U] * gain;
        float r = stereoFrames[i * 2U + 1U] * gain;

        // Mid/Side width adjustment
        const float mid = 0.5f * (l + r);
        const float side = 0.5f * (l - r) * width;
        l = mid + side;
        r = mid - side;

        // Equal-power pan
        l *= panGainL;
        r *= panGainR;

        // Delay tap read
        const size_t readPos = (delayState.writePos + cap - delayLen) % cap;
        const float dL = delayState.bufferL[readPos];
        const float dR = delayState.bufferR[readPos];

        delayState.bufferL[delayState.writePos] = l + dL * fb;
        delayState.bufferR[delayState.writePos] = r + dR * fb;
        delayState.writePos = (delayState.writePos + 1U) % cap;

        stereoFrames[i * 2U] = l * (1.0f - mix) + dL * mix;
        stereoFrames[i * 2U + 1U] = r * (1.0f - mix) + dR * mix;
    }
}

} // namespace sazar

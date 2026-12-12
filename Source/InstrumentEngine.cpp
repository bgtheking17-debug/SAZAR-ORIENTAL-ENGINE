#include "InstrumentEngine.h"

#include <algorithm>
#include <cmath>

namespace sazar {

namespace {

bool envAttackImmediate(double sampleRate) {
    return sampleRate <= 0.0;
}

} // namespace

double InstrumentEngine::midiNoteToPitchRatio(int midiNote,
                                              int rootNote,
                                              double pitchBendSemitones) {
    const double semitoneDiff =
        static_cast<double>(midiNote - rootNote) + pitchBendSemitones;
    return std::pow(2.0, semitoneDiff / 12.0);
}

void InstrumentEngine::noteOn(std::vector<PolyVoice>& voices,
                              const InstrumentZone& zone,
                              int midiNote,
                              uint8_t velocity,
                              double sampleRate,
                              double pitchBendSemitones,
                              uint64_t noteAgeCounter) {
    if (voices.empty() || zone.sample == nullptr || !zone.sample->loaded || velocity == 0) {
        return;
    }

    size_t targetIdx = voices.size();

    // 1. Prefer an inactive voice slot.
    for (size_t i = 0; i < voices.size(); ++i) {
        if (!voices[i].active) {
            targetIdx = i;
            break;
        }
    }

    // 2. Otherwise steal the oldest voice.
    if (targetIdx == voices.size()) {
        targetIdx = 0;
        uint64_t oldestAge = voices[0].age;
        for (size_t i = 1; i < voices.size(); ++i) {
            if (voices[i].age < oldestAge) {
                oldestAge = voices[i].age;
                targetIdx = i;
            }
        }
    }

    const double srcRate =
        (zone.sample->sampleRate > 0) ? static_cast<double>(zone.sample->sampleRate) : 44100.0;
    const double hostRate = (sampleRate > 0.0) ? sampleRate : srcRate;
    const double rateCompensation = srcRate / hostRate;
    const double noteRatio = midiNoteToPitchRatio(midiNote, zone.rootMidiNote, pitchBendSemitones);

    PolyVoice& v = voices[targetIdx];
    v.active = true;
    v.releasing = false;
    v.midiNote = midiNote;
    v.velocity = velocity;
    v.age = noteAgeCounter;
    v.envLevel = envAttackImmediate(sampleRate) ? 1.0f : 0.001f;
    v.playback.active = true;
    v.playback.position = 0.0;
    v.playback.pitchRatio = noteRatio * rateCompensation;
    v.playback.gain = static_cast<float>(velocity) / 127.0f;
}

void InstrumentEngine::noteOff(std::vector<PolyVoice>& voices, int midiNote) {
    for (auto& v : voices) {
        if (v.active && !v.releasing && v.midiNote == midiNote) {
            v.releasing = true;
        }
    }
}

void InstrumentEngine::allNotesOff(std::vector<PolyVoice>& voices) {
    for (auto& v : voices) {
        v.active = false;
        v.releasing = false;
        v.midiNote = -1;
        v.envLevel = 0.0f;
        v.playback.active = false;
    }
}

void InstrumentEngine::renderBlock(std::vector<PolyVoice>& voices,
                                   const InstrumentZone& zone,
                                   const AdsrEnvelope& env,
                                   double sampleRate,
                                   size_t numFrames,
                                   std::vector<float>& outputStereo) {
    outputStereo.assign(numFrames * 2U, 0.0f);
    if (zone.sample == nullptr || !zone.sample->loaded || numFrames == 0) {
        return;
    }

    const double sr = (sampleRate > 0.0) ? sampleRate : 44100.0;
    const float attackStep =
        (env.attackSec > 1e-5f) ? static_cast<float>(1.0 / (static_cast<double>(env.attackSec) * sr)) : 1.0f;
    const float releaseStep =
        (env.releaseSec > 1e-5f) ? static_cast<float>(1.0 / (static_cast<double>(env.releaseSec) * sr)) : 1.0f;

    std::vector<float> voiceBuf;
    for (auto& v : voices) {
        if (!v.active || !v.playback.active) {
            v.active = false;
            v.playback.active = false;
            continue;
        }

        SampleEngine::renderVoiceStereo(*zone.sample, v.playback, numFrames, voiceBuf);
        if (voiceBuf.size() < numFrames * 2U) {
            continue;
        }

        for (size_t i = 0; i < numFrames; ++i) {
            if (v.releasing) {
                v.envLevel -= releaseStep;
                if (v.envLevel <= 0.0f) {
                    v.envLevel = 0.0f;
                    v.active = false;
                    v.playback.active = false;
                    break;
                }
            } else {
                v.envLevel = std::min(1.0f, v.envLevel + attackStep);
            }

            const float scaledEnv = v.envLevel * env.sustainLevel;
            outputStereo[i * 2U] += voiceBuf[i * 2U] * scaledEnv;
            outputStereo[i * 2U + 1U] += voiceBuf[i * 2U + 1U] * scaledEnv;
        }
    }
}

} // namespace sazar

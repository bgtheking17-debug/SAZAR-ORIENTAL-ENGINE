#pragma once

#include "SampleEngine.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace sazar {

struct AdsrEnvelope {
    float attackSec = 0.005f;
    float decaySec = 0.05f;
    float sustainLevel = 1.0f;
    float releaseSec = 0.05f;
};

struct InstrumentZone {
    int rootMidiNote = 60; // Middle C
    int minMidiNote = 0;
    int maxMidiNote = 127;
    const LoadedSample* sample = nullptr;
};

struct PolyVoice {
    bool active = false;
    bool releasing = false;
    int midiNote = -1;
    uint8_t velocity = 0;
    uint64_t age = 0;
    float envLevel = 0.0f;
    PlaybackVoice playback;
};

class InstrumentEngine {
public:
    static double midiNoteToPitchRatio(int midiNote, int rootNote, double pitchBendSemitones = 0.0);

    static void noteOn(std::vector<PolyVoice>& voices,
                       const InstrumentZone& zone,
                       int midiNote,
                       uint8_t velocity,
                       double sampleRate,
                       double pitchBendSemitones = 0.0,
                       uint64_t noteAgeCounter = 0);

    static void noteOff(std::vector<PolyVoice>& voices, int midiNote);

    static void allNotesOff(std::vector<PolyVoice>& voices);

    // Renders polyphonic stereo output into outputStereo (size numFrames * 2).
    static void renderBlock(std::vector<PolyVoice>& voices,
                            const InstrumentZone& zone,
                            const AdsrEnvelope& env,
                            double sampleRate,
                            size_t numFrames,
                            std::vector<float>& outputStereo);
};

} // namespace sazar

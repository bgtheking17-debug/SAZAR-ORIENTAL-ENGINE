#pragma once

#include <array>
#include <cstdint>

namespace sazar {

struct ScaleTuning12 {
    // Offset in cents per pitch class: 0 = C, 1 = C#, ..., 11 = B.
    // Example: -50.0f or +50.0f for quarter-tone offsets.
    std::array<float, 12> centsPerNote{};
};

class MicrotuningEngine {
public:
    static void resetToEqualTemperament(ScaleTuning12& tuning);

    static void setNoteClassCents(ScaleTuning12& tuning, int pitchClass0To11, float cents);

    // Converts a MIDI note and optional microtonal scale into a semitone offset.
    static double getSemitoneOffset(int midiNote,
                                    int rootMidiNote,
                                    const ScaleTuning12* tuning = nullptr,
                                    double pitchBendSemitones = 0.0);

    static double semitonesToPitchRatio(double semitones);
};

} // namespace sazar

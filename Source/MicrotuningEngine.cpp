#include "MicrotuningEngine.h"

#include <algorithm>
#include <cmath>

namespace sazar {

void MicrotuningEngine::resetToEqualTemperament(ScaleTuning12& tuning) {
    tuning.centsPerNote.fill(0.0f);
}

void MicrotuningEngine::setNoteClassCents(ScaleTuning12& tuning,
                                          int pitchClass0To11,
                                          float cents) {
    if (pitchClass0To11 < 0 || pitchClass0To11 >= 12) {
        return;
    }
    tuning.centsPerNote[static_cast<size_t>(pitchClass0To11)] = cents;
}

double MicrotuningEngine::getSemitoneOffset(int midiNote,
                                          int rootMidiNote,
                                          const ScaleTuning12* tuning,
                                          double pitchBendSemitones) {
    double offset = static_cast<double>(midiNote - rootMidiNote) + pitchBendSemitones;

    if (tuning != nullptr) {
        const int noteMod = ((midiNote % 12) + 12) % 12;
        const int rootMod = ((rootMidiNote % 12) + 12) % 12;
        const double noteCents = static_cast<double>(tuning->centsPerNote[static_cast<size_t>(noteMod)]);
        const double rootCents = static_cast<double>(tuning->centsPerNote[static_cast<size_t>(rootMod)]);
        offset += (noteCents - rootCents) / 100.0;
    }

    return offset;
}

double MicrotuningEngine::semitonesToPitchRatio(double semitones) {
    return std::pow(2.0, semitones / 12.0);
}

} // namespace sazar

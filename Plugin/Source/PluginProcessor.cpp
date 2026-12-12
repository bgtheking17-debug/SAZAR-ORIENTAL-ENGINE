#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace {
void applyScalePresetCents(SazarAudioProcessor::OrientalScaleId id,
                           sazar::ScaleTuning12& tuning) {
    sazar::MicrotuningEngine::resetToEqualTemperament(tuning);

    switch (id) {
        case SazarAudioProcessor::OrientalScaleId::Equal12:
            break;
        case SazarAudioProcessor::OrientalScaleId::Hijaz:
            sazar::MicrotuningEngine::setNoteClassCents(tuning, 4, -50.0f);
            sazar::MicrotuningEngine::setNoteClassCents(tuning, 9, -50.0f);
            break;
        case SazarAudioProcessor::OrientalScaleId::Nahawand:
            sazar::MicrotuningEngine::setNoteClassCents(tuning, 4, -25.0f);
            sazar::MicrotuningEngine::setNoteClassCents(tuning, 11, -25.0f);
            break;
        case SazarAudioProcessor::OrientalScaleId::Bayati:
            sazar::MicrotuningEngine::setNoteClassCents(tuning, 2, -50.0f);
            sazar::MicrotuningEngine::setNoteClassCents(tuning, 9, -50.0f);
            break;
        case SazarAudioProcessor::OrientalScaleId::Kurd:
            sazar::MicrotuningEngine::setNoteClassCents(tuning, 1, -30.0f);
            sazar::MicrotuningEngine::setNoteClassCents(tuning, 4, -30.0f);
            break;
        case SazarAudioProcessor::OrientalScaleId::Rast:
            sazar::MicrotuningEngine::setNoteClassCents(tuning, 4, -50.0f);
            sazar::MicrotuningEngine::setNoteClassCents(tuning, 11, -50.0f);
            break;
    }
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout SazarAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "gain", 1 },
        "Gain",
        juce::NormalisableRange<float>(0.0f, 2.0f, 0.01f),
        1.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "pan", 1 },
        "Pan",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f),
        0.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "delayMix", 1 },
        "Delay Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
        0.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "quarterToneE", 1 },
        "E Quarter-Tone (cents)",
        juce::NormalisableRange<float>(-50.0f, 50.0f, 1.0f),
        0.0f));

    return { params.begin(), params.end() };
}

SazarAudioProcessor::SazarAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "SAZAR_STATE", createParameterLayout()) {
    gainParam = apvts.getRawParameterValue("gain");
    panParam = apvts.getRawParameterValue("pan");
    delayMixParam = apvts.getRawParameterValue("delayMix");
    quarterToneEParam = apvts.getRawParameterValue("quarterToneE");

    for (auto& n : activeNoteCounts) {
        n.store(0);
    }
    heldLeftNotes.fill(false);
    lastAccompChordNotes.fill(-1);

    voices.resize(24);
    sazar::MicrotuningEngine::resetToEqualTemperament(scaleTuning);
    activeZone.rootMidiNote = 60;
    activeZone.sample = &currentSample;
}

void SazarAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    currentSampleRate = (sampleRate > 0.0) ? sampleRate : 44100.0;
    const size_t blockFrames = static_cast<size_t>(std::max(1, samplesPerBlock));
    renderBufferStereo.assign(blockFrames * 2U, 0.0f);
    sazar::EffectsEngine::resetDelay(delayState, static_cast<size_t>(currentSampleRate * 2.0));
    sazar::InstrumentEngine::allNotesOff(voices);
    for (auto& n : activeNoteCounts) {
        n.store(0);
    }
    heldLeftNotes.fill(false);
    activeChordRoot = -1;
    activeChordSize = 0;
    lastAccompBassNote = -1;
    lastAccompChordNotes.fill(-1);
    accompStepPhaseSamples = 0.0;
    accompBeatStep = 0;
}

void SazarAudioProcessor::releaseResources() {
    sazar::InstrumentEngine::allNotesOff(voices);
    for (auto& n : activeNoteCounts) {
        n.store(0);
    }
    heldLeftNotes.fill(false);
}

bool SazarAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono() &&
        layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) {
        return false;
    }
    return true;
}

void SazarAudioProcessor::triggerVoiceWithPitch(int midiNote, int velocity, double extraSemitones) {
    if (midiNote < 0 || midiNote >= 128) {
        return;
    }
    ++noteAgeCounter;
    activeNoteCounts[static_cast<size_t>(midiNote)].fetch_add(1);
    const uint8_t vel = static_cast<uint8_t>(std::clamp<int>(velocity, 1, 127));
    const double semitoneOffset =
        sazar::MicrotuningEngine::getSemitoneOffset(midiNote, activeZone.rootMidiNote, &scaleTuning, 0.0) +
        extraSemitones;
    const double pitchRatio = sazar::MicrotuningEngine::semitonesToPitchRatio(semitoneOffset);

    sazar::InstrumentEngine::noteOn(
        voices, activeZone, midiNote, vel, currentSampleRate, 0.0, noteAgeCounter);

    for (auto& v : voices) {
        if (v.active && v.midiNote == midiNote && v.age == noteAgeCounter) {
            const double srcRate = (currentSample.sampleRate > 0)
                ? static_cast<double>(currentSample.sampleRate)
                : currentSampleRate;
            v.playback.pitchRatio = pitchRatio * (srcRate / currentSampleRate);
            break;
        }
    }
}

void SazarAudioProcessor::releaseVoiceByNote(int midiNote) {
    if (midiNote < 0 || midiNote >= 128) {
        return;
    }
    auto& cnt = activeNoteCounts[static_cast<size_t>(midiNote)];
    if (cnt.load() > 0) {
        cnt.fetch_sub(1);
    }
    sazar::InstrumentEngine::noteOff(voices, midiNote);
}

void SazarAudioProcessor::updateAccompanimentFromHeldNotes() {
    int lowestNote = -1;
    std::array<int, 4> notes {};
    int count = 0;

    for (int n = 0; n < 60; ++n) {
        if (heldLeftNotes[static_cast<size_t>(n)]) {
            if (lowestNote < 0) {
                lowestNote = n;
            }
            if (count < 4) {
                notes[static_cast<size_t>(count++)] = n;
            }
        }
    }

    if (lowestNote < 0 || count < 2) {
        activeChordRoot = -1;
        activeChordSize = 0;
        if (lastAccompBassNote >= 0) {
            releaseVoiceByNote(lastAccompBassNote);
            lastAccompBassNote = -1;
        }
        for (int& cn : lastAccompChordNotes) {
            if (cn >= 0) {
                releaseVoiceByNote(cn);
                cn = -1;
            }
        }
        return;
    }

    activeChordRoot = lowestNote;
    activeChordSize = count;
    const int d1 = (notes[1] - notes[0] + 120) % 12;
    if (count >= 3) {
        const int d2 = (notes[2] - notes[0] + 120) % 12;
        if (d1 == 3 && d2 == 7) {
            activeChordIntervals = { 0, 3, 7, 12 };
        } else if (d1 == 3 && d2 == 6) {
            activeChordIntervals = { 0, 3, 6, 12 };
        } else {
            activeChordIntervals = { 0, 4, 7, 12 };
        }
    } else {
        activeChordIntervals = { 0, (d1 == 3 ? 3 : 4), 7, 12 };
    }
}

void SazarAudioProcessor::stepAccompaniment(size_t numFrames) {
    if (!autoAccompEnabled.load() || activeChordRoot < 0 || activeChordSize < 2) {
        return;
    }

    constexpr double kStepsPerSecond = (110.0 / 60.0) * 2.0;
    const double samplesPerStep = std::max(1.0, currentSampleRate / kStepsPerSecond);

    accompStepPhaseSamples += static_cast<double>(numFrames);
    while (accompStepPhaseSamples >= samplesPerStep) {
        accompStepPhaseSamples -= samplesPerStep;

        if (lastAccompBassNote >= 0) {
            releaseVoiceByNote(lastAccompBassNote);
            lastAccompBassNote = -1;
        }
        for (int& cn : lastAccompChordNotes) {
            if (cn >= 0) {
                releaseVoiceByNote(cn);
                cn = -1;
            }
        }

        const int rootPc = ((activeChordRoot % 12) + 12) % 12;
        const int bassNote = std::clamp(36 + rootPc, 24, 59);
        const int bassOctaveShift = (accompBeatStep % 4 == 2) ? 7 : 0;
        const int playedBass = std::clamp(bassNote + bassOctaveShift, 24, 59);

        triggerVoiceWithPitch(playedBass, 96, 0.0);
        lastAccompBassNote = playedBass;

        if (accompBeatStep % 2 == 1 || accompBeatStep % 8 == 0) {
            const int baseChordNote = std::clamp(60 + rootPc, 48, 84);
            for (int k = 0; k < 3; ++k) {
                const int noteToPlay = std::clamp(baseChordNote + activeChordIntervals[static_cast<size_t>(k)], 36, 96);
                triggerVoiceWithPitch(noteToPlay, 76, 0.0);
                lastAccompChordNotes[static_cast<size_t>(k)] = noteToPlay;
            }
        }

        accompBeatStep = (accompBeatStep + 1) % 8;
    }
}

void SazarAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                        juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    for (int ch = 0; ch < numChannels; ++ch) {
        buffer.clear(ch, 0, numSamples);
    }

    if (numSamples <= 0) {
        return;
    }

    fxParams.gain = (gainParam != nullptr) ? gainParam->load() : fxParams.gain;
    fxParams.pan = (panParam != nullptr) ? panParam->load() : fxParams.pan;
    fxParams.delayMix = (delayMixParam != nullptr) ? delayMixParam->load() : fxParams.delayMix;

    const float eCents = (quarterToneEParam != nullptr) ? quarterToneEParam->load() : 0.0f;
    if (currentScaleId == OrientalScaleId::Equal12) {
        sazar::MicrotuningEngine::setNoteClassCents(scaleTuning, 4, eCents);
    }

    for (const auto metadata : midiMessages) {
        const auto msg = metadata.getMessage();
        if (msg.isNoteOn()) {
            const int note = msg.getNoteNumber();
            const int vel = std::clamp<int>(msg.getVelocity(), 1, 127);
            if (autoAccompEnabled.load() && note < 60 && note >= 0) {
                heldLeftNotes[static_cast<size_t>(note)] = true;
                updateAccompanimentFromHeldNotes();
            } else {
                triggerVoiceWithPitch(note, vel, 0.0);
            }
        } else if (msg.isNoteOff()) {
            const int note = msg.getNoteNumber();
            if (autoAccompEnabled.load() && note < 60 && note >= 0) {
                heldLeftNotes[static_cast<size_t>(note)] = false;
                updateAccompanimentFromHeldNotes();
            } else {
                releaseVoiceByNote(note);
            }
        } else if (msg.isAllNotesOff() || msg.isAllSoundOff()) {
            sazar::InstrumentEngine::allNotesOff(voices);
            for (auto& n : activeNoteCounts) {
                n.store(0);
            }
            heldLeftNotes.fill(false);
            activeChordRoot = -1;
            activeChordSize = 0;
            lastAccompBassNote = -1;
            lastAccompChordNotes.fill(-1);
        }
    }

    const size_t frames = static_cast<size_t>(numSamples);
    stepAccompaniment(frames);

    sazar::InstrumentEngine::renderBlock(
        voices, activeZone, envelope, currentSampleRate, frames, renderBufferStereo);
    sazar::EffectsEngine::processStereoInPlace(
        renderBufferStereo, frames, fxParams, delayState);

    if (numChannels == 1) {
        auto* outL = buffer.getWritePointer(0);
        for (int i = 0; i < numSamples; ++i) {
            const size_t idx = static_cast<size_t>(i);
            outL[i] = 0.5f * (renderBufferStereo[idx * 2U] + renderBufferStereo[idx * 2U + 1U]);
        }
    } else if (numChannels >= 2) {
        auto* outL = buffer.getWritePointer(0);
        auto* outR = buffer.getWritePointer(1);
        for (int i = 0; i < numSamples; ++i) {
            const size_t idx = static_cast<size_t>(i);
            outL[i] = renderBufferStereo[idx * 2U];
            outR[i] = renderBufferStereo[idx * 2U + 1U];
        }
    }
}

juce::AudioProcessorEditor* SazarAudioProcessor::createEditor() {
    return new SazarAudioProcessorEditor(*this);
}

bool SazarAudioProcessor::hasEditor() const {
    return true;
}

const juce::String SazarAudioProcessor::getName() const {
    return "SAZAR";
}

bool SazarAudioProcessor::acceptsMidi() const {
    return true;
}

bool SazarAudioProcessor::producesMidi() const {
    return false;
}

bool SazarAudioProcessor::isMidiEffect() const {
    return false;
}

double SazarAudioProcessor::getTailLengthSeconds() const {
    return static_cast<double>(envelope.releaseSec) + 0.5;
}

int SazarAudioProcessor::getNumPrograms() {
    return 1;
}

int SazarAudioProcessor::getCurrentProgram() {
    return 0;
}

void SazarAudioProcessor::setCurrentProgram(int) {}

const juce::String SazarAudioProcessor::getProgramName(int) {
    return "Default";
}

void SazarAudioProcessor::changeProgramName(int, const juce::String&) {}

void SazarAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty("scaleId", static_cast<int>(currentScaleId), nullptr);
    state.setProperty("autoAccomp", autoAccompEnabled.load(), nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void SazarAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (data == nullptr || sizeInBytes <= 0) {
        return;
    }
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType())) {
        auto vt = juce::ValueTree::fromXml(*xmlState);
        apvts.replaceState(vt);
        const int savedScale = vt.getProperty("scaleId", 0);
        if (savedScale >= 0 && savedScale <= 5) {
            applyOrientalScale(static_cast<OrientalScaleId>(savedScale));
        }
        autoAccompEnabled.store(static_cast<bool>(vt.getProperty("autoAccomp", false)));
    }
}

bool SazarAudioProcessor::loadSampleFile(const juce::File& file) {
    if (!file.existsAsFile()) {
        return false;
    }
    auto loaded = sazar::SampleEngine::loadWavFromFile(file.getFullPathName().toStdString());
    if (!loaded.loaded) {
        return false;
    }
    sazar::InstrumentEngine::allNotesOff(voices);
    currentSample = std::move(loaded);
    activeZone.sample = &currentSample;
    return true;
}

void SazarAudioProcessor::setQuarterToneOffset(int pitchClass0To11, float cents) {
    sazar::MicrotuningEngine::setNoteClassCents(scaleTuning, pitchClass0To11, cents);
    if (pitchClass0To11 == 4) {
        if (auto* param = apvts.getParameter("quarterToneE")) {
            param->setValueNotifyingHost(param->convertTo0to1(cents));
        }
    }
}

void SazarAudioProcessor::resetAllQuarterTones() {
    currentScaleId = OrientalScaleId::Equal12;
    sazar::MicrotuningEngine::resetToEqualTemperament(scaleTuning);
    if (auto* param = apvts.getParameter("quarterToneE")) {
        param->setValueNotifyingHost(param->convertTo0to1(0.0f));
    }
}

void SazarAudioProcessor::applyOrientalScale(OrientalScaleId scaleId) {
    currentScaleId = scaleId;
    applyScalePresetCents(scaleId, scaleTuning);
    if (auto* param = apvts.getParameter("quarterToneE")) {
        param->setValueNotifyingHost(param->convertTo0to1(scaleTuning.centsPerNote[4]));
    }
}

void SazarAudioProcessor::panicAllNotesOff() {
    sazar::InstrumentEngine::allNotesOff(voices);
    for (auto& n : activeNoteCounts) {
        n.store(0);
    }
    heldLeftNotes.fill(false);
    activeChordRoot = -1;
    activeChordSize = 0;
    lastAccompBassNote = -1;
    lastAccompChordNotes.fill(-1);
}

void SazarAudioProcessor::setGain(float newGain) {
    const float clamped = std::max(0.0f, newGain);
    fxParams.gain = clamped;
    if (auto* param = apvts.getParameter("gain")) {
        param->setValueNotifyingHost(param->convertTo0to1(clamped));
    }
}

void SazarAudioProcessor::setPan(float newPan) {
    const float clamped = std::clamp(newPan, -1.0f, 1.0f);
    fxParams.pan = clamped;
    if (auto* param = apvts.getParameter("pan")) {
        param->setValueNotifyingHost(param->convertTo0to1(clamped));
    }
}

void SazarAudioProcessor::setDelayMix(float newMix) {
    const float clamped = std::clamp(newMix, 0.0f, 1.0f);
    fxParams.delayMix = clamped;
    if (auto* param = apvts.getParameter("delayMix")) {
        param->setValueNotifyingHost(param->convertTo0to1(clamped));
    }
}

void SazarAudioProcessor::triggerUiNoteOn(int midiNote, int velocity) {
    if (midiNote < 0 || midiNote >= 128) {
        return;
    }
    if (autoAccompEnabled.load() && midiNote < 60) {
        heldLeftNotes[static_cast<size_t>(midiNote)] = true;
        updateAccompanimentFromHeldNotes();
    } else {
        triggerVoiceWithPitch(midiNote, velocity, 0.0);
    }
}

void SazarAudioProcessor::triggerUiNoteOff(int midiNote) {
    if (midiNote < 0 || midiNote >= 128) {
        return;
    }
    if (autoAccompEnabled.load() && midiNote < 60) {
        heldLeftNotes[static_cast<size_t>(midiNote)] = false;
        updateAccompanimentFromHeldNotes();
    } else {
        releaseVoiceByNote(midiNote);
    }
}

bool SazarAudioProcessor::isNoteLit(int midiNote) const noexcept {
    if (midiNote < 0 || midiNote >= 128) {
        return false;
    }
    return activeNoteCounts[static_cast<size_t>(midiNote)].load() > 0;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new SazarAudioProcessor();
}

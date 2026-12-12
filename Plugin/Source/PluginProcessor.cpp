#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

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

    voices.resize(16);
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
}

void SazarAudioProcessor::releaseResources() {
    sazar::InstrumentEngine::allNotesOff(voices);
    for (auto& n : activeNoteCounts) {
        n.store(0);
    }
}

bool SazarAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono() &&
        layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) {
        return false;
    }
    return true;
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
    sazar::MicrotuningEngine::setNoteClassCents(scaleTuning, 4, eCents);

    for (const auto metadata : midiMessages) {
        const auto msg = metadata.getMessage();
        if (msg.isNoteOn()) {
            ++noteAgeCounter;
            const int note = msg.getNoteNumber();
            const uint8_t vel = static_cast<uint8_t>(std::clamp<int>(msg.getVelocity(), 0, 127));
            if (note >= 0 && note < 128) {
                activeNoteCounts[static_cast<size_t>(note)].fetch_add(1);
            }
            const double semitoneOffset =
                sazar::MicrotuningEngine::getSemitoneOffset(note, activeZone.rootMidiNote, &scaleTuning, 0.0);
            const double pitchRatio = sazar::MicrotuningEngine::semitonesToPitchRatio(semitoneOffset);

            sazar::InstrumentEngine::noteOn(
                voices, activeZone, note, vel, currentSampleRate, 0.0, noteAgeCounter);

            for (auto& v : voices) {
                if (v.active && v.midiNote == note && v.age == noteAgeCounter) {
                    const double srcRate = (currentSample.sampleRate > 0)
                        ? static_cast<double>(currentSample.sampleRate)
                        : currentSampleRate;
                    v.playback.pitchRatio = pitchRatio * (srcRate / currentSampleRate);
                    break;
                }
            }
        } else if (msg.isNoteOff()) {
            const int note = msg.getNoteNumber();
            if (note >= 0 && note < 128) {
                auto& cnt = activeNoteCounts[static_cast<size_t>(note)];
                if (cnt.load() > 0) {
                    cnt.fetch_sub(1);
                }
            }
            sazar::InstrumentEngine::noteOff(voices, note);
        } else if (msg.isAllNotesOff() || msg.isAllSoundOff()) {
            sazar::InstrumentEngine::allNotesOff(voices);
            for (auto& n : activeNoteCounts) {
                n.store(0);
            }
        }
    }

    const size_t frames = static_cast<size_t>(numSamples);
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
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void SazarAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (data == nullptr || sizeInBytes <= 0) {
        return;
    }
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType())) {
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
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
    sazar::MicrotuningEngine::resetToEqualTemperament(scaleTuning);
    if (auto* param = apvts.getParameter("quarterToneE")) {
        param->setValueNotifyingHost(param->convertTo0to1(0.0f));
    }
}

void SazarAudioProcessor::panicAllNotesOff() {
    sazar::InstrumentEngine::allNotesOff(voices);
    for (auto& n : activeNoteCounts) {
        n.store(0);
    }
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
    ++noteAgeCounter;
    activeNoteCounts[static_cast<size_t>(midiNote)].fetch_add(1);
    const uint8_t vel = static_cast<uint8_t>(std::clamp<int>(velocity, 1, 127));
    const double semitoneOffset =
        sazar::MicrotuningEngine::getSemitoneOffset(midiNote, activeZone.rootMidiNote, &scaleTuning, 0.0);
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

void SazarAudioProcessor::triggerUiNoteOff(int midiNote) {
    if (midiNote < 0 || midiNote >= 128) {
        return;
    }
    auto& cnt = activeNoteCounts[static_cast<size_t>(midiNote)];
    if (cnt.load() > 0) {
        cnt.fetch_sub(1);
    }
    sazar::InstrumentEngine::noteOff(voices, midiNote);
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

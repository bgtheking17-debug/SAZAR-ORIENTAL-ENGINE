#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

SazarAudioProcessor::SazarAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)) {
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
}

void SazarAudioProcessor::releaseResources() {
    sazar::InstrumentEngine::allNotesOff(voices);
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

    for (const auto metadata : midiMessages) {
        const auto msg = metadata.getMessage();
        if (msg.isNoteOn()) {
            ++noteAgeCounter;
            const int note = msg.getNoteNumber();
            const uint8_t vel = static_cast<uint8_t>(std::clamp(msg.getVelocity(), 0, 127));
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
            sazar::InstrumentEngine::noteOff(voices, msg.getNoteNumber());
        } else if (msg.isAllNotesOff() || msg.isAllSoundOff()) {
            sazar::InstrumentEngine::allNotesOff(voices);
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
    juce::MemoryOutputStream stream(destData, true);
    stream.writeFloat(fxParams.gain);
    stream.writeFloat(fxParams.pan);
    stream.writeFloat(fxParams.delayMix);
    for (int i = 0; i < 12; ++i) {
        stream.writeFloat(scaleTuning.centsPerNote[static_cast<size_t>(i)]);
    }
}

void SazarAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (data == nullptr || sizeInBytes <= 0) {
        return;
    }
    juce::MemoryInputStream stream(data, static_cast<size_t>(sizeInBytes), false);
    if (stream.getNumBytesRemaining() >= sizeof(float) * 3) {
        fxParams.gain = stream.readFloat();
        fxParams.pan = stream.readFloat();
        fxParams.delayMix = stream.readFloat();
    }
    for (int i = 0; i < 12 && stream.getNumBytesRemaining() >= sizeof(float); ++i) {
        scaleTuning.centsPerNote[static_cast<size_t>(i)] = stream.readFloat();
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
}

void SazarAudioProcessor::setGain(float newGain) {
    fxParams.gain = std::max(0.0f, newGain);
}

void SazarAudioProcessor::setPan(float newPan) {
    fxParams.pan = std::clamp(newPan, -1.0f, 1.0f);
}

void SazarAudioProcessor::setDelayMix(float newMix) {
    fxParams.delayMix = std::clamp(newMix, 0.0f, 1.0f);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new SazarAudioProcessor();
}

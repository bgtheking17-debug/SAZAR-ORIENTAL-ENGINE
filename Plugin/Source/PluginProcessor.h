#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "EffectsEngine.h"
#include "InstrumentEngine.h"
#include "LibraryIndexer.h"
#include "MicrotuningEngine.h"
#include "SampleEngine.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

class SazarAudioProcessor : public juce::AudioProcessor {
public:
    SazarAudioProcessor();
    ~SazarAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    bool loadSampleFile(const juce::File& file);
    void setQuarterToneOffset(int pitchClass0To11, float cents);
    void resetAllQuarterTones();
    void panicAllNotesOff();
    void setGain(float newGain);
    void setPan(float newPan);
    void setDelayMix(float newMix);

    void triggerUiNoteOn(int midiNote, int velocity = 100);
    void triggerUiNoteOff(int midiNote);
    bool isNoteLit(int midiNote) const noexcept;

    juce::AudioProcessorValueTreeState& getApvts() noexcept { return apvts; }
    const sazar::LoadedSample& getLoadedSample() const noexcept { return currentSample; }
    const sazar::ScaleTuning12& getScaleTuning() const noexcept { return scaleTuning; }
    const sazar::EffectsParams& getEffectsParams() const noexcept { return fxParams; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float>* gainParam = nullptr;
    std::atomic<float>* panParam = nullptr;
    std::atomic<float>* delayMixParam = nullptr;
    std::atomic<float>* quarterToneEParam = nullptr;

    sazar::LoadedSample currentSample;
    sazar::InstrumentZone activeZone;
    sazar::AdsrEnvelope envelope;
    sazar::ScaleTuning12 scaleTuning;
    sazar::EffectsParams fxParams;
    sazar::DelayLineState delayState;

    std::vector<sazar::PolyVoice> voices;
    std::vector<float> renderBufferStereo;
    std::array<std::atomic<int>, 128> activeNoteCounts {};
    uint64_t noteAgeCounter = 0;
    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SazarAudioProcessor)
};

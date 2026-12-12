#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class SazarAudioProcessorEditor : public juce::AudioProcessorEditor {
public:
    explicit SazarAudioProcessorEditor(SazarAudioProcessor&);
    ~SazarAudioProcessorEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    SazarAudioProcessor& audioProcessor;
    juce::TextButton loadWavButton { "Load WAV" };
    juce::TextButton quarterToneEButton { "E Quarter-Tone (-50c)" };
    juce::Slider gainSlider;
    juce::Slider delaySlider;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SazarAudioProcessorEditor)
};

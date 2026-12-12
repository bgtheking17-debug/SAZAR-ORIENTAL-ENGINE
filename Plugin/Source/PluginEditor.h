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
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    SazarAudioProcessor& audioProcessor;
    juce::TextButton loadWavButton { "Load WAV" };
    juce::TextButton quarterToneEButton { "E Quarter-Tone (-50c)" };
    juce::TextButton resetTuningButton { "Reset Tuning" };
    juce::TextButton panicButton { "Panic" };

    juce::Slider gainSlider;
    juce::Slider panSlider;
    juce::Slider delaySlider;

    std::unique_ptr<SliderAttachment> gainAttachment;
    std::unique_ptr<SliderAttachment> panAttachment;
    std::unique_ptr<SliderAttachment> delayAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SazarAudioProcessorEditor)
};

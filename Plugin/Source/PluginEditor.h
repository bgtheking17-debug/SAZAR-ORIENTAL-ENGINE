#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class SazarAudioProcessorEditor : public juce::AudioProcessorEditor,
                                  private juce::Timer {
public:
    explicit SazarAudioProcessorEditor(SazarAudioProcessor&);
    ~SazarAudioProcessorEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    void timerCallback() override;
    int hitTestKeyboard(juce::Point<float> pos) const;
    void drawOrientalBackdrop(juce::Graphics& g);
    void drawGoldenKeyboard(juce::Graphics& g);

    SazarAudioProcessor& audioProcessor;
    juce::TextButton loadWavButton { "Load WAV" };
    juce::TextButton quarterToneEButton { "E Quarter-Tone (-50c)" };
    juce::TextButton resetTuningButton { "Reset Tuning" };
    juce::TextButton panicButton { "Panic" };
    juce::TextButton accompToggleButton { "AT-3 Accomp: OFF" };
    juce::ComboBox scaleCombo;

    juce::Slider gainSlider;
    juce::Slider panSlider;
    juce::Slider delaySlider;

    std::unique_ptr<SliderAttachment> gainAttachment;
    std::unique_ptr<SliderAttachment> panAttachment;
    std::unique_ptr<SliderAttachment> delayAttachment;

    juce::Rectangle<float> keyboardBounds;
    int pressedUiNote = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SazarAudioProcessorEditor)
};

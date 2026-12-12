#include "PluginEditor.h"

SazarAudioProcessorEditor::SazarAudioProcessorEditor(SazarAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p) {
    setSize(520, 320);

    addAndMakeVisible(loadWavButton);
    loadWavButton.onClick = [this]() {
        juce::FileChooser chooser("Select WAV Sample", {}, "*.wav");
        chooser.launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc) {
                const auto result = fc.getResult();
                if (result.existsAsFile()) {
                    audioProcessor.loadSampleFile(result);
                    repaint();
                }
            });
    };

    addAndMakeVisible(quarterToneEButton);
    quarterToneEButton.onClick = [this]() {
        const float current = audioProcessor.getScaleTuning().centsPerNote[4];
        const float next = (current < -10.0f) ? 0.0f : -50.0f;
        audioProcessor.setQuarterToneOffset(4, next);
        repaint();
    };

    gainSlider.setRange(0.0, 2.0, 0.01);
    gainSlider.setValue(audioProcessor.getEffectsParams().gain, juce::dontSendNotification);
    gainSlider.onValueChange = [this]() {
        audioProcessor.setGain(static_cast<float>(gainSlider.getValue()));
    };
    addAndMakeVisible(gainSlider);

    delaySlider.setRange(0.0, 1.0, 0.01);
    delaySlider.setValue(audioProcessor.getEffectsParams().delayMix, juce::dontSendNotification);
    delaySlider.onValueChange = [this]() {
        audioProcessor.setDelayMix(static_cast<float>(delaySlider.getValue()));
    };
    addAndMakeVisible(delaySlider);
}

void SazarAudioProcessorEditor::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(0xff14171f));
    g.setColour(juce::Colours::white);
    g.setFont(22.0f);
    g.drawText("SAZAR ORIENTAL ENGINE", getLocalBounds().removeFromTop(44), juce::Justification::centred);

    g.setFont(13.0f);
    g.setColour(juce::Colour(0xffb8c0cc));
    const juce::String sampleStatus = audioProcessor.getLoadedSample().loaded
        ? "Sample Loaded"
        : "No WAV Loaded";
    g.drawText(sampleStatus, 24, 150, 470, 24, juce::Justification::centredLeft);
}

void SazarAudioProcessorEditor::resized() {
    loadWavButton.setBounds(24, 60, 150, 34);
    quarterToneEButton.setBounds(190, 60, 200, 34);
    gainSlider.setBounds(24, 190, 220, 28);
    delaySlider.setBounds(270, 190, 220, 28);
}

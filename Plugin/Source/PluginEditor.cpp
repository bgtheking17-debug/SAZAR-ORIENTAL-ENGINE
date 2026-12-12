#include "PluginEditor.h"

SazarAudioProcessorEditor::SazarAudioProcessorEditor(SazarAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p) {
    setSize(560, 340);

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

    addAndMakeVisible(resetTuningButton);
    resetTuningButton.onClick = [this]() {
        audioProcessor.resetAllQuarterTones();
        repaint();
    };

    addAndMakeVisible(panicButton);
    panicButton.onClick = [this]() {
        audioProcessor.panicAllNotesOff();
    };

    gainSlider.setRange(0.0, 2.0, 0.01);
    gainSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 20);
    addAndMakeVisible(gainSlider);

    panSlider.setRange(-1.0, 1.0, 0.01);
    panSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 20);
    addAndMakeVisible(panSlider);

    delaySlider.setRange(0.0, 1.0, 0.01);
    delaySlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 20);
    addAndMakeVisible(delaySlider);

    auto& state = audioProcessor.getApvts();
    gainAttachment = std::make_unique<SliderAttachment>(state, "gain", gainSlider);
    panAttachment = std::make_unique<SliderAttachment>(state, "pan", panSlider);
    delayAttachment = std::make_unique<SliderAttachment>(state, "delayMix", delaySlider);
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
    g.drawText(sampleStatus, 24, 120, 500, 24, juce::Justification::centredLeft);

    const float eCents = audioProcessor.getScaleTuning().centsPerNote[4];
    g.drawText("E Tuning: " + juce::String(eCents, 1) + " cents", 24, 144, 500, 24, juce::Justification::centredLeft);

    g.drawText("Gain", 24, 174, 150, 20, juce::Justification::centred);
    g.drawText("Pan", 194, 174, 150, 20, juce::Justification::centred);
    g.drawText("Delay Mix", 364, 174, 150, 20, juce::Justification::centred);
}

void SazarAudioProcessorEditor::resized() {
    loadWavButton.setBounds(24, 58, 120, 34);
    quarterToneEButton.setBounds(154, 58, 180, 34);
    resetTuningButton.setBounds(344, 58, 110, 34);
    panicButton.setBounds(464, 58, 72, 34);

    gainSlider.setBounds(24, 198, 150, 90);
    panSlider.setBounds(194, 198, 150, 90);
    delaySlider.setBounds(364, 198, 150, 90);
}

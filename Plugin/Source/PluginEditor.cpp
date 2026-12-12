#include "PluginEditor.h"

namespace {
constexpr int kNumWhiteKeys = 15; // C3 to C5 (48..72)
const int kWhiteMidiNotes[kNumWhiteKeys] = {
    48, 50, 52, 53, 55, 57, 59,
    60, 62, 64, 65, 67, 69, 71, 72
};

bool isBlackSemitone(int note) noexcept {
    const int pc = note % 12;
    return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
}
} // namespace

SazarAudioProcessorEditor::SazarAudioProcessorEditor(SazarAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p) {
    setSize(580, 460);

    const auto goldFill = juce::Colour(0xff5c3b09);
    const auto goldBright = juce::Colour(0xffffd166);
    const auto crimsonFill = juce::Colour(0xff691422);

    auto styleButton = [&](juce::TextButton& btn, juce::Colour fill, juce::Colour border) {
        btn.setColour(juce::TextButton::buttonColourId, fill);
        btn.setColour(juce::TextButton::buttonOnColourId, border);
        btn.setColour(juce::TextButton::textColourOffId, goldBright);
        btn.setColour(juce::TextButton::textColourOnId, juce::Colour(0xff1b0c09));
        btn.setColour(juce::ComboBox::outlineColourId, border);
        addAndMakeVisible(btn);
    };

    styleButton(loadWavButton, goldFill, goldBright);
    loadWavButton.onClick = [this]() {
        activeFileChooser = std::make_shared<juce::FileChooser>(
            "Select WAV Sample",
            juce::File::getSpecialLocation(juce::File::userMusicDirectory),
            "*.wav");

        auto chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
        auto chooserPtr = activeFileChooser;
        chooserPtr->launchAsync(chooserFlags, [this, chooserPtr](const juce::FileChooser& fc) {
            const auto result = fc.getResult();
            if (result.existsAsFile() && audioProcessor.loadSampleFile(result)) {
                repaint();
            }
            activeFileChooser.reset();
        });
    };

    styleButton(loadFolderButton, goldFill, goldBright);
    loadFolderButton.onClick = [this]() {
        activeFileChooser = std::make_shared<juce::FileChooser>(
            "Select Pa5X / Pa4X WAV Folder",
            juce::File::getSpecialLocation(juce::File::userMusicDirectory));

        auto chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories;
        auto chooserPtr = activeFileChooser;
        chooserPtr->launchAsync(chooserFlags, [this, chooserPtr](const juce::FileChooser& fc) {
            const auto dir = fc.getResult();
            if (dir.isDirectory()) {
                audioProcessor.scanWavFolder(dir);
                refreshSampleBrowserCombo();
                repaint();
            }
            activeFileChooser.reset();
        });
    };

    styleButton(quarterToneEButton, crimsonFill, goldBright);
    quarterToneEButton.onClick = [this]() {
        const float current = audioProcessor.getScaleTuning().centsPerNote[4];
        const float next = (current < -10.0f) ? 0.0f : -50.0f;
        audioProcessor.setQuarterToneOffset(4, next);
        repaint();
    };

    styleButton(resetTuningButton, goldFill, juce::Colour(0xffd4af37));
    resetTuningButton.onClick = [this]() {
        audioProcessor.resetAllQuarterTones();
        scaleCombo.setSelectedId(1, juce::dontSendNotification);
        repaint();
    };

    styleButton(panicButton, crimsonFill, juce::Colour(0xffff5964));
    panicButton.onClick = [this]() {
        audioProcessor.panicAllNotesOff();
        if (pressedUiNote >= 0) {
            audioProcessor.triggerUiNoteOff(pressedUiNote);
            pressedUiNote = -1;
        }
        repaint();
    };

    styleButton(accompToggleButton, goldFill, goldBright);
    accompToggleButton.setClickingTogglesState(true);
    accompToggleButton.setToggleState(audioProcessor.isAutoAccompEnabled(), juce::dontSendNotification);
    accompToggleButton.setButtonText(audioProcessor.isAutoAccompEnabled() ? "AT-3 Accomp: ON" : "AT-3 Accomp: OFF");
    accompToggleButton.onClick = [this]() {
        const bool enabled = accompToggleButton.getToggleState();
        audioProcessor.setAutoAccompEnabled(enabled);
        accompToggleButton.setButtonText(enabled ? "AT-3 Accomp: ON" : "AT-3 Accomp: OFF");
        accompToggleButton.setColour(
            juce::TextButton::buttonColourId,
            enabled ? juce::Colour(0xff691422) : juce::Colour(0xff5c3b09));
        repaint();
    };

    scaleCombo.addItem("Equal 12", 1);
    scaleCombo.addItem("Hijaz", 2);
    scaleCombo.addItem("Nahawand", 3);
    scaleCombo.addItem("Bayati", 4);
    scaleCombo.addItem("Kurd", 5);
    scaleCombo.addItem("Rast", 6);
    scaleCombo.setSelectedId(static_cast<int>(audioProcessor.getCurrentScaleId()) + 1, juce::dontSendNotification);
    scaleCombo.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff2b1116));
    scaleCombo.setColour(juce::ComboBox::textColourId, goldBright);
    scaleCombo.setColour(juce::ComboBox::outlineColourId, juce::Colour(0xffe5b84b));
    scaleCombo.setColour(juce::ComboBox::arrowColourId, goldBright);
    scaleCombo.onChange = [this]() {
        const int idx = scaleCombo.getSelectedId() - 1;
        if (idx >= 0 && idx <= 5) {
            audioProcessor.applyOrientalScale(static_cast<SazarAudioProcessor::OrientalScaleId>(idx));
            repaint();
        }
    };
    addAndMakeVisible(scaleCombo);

    sampleBrowserCombo.setTextWhenNothingSelected("Scanned WAV Files (None)");
    sampleBrowserCombo.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff2b1116));
    sampleBrowserCombo.setColour(juce::ComboBox::textColourId, goldBright);
    sampleBrowserCombo.setColour(juce::ComboBox::outlineColourId, juce::Colour(0xffe5b84b));
    sampleBrowserCombo.setColour(juce::ComboBox::arrowColourId, goldBright);
    sampleBrowserCombo.onChange = [this]() {
        const int selectedIndex = sampleBrowserCombo.getSelectedId() - 1;
        const auto& files = audioProcessor.getScannedWavFiles();
        if (selectedIndex >= 0 && selectedIndex < files.size()) {
            audioProcessor.loadSampleFile(files.getReference(selectedIndex));
            repaint();
        }
    };
    addAndMakeVisible(sampleBrowserCombo);
    refreshSampleBrowserCombo();

    auto styleSlider = [&](juce::Slider& slider) {
        slider.setSliderStyle(juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 76, 20);
        slider.setColour(juce::Slider::thumbColourId, goldBright);
        slider.setColour(juce::Slider::trackColourId, juce::Colour(0xff8c1d2d));
        slider.setColour(juce::Slider::backgroundColourId, juce::Colour(0xff2b1414));
        slider.setColour(juce::Slider::textBoxTextColourId, goldBright);
        slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff220d10));
        slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xffc9972c));
        addAndMakeVisible(slider);
    };

    gainSlider.setRange(0.0, 2.0, 0.01);
    styleSlider(gainSlider);

    panSlider.setRange(-1.0, 1.0, 0.01);
    styleSlider(panSlider);

    delaySlider.setRange(0.0, 1.0, 0.01);
    styleSlider(delaySlider);

    auto& state = audioProcessor.getApvts();
    gainAttachment = std::make_unique<SliderAttachment>(state, "gain", gainSlider);
    panAttachment = std::make_unique<SliderAttachment>(state, "pan", panSlider);
    delayAttachment = std::make_unique<SliderAttachment>(state, "delayMix", delaySlider);

    startTimerHz(30);
}

void SazarAudioProcessorEditor::refreshSampleBrowserCombo() {
    sampleBrowserCombo.clear(juce::dontSendNotification);
    const auto& files = audioProcessor.getScannedWavFiles();
    for (int i = 0; i < files.size(); ++i) {
        sampleBrowserCombo.addItem(files.getReference(i).getFileNameWithoutExtension(), i + 1);
    }
    if (!files.isEmpty()) {
        sampleBrowserCombo.setSelectedId(1, juce::dontSendNotification);
    }
}

void SazarAudioProcessorEditor::timerCallback() {
    repaint(keyboardBounds.toNearestInt());
}

void SazarAudioProcessorEditor::drawOrientalBackdrop(juce::Graphics& g) {
    juce::ColourGradient bgGrad(
        juce::Colour(0xff24090e), 0.0f, 0.0f,
        juce::Colour(0xff120608), 0.0f, static_cast<float>(getHeight()), false);
    bgGrad.addColour(0.55, juce::Colour(0xff381016));
    g.fillAll(juce::Colour(0xff120608));
    g.setGradientFill(bgGrad);
    g.fillRect(getLocalBounds());

    const auto outerBounds = getLocalBounds().toFloat().reduced(8.0f);
    const auto innerBounds = outerBounds.reduced(6.0f);

    const auto goldStroke = juce::Colour(0xffe5b84b);
    const auto crimsonAccent = juce::Colour(0xff9e1b2e);

    g.setColour(goldStroke);
    g.drawRoundedRectangle(outerBounds, 12.0f, 2.5f);
    g.setColour(goldStroke.withAlpha(0.55f));
    g.drawRoundedRectangle(innerBounds, 8.0f, 1.2f);

    const float corners[4][2] = {
        { innerBounds.getX() + 14.0f, innerBounds.getY() + 14.0f },
        { innerBounds.getRight() - 14.0f, innerBounds.getY() + 14.0f },
        { innerBounds.getX() + 14.0f, innerBounds.getBottom() - 14.0f },
        { innerBounds.getRight() - 14.0f, innerBounds.getBottom() - 14.0f }
    };

    for (const auto& c : corners) {
        juce::Path diamond;
        diamond.addQuadrilateral(
            c[0], c[1] - 8.0f,
            c[0] + 8.0f, c[1],
            c[0], c[1] + 8.0f,
            c[0] - 8.0f, c[1]);
        g.setColour(crimsonAccent.withAlpha(0.85f));
        g.fillPath(diamond);
        g.setColour(goldStroke.withAlpha(0.85f));
        g.strokePath(diamond, juce::PathStrokeType(1.3f));
    }

    const float lineY = 50.0f;
    g.setColour(crimsonAccent.withAlpha(0.75f));
    g.drawLine(24.0f, lineY, static_cast<float>(getWidth()) - 24.0f, lineY, 2.0f);
    g.setColour(goldStroke.withAlpha(0.65f));
    g.drawLine(42.0f, lineY + 3.0f, static_cast<float>(getWidth()) - 42.0f, lineY + 3.0f, 1.0f);
}

void SazarAudioProcessorEditor::drawGoldenKeyboard(juce::Graphics& g) {
    if (keyboardBounds.isEmpty()) {
        return;
    }

    g.setColour(juce::Colour(0xff1b080b));
    g.fillRoundedRectangle(keyboardBounds.expanded(3.0f), 6.0f);
    g.setColour(juce::Colour(0xffe5b84b));
    g.drawRoundedRectangle(keyboardBounds.expanded(3.0f), 6.0f, 1.5f);

    const float whiteW = keyboardBounds.getWidth() / static_cast<float>(kNumWhiteKeys);
    const float whiteH = keyboardBounds.getHeight();

    const juce::Colour activeGoldTop(0xffffea9f);
    const juce::Colour activeGoldBottom(0xffd49b1a);
    const juce::Colour restWhiteTop(0xfffaf3e3);
    const juce::Colour restWhiteBottom(0xffe7d5b5);

    for (int i = 0; i < kNumWhiteKeys; ++i) {
        const int note = kWhiteMidiNotes[i];
        const bool lit = audioProcessor.isNoteLit(note);
        const bool isLeftAccompZone = audioProcessor.isAutoAccompEnabled() && (note < 60);
        juce::Rectangle<float> kr(
            keyboardBounds.getX() + static_cast<float>(i) * whiteW,
            keyboardBounds.getY(),
            whiteW - 1.0f,
            whiteH);

        juce::Colour topCol = lit ? activeGoldTop : (isLeftAccompZone ? juce::Colour(0xfff5d0c5) : restWhiteTop);
        juce::Colour botCol = lit ? activeGoldBottom : (isLeftAccompZone ? juce::Colour(0xffdca396) : restWhiteBottom);

        juce::ColourGradient grad(topCol, kr.getX(), kr.getY(), botCol, kr.getX(), kr.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(kr, 3.0f);

        g.setColour(lit ? juce::Colour(0xfffff8d6) : juce::Colour(0xff5a2b20));
        g.drawRoundedRectangle(kr, 3.0f, lit ? 2.0f : 1.0f);

        if (lit) {
            g.setColour(juce::Colour(0xffffd166).withAlpha(0.45f));
            g.fillRoundedRectangle(kr.reduced(2.0f), 4.0f);
        }
    }

    const float blackW = whiteW * 0.62f;
    const float blackH = whiteH * 0.62f;

    for (int i = 0; i < kNumWhiteKeys - 1; ++i) {
        const int note = kWhiteMidiNotes[i];
        const int nextNote = kWhiteMidiNotes[i + 1];
        if (nextNote - note == 2) {
            const int blackNote = note + 1;
            const bool lit = audioProcessor.isNoteLit(blackNote);
            const float xCenter = keyboardBounds.getX() + (static_cast<float>(i) + 1.0f) * whiteW;
            juce::Rectangle<float> br(
                xCenter - blackW * 0.5f,
                keyboardBounds.getY(),
                blackW,
                blackH);

            juce::ColourGradient bGrad(
                lit ? juce::Colour(0xffffd166) : juce::Colour(0xff2c1215), br.getX(), br.getY(),
                lit ? juce::Colour(0xffb87900) : juce::Colour(0xff120507), br.getX(), br.getBottom(), false);
            g.setGradientFill(bGrad);
            g.fillRoundedRectangle(br, 3.0f);

            g.setColour(lit ? juce::Colour(0xfffff2b2) : juce::Colour(0xffc9972c).withAlpha(0.75f));
            g.drawRoundedRectangle(br, 3.0f, lit ? 1.8f : 1.0f);
        }
    }

    if (audioProcessor.isAutoAccompEnabled()) {
        const float splitX = keyboardBounds.getX() + 7.0f * whiteW - 0.5f;
        g.setColour(juce::Colour(0xffffd166));
        g.drawLine(splitX, keyboardBounds.getY() - 2.0f, splitX, keyboardBounds.getBottom() + 2.0f, 2.2f);
    }
}

int SazarAudioProcessorEditor::hitTestKeyboard(juce::Point<float> pos) const {
    if (!keyboardBounds.contains(pos)) {
        return -1;
    }

    const float whiteW = keyboardBounds.getWidth() / static_cast<float>(kNumWhiteKeys);
    const float blackW = whiteW * 0.62f;
    const float blackH = keyboardBounds.getHeight() * 0.62f;

    if (pos.y <= keyboardBounds.getY() + blackH) {
        for (int i = 0; i < kNumWhiteKeys - 1; ++i) {
            const int note = kWhiteMidiNotes[i];
            const int nextNote = kWhiteMidiNotes[i + 1];
            if (nextNote - note == 2) {
                const float xCenter = keyboardBounds.getX() + (static_cast<float>(i) + 1.0f) * whiteW;
                juce::Rectangle<float> br(
                    xCenter - blackW * 0.5f,
                    keyboardBounds.getY(),
                    blackW,
                    blackH);
                if (br.contains(pos)) {
                    const int blackNote = note + 1;
                    if (isBlackSemitone(blackNote)) {
                        return blackNote;
                    }
                }
            }
        }
    }

    const int whiteIdx = static_cast<int>((pos.x - keyboardBounds.getX()) / whiteW);
    if (whiteIdx >= 0 && whiteIdx < kNumWhiteKeys) {
        return kWhiteMidiNotes[whiteIdx];
    }
    return -1;
}

void SazarAudioProcessorEditor::mouseDown(const juce::MouseEvent& e) {
    const int note = hitTestKeyboard(e.position);
    if (note >= 0) {
        pressedUiNote = note;
        audioProcessor.triggerUiNoteOn(note, 110);
        repaint(keyboardBounds.toNearestInt());
    }
}

void SazarAudioProcessorEditor::mouseDrag(const juce::MouseEvent& e) {
    const int note = hitTestKeyboard(e.position);
    if (note != pressedUiNote) {
        if (pressedUiNote >= 0) {
            audioProcessor.triggerUiNoteOff(pressedUiNote);
        }
        pressedUiNote = note;
        if (pressedUiNote >= 0) {
            audioProcessor.triggerUiNoteOn(pressedUiNote, 110);
        }
        repaint(keyboardBounds.toNearestInt());
    }
}

void SazarAudioProcessorEditor::mouseUp(const juce::MouseEvent&) {
    if (pressedUiNote >= 0) {
        audioProcessor.triggerUiNoteOff(pressedUiNote);
        pressedUiNote = -1;
        repaint(keyboardBounds.toNearestInt());
    }
}

void SazarAudioProcessorEditor::paint(juce::Graphics& g) {
    drawOrientalBackdrop(g);

    g.setColour(juce::Colour(0xffffdf85));
    g.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    g.drawText("SAZAR ORIENTAL ENGINE", 0, 12, getWidth(), 30, juce::Justification::centred);

    g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
    g.setColour(juce::Colour(0xfff5d78e));
    const juce::String sampleStatus = audioProcessor.getLoadedSample().loaded
        ? ("Sample: " + audioProcessor.getCurrentSampleName())
        : "Sample: None (Load WAV / Folder)";
    g.drawText(sampleStatus, 26, 102, 310, 20, juce::Justification::centredLeft);

    const float eCents = audioProcessor.getScaleTuning().centsPerNote[4];
    g.setColour(juce::Colour(0xffff8fa3));
    g.drawText("E Tuning: " + juce::String(eCents, 1) + "c",
               340, 102, 214, 20, juce::Justification::centredRight);

    g.setColour(juce::Colour(0xffffdf85));
    g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
    g.drawText("GAIN", 26, 182, 170, 18, juce::Justification::centred);
    g.drawText("PAN", 205, 182, 170, 18, juce::Justification::centred);
    g.drawText("DELAY MIX", 384, 182, 170, 18, juce::Justification::centred);

    g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
    g.setColour(juce::Colour(0xffff8fa3));
    g.drawText("AT-3 CHORD / BASS (C3-B3)", 26, 280, 240, 16, juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xffffdf85));
    g.drawText("FREE SOLO / SCALE (C4-C5)", 280, 280, 274, 16, juce::Justification::centredRight);

    drawGoldenKeyboard(g);
}

void SazarAudioProcessorEditor::resized() {
    loadWavButton.setBounds(26, 58, 102, 32);
    loadFolderButton.setBounds(134, 58, 108, 32);
    quarterToneEButton.setBounds(248, 58, 148, 32);
    resetTuningButton.setBounds(402, 58, 86, 32);
    panicButton.setBounds(494, 58, 60, 32);

    scaleCombo.setBounds(26, 124, 220, 26);
    accompToggleButton.setBounds(256, 124, 298, 26);

    sampleBrowserCombo.setBounds(26, 154, 528, 24);

    gainSlider.setBounds(26, 200, 170, 72);
    panSlider.setBounds(205, 200, 170, 72);
    delaySlider.setBounds(384, 200, 170, 72);

    keyboardBounds = juce::Rectangle<float>(26.0f, 300.0f, static_cast<float>(getWidth()) - 52.0f, 132.0f);
}

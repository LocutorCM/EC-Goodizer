#include "PluginEditor.h"

namespace {
const juce::Colour background(0xff071426), panel(0xff0d2038), blue(0xff078cff), cyan(0xff50d8ff);
}
ECGoodizerAudioProcessorEditor::ECGoodizerAudioProcessorEditor(ECGoodizerAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    setSize(500, 430);
    amount.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    amount.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    amount.setRange(0.0, 1.0, 0.001);
    amount.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                               juce::MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible(amount);
    amountAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processor.parameters, "AMOUNT", amount);
    amountText.setJustificationType(juce::Justification::centred);
    amountText.setColour(juce::Label::textColourId, juce::Colours::white);
    amountText.setFont(juce::Font(24.0f, juce::Font::bold));
    addAndMakeVisible(amountText);
    auto updateValue = [this] {
        amountText.setText(juce::String(juce::roundToInt(amount.getValue() * 100.0)) + "%", juce::dontSendNotification);
        repaint();
    };
    amount.onValueChange = updateValue;
    updateValue();

    for (int i = 0; i < 4; ++i)
    {
        auto& button = modes[i];
        button.setClickingTogglesState(true);
        button.setRadioGroupId(431);
        button.setColour(juce::TextButton::buttonColourId, panel);
        button.setColour(juce::TextButton::buttonOnColourId, blue);
        button.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffd9eaff));
        button.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
        addAndMakeVisible(button);
        button.onClick = [this, i] {
            processor.parameters.getParameter("MODE")->setValueNotifyingHost((float)i / 3.0f);
            repaint();
        };
    }
    modes[0].setToggleState(true, juce::dontSendNotification);
}
void ECGoodizerAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(background);
    auto r = getLocalBounds().toFloat().reduced(8.0f);
    juce::ColourGradient grad(juce::Colour(0xff12345a), 0, 0, background, 0, (float)getHeight(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(r, 22.0f);
    g.setColour(blue.withAlpha(0.9f));
    g.drawRoundedRectangle(r, 22.0f, 1.5f);

    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(30.0f, juce::Font::bold));
    g.drawFittedText("EC GOODIZER", 0, 20, getWidth(), 45, juce::Justification::centred, 1);
    g.setColour(cyan);
    g.setFont(juce::Font(12.0f, juce::Font::bold));
    g.drawFittedText("EC AUDIO", 0, getHeight() - 28, getWidth(), 18, juce::Justification::centred, 1);

    const float v = (float)amount.getValue();
    const float cx = getWidth() * 0.5f, cy = 250.0f, radius = 104.0f;
    juce::Path arc;
    arc.addCentredArc(cx, cy, radius, radius, 0.0f, juce::MathConstants<float>::pi * 1.25f,
                      juce::MathConstants<float>::pi * (1.25f + 1.5f * v), true);
    g.setColour(blue.withAlpha(0.12f + 0.82f * v));
    g.strokePath(arc, juce::PathStrokeType(9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(cyan.withAlpha(0.10f + 0.80f * v));
    g.strokePath(arc, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
void ECGoodizerAudioProcessorEditor::resized()
{
    for (int i = 0; i < 4; ++i)
        modes[i].setBounds(26 + i * 116, 88, 100, 46);
    amount.setBounds(getWidth() / 2 - 112, 143, 224, 224);
    amountText.setBounds(getWidth() / 2 - 75, 365, 150, 36);
}

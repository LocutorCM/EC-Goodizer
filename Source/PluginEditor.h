#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class ECGoodizerLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider(juce::Graphics&, int x, int y, int width, int height,
                          float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider&) override;
};

class ECGoodizerModeButton : public juce::TextButton
{
public:
    explicit ECGoodizerModeButton(const juce::String& text) : juce::TextButton(text) {}
    void paintButton(juce::Graphics&, bool isMouseOverButton, bool isButtonDown) override;
    void setAccentColour(juce::Colour colour) { accentColour = colour; repaint(); }
private:
    juce::Colour accentColour { 0xff36cfff };
};

class ECGoodizerAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit ECGoodizerAudioProcessorEditor(ECGoodizerAudioProcessor&);
    ~ECGoodizerAudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    ECGoodizerAudioProcessor& processor;
    ECGoodizerLookAndFeel customLookAndFeel;
    juce::Slider amount;
    juce::Label amountText;
    ECGoodizerModeButton modes[2] { ECGoodizerModeButton("A"), ECGoodizerModeButton("B") };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> amountAttachment;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ECGoodizerAudioProcessorEditor)
};

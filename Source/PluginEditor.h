#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class ECGoodizerAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit ECGoodizerAudioProcessorEditor(ECGoodizerAudioProcessor&);
    ~ECGoodizerAudioProcessorEditor() override = default;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    ECGoodizerAudioProcessor& processor;
    juce::Slider amount;
    juce::Label amountText;
    juce::TextButton modes[4] { juce::TextButton("A"), juce::TextButton("B"),
                                juce::TextButton("C"), juce::TextButton("D") };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> amountAttachment;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ECGoodizerAudioProcessorEditor)
};

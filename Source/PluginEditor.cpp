#include "PluginEditor.h"

namespace
{
const juce::Colour background(0xff050b16);
const juce::Colour panel(0xff0b1b30);
const juce::Colour blue(0xff078cff);
const juce::Colour cyan(0xff64e5ff);
const juce::Colour warmGold(0xffffbd72);
}

void ECGoodizerLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                              float sliderPos, float startAngle, float endAngle,
                                              juce::Slider&)
{
    const float size = (float) juce::jmin(width, height);
    const float cx = x + width * 0.5f;
    const float cy = y + height * 0.5f;
    const float radius = size * 0.43f;
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    // Metallic outer housing and subtle neon halo.
    g.setColour(cyan.withAlpha(0.025f + sliderPos * 0.12f));
    g.fillEllipse(cx - radius - 25.0f, cy - radius - 25.0f, (radius + 25.0f) * 2.0f, (radius + 25.0f) * 2.0f);
    g.setColour(blue.withAlpha(0.05f + sliderPos * 0.22f));
    g.fillEllipse(cx - radius - 18.0f, cy - radius - 18.0f, (radius + 18.0f) * 2.0f, (radius + 18.0f) * 2.0f);
    g.setColour(juce::Colour(0xff1a3552));
    g.fillEllipse(cx - radius - 8.0f, cy - radius - 8.0f, (radius + 8.0f) * 2.0f, (radius + 8.0f) * 2.0f);
    g.setColour(juce::Colour(0xff020711));
    g.fillEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

    // LED ring: inactive segments stay dark; active segments glow brighter with Amount.
    const float ringRadius = radius + 2.0f;
    const float ringWidth = juce::jmax(5.0f, size * 0.025f);
    juce::Path track;
    track.addCentredArc(cx, cy, ringRadius, ringRadius, 0.0f, startAngle, endAngle, true);
    g.setColour(juce::Colour(0xff14283e));
    g.strokePath(track, juce::PathStrokeType(ringWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path active;
    active.addCentredArc(cx, cy, ringRadius, ringRadius, 0.0f, startAngle,
                         startAngle + sliderPos * (endAngle - startAngle), true);
    g.setColour(cyan.withAlpha(0.08f + 0.28f * sliderPos));
    g.strokePath(active, juce::PathStrokeType(ringWidth + 12.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(cyan.withAlpha(0.22f + 0.72f * sliderPos));
    g.strokePath(active, juce::PathStrokeType(ringWidth + 4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(cyan.withAlpha(0.78f + 0.22f * sliderPos));
    g.strokePath(active, juce::PathStrokeType(ringWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Large dark control face with radial metallic highlight.
    juce::ColourGradient face(juce::Colour(0xff203c5b), cx - radius * 0.35f, cy - radius * 0.55f,
                              juce::Colour(0xff081321), cx + radius * 0.45f, cy + radius * 0.65f, true);
    g.setGradientFill(face);
    g.fillEllipse(cx - radius + 8.0f, cy - radius + 8.0f, (radius - 8.0f) * 2.0f, (radius - 8.0f) * 2.0f);
    g.setColour(juce::Colour(0xff34516e));
    g.drawEllipse(cx - radius + 8.0f, cy - radius + 8.0f, (radius - 8.0f) * 2.0f, (radius - 8.0f) * 2.0f, 1.5f);

    // Illuminated pointer.
    juce::Path pointer;
    pointer.addRoundedRectangle(-3.5f, -radius + 19.0f, 7.0f, radius * 0.34f, 3.0f);
    g.setColour(cyan.withAlpha(0.25f + 0.75f * sliderPos));
    g.fillPath(pointer, juce::AffineTransform::rotation(angle).translated(cx, cy));
    g.setColour(juce::Colours::white.withAlpha(0.9f));
    g.fillEllipse(cx - 4.0f, cy - 4.0f, 8.0f, 8.0f);
}

void ECGoodizerModeButton::paintButton(juce::Graphics& g, bool over, bool down)
{
    auto bounds = getLocalBounds().toFloat().reduced(2.0f);
    const bool active = getToggleState();
    const auto glow = accentColour;
    g.setColour(active ? glow.withAlpha(0.18f) : juce::Colour(0xff0c1d31));
    g.fillRoundedRectangle(bounds.expanded(active ? 3.0f : 0.0f), 12.0f);
    g.setColour(active ? glow.withAlpha(0.95f) : juce::Colour(0xff28425d));
    g.drawRoundedRectangle(bounds, 11.0f, active ? 2.0f : 1.0f);
    if (active)
    {
        g.setColour(glow.withAlpha(0.12f));
        g.drawRoundedRectangle(bounds.expanded(5.0f), 14.0f, 5.0f);
    }
    g.setColour(active ? juce::Colours::white : juce::Colour(0xff718ba6));
    g.setFont(juce::Font(23.0f, juce::Font::bold));
    g.drawFittedText(getButtonText(), getLocalBounds(), juce::Justification::centred, 1);
    if (over || down)
    {
        g.setColour(glow.withAlpha(0.10f));
        g.fillRoundedRectangle(bounds, 11.0f);
    }
}

ECGoodizerAudioProcessorEditor::ECGoodizerAudioProcessorEditor(ECGoodizerAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    setSize(560, 560);
    amount.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    amount.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    amount.setRange(0.0, 1.0, 0.001);
    amount.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                               juce::MathConstants<float>::pi * 2.75f, true);
    amount.setLookAndFeel(&customLookAndFeel);
    addAndMakeVisible(amount);

    amountText.setJustificationType(juce::Justification::centred);
    amountText.setColour(juce::Label::textColourId, juce::Colours::white);
    amountText.setFont(juce::Font(30.0f, juce::Font::bold));
    amountText.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(amountText);
    auto updateValue = [this]
    {
        amountText.setText(juce::String(juce::roundToInt(amount.getValue() * 100.0)) + "%",
                           juce::dontSendNotification);
        repaint();
    };
    amount.onValueChange = updateValue;
    updateValue();

    for (int i = 0; i < 2; ++i)
    {
        auto& button = modes[i];
        button.setAccentColour(i == 0 ? juce::Colour(0xff36cfff) : warmGold);
        button.setClickingTogglesState(true);
        button.setRadioGroupId(431);
        addAndMakeVisible(button);
        button.onClick = [this, i]
        {
            processor.parameters.getParameter("MODE")->setValueNotifyingHost((float)i);
            repaint();
        };
    }
    const int currentMode = juce::jlimit(0, 1, (int)processor.parameters.getRawParameterValue("MODE")->load());
    modes[currentMode].setToggleState(true, juce::dontSendNotification);
    amount.setValue(processor.parameters.getRawParameterValue("AMOUNT")->load(), juce::dontSendNotification);
}

ECGoodizerAudioProcessorEditor::~ECGoodizerAudioProcessorEditor()
{
    amount.setLookAndFeel(nullptr);
}

void ECGoodizerAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(background);
    auto bounds = getLocalBounds().toFloat().reduced(9.0f);
    juce::ColourGradient bg(juce::Colour(0xff102946), 0.0f, 0.0f,
                            background, 0.0f, (float)getHeight(), false);
    g.setGradientFill(bg);
    g.fillRoundedRectangle(bounds, 25.0f);
    g.setColour(blue.withAlpha(0.65f));
    g.drawRoundedRectangle(bounds, 25.0f, 1.5f);

    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(31.0f, juce::Font::bold));
    g.drawFittedText("EC GOODIZER", 0, 22, getWidth(), 42, juce::Justification::centred, 1);
    g.setColour(cyan.withAlpha(0.85f));
    g.setFont(juce::Font(11.5f, juce::Font::bold));
    g.drawFittedText("EC AUDIO  /  INTENSITY PROCESSOR", 0, 64, getWidth(), 18, juce::Justification::centred, 1);

    g.setColour(juce::Colour(0xff45617d));
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawFittedText("SELECT CHARACTER", 0, 91, getWidth(), 16, juce::Justification::centred, 1);
    g.setColour(cyan.withAlpha(0.35f));
    g.drawLine(54.0f, 116.0f, (float)getWidth() - 54.0f, 116.0f, 1.0f);
    g.setColour(juce::Colour(0xff7f9bb7));
    g.setFont(juce::Font(10.0f, juce::Font::medium));
    g.drawFittedText("A  /  B", 0, 174, getWidth(), 14, juce::Justification::centred, 1);

    g.setColour(juce::Colour(0xff6d8ca9));
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawFittedText("AMOUNT", 0, 463, getWidth(), 17, juce::Justification::centred, 1);
    g.setColour(cyan.withAlpha(0.55f));
    g.drawFittedText("TURN UP THE CHARACTER", 0, 515, getWidth(), 16, juce::Justification::centred, 1);
}

void ECGoodizerAudioProcessorEditor::resized()
{
    const int buttonWidth = 142;
    const int gap = 22;
    const int total = buttonWidth * 2 + gap;
    const int left = (getWidth() - total) / 2;
    for (int i = 0; i < 4; ++i)
        modes[i].setBounds(left + i * (buttonWidth + gap), 119, buttonWidth, 52);

    amount.setBounds(getWidth() / 2 - 174, 160, 348, 312);
    amountText.setBounds(getWidth() / 2 - 72, 298, 144, 52);
}

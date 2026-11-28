#include "PluginProcessor.h"
#include "PluginEditor.h"

ECGoodizerAudioProcessor::ECGoodizerAudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout ECGoodizerAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back(std::make_unique<juce::AudioParameterChoice>("MODE", "Mode",
        juce::StringArray { "A", "B", "C", "D" }, 0));
    // A useful starting point: the processor is audible immediately after insertion.
    p.push_back(std::make_unique<juce::AudioParameterFloat>("AMOUNT", "Amount",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.62f));
    return { p.begin(), p.end() };
}

void ECGoodizerAudioProcessor::prepareToPlay(double sr, int)
{
    sampleRate = sr > 1000.0 ? sr : 44100.0;
    for (auto& s : state) s = {};
}
void ECGoodizerAudioProcessor::releaseResources() {}

bool ECGoodizerAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void ECGoodizerAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int mode = juce::jlimit(0, 3, (int) parameters.getRawParameterValue("MODE")->load());
    const float amount = juce::jlimit(0.0f, 1.0f, parameters.getRawParameterValue("AMOUNT")->load());

    // A perceptual taper makes even the first 1% of knob travel audible.
    // Zero remains a mathematically transparent bypass.
    const float intensity = amount <= 0.0f ? 0.0f : std::pow(amount, 0.42f);

    // Four increasingly aggressive voicings.
    const float drive[4]       = { 4.5f, 6.5f, 9.0f, 13.0f };
    const float asymmetry[4]   = { 0.035f, 0.055f, 0.080f, 0.105f };
    const float bandBlend[4]   = { 0.62f, 0.70f, 0.78f, 0.84f };
    const float lowGain[4]     = { 1.10f, 1.06f, 0.98f, 0.94f };
    const float midGain[4]     = { 1.08f, 1.16f, 1.22f, 1.18f };
    const float highGain[4]    = { 1.10f, 1.18f, 1.28f, 1.38f };

    const float sr = (float) sampleRate;
    const float cLow = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 170.0f / sr);
    const float cMid = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 4200.0f / sr);
    const float attack = 1.0f - std::exp(-1.0f / (0.0018f * sr));
    const float release = 1.0f - std::exp(-1.0f / (0.075f * sr));

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* samples = buffer.getWritePointer(ch);
        auto& s = state[juce::jmin(ch, 1)];

        for (int n = 0; n < buffer.getNumSamples(); ++n)
        {
            const float dry = samples[n];
            if (intensity <= 0.0f)
                continue;

            // Complementary three-band split.
            s.low += cLow * (dry - s.low);
            s.mid += cMid * (dry - s.mid);
            const float bands[3] = { s.low, s.mid - s.low, dry - s.mid };
            const float bandMakeup[3] = { lowGain[mode], midGain[mode], highGain[mode] };
            float wet = 0.0f;

            for (int b = 0; b < 3; ++b)
            {
                float* envelope = b == 0 ? &s.envLow : (b == 1 ? &s.envMid : &s.envHigh);
                const float magnitude = std::abs(bands[b]);
                *envelope += (magnitude > *envelope ? attack : release) * (magnitude - *envelope);

                // Gentle density control prevents the extra harmonics from becoming uncontrolled peaks.
                const float threshold = b == 0 ? 0.30f : (b == 1 ? 0.22f : 0.16f);
                float reduction = 1.0f;
                if (*envelope > threshold)
                {
                    const float compressed = threshold + (*envelope - threshold) * 0.58f;
                    reduction = compressed / juce::jmax(*envelope, 1.0e-6f);
                }
                const float input = bands[b] * reduction;
                const float bandDrive = drive[mode] * (b == 0 ? 0.78f : (b == 2 ? 1.28f : 1.0f));

                // Asymmetric two-stage waveshaping: even + odd harmonics.
                const float bias = asymmetry[mode] * (b == 2 ? 1.35f : 1.0f);
                const float stage1 = std::tanh(input * bandDrive + bias) - std::tanh(bias);
                const float stage2 = std::tanh(stage1 * (1.55f + 0.35f * (float) mode));
                const float normalized = stage2 / juce::jmax(0.20f, std::tanh(1.55f + 0.35f * (float) mode));
                const float saturated = normalized * (0.78f + 0.12f * (float) mode);
                const float bandWet = (input * (1.0f - bandBlend[mode]) + saturated * bandBlend[mode])
                                    * bandMakeup[b];
                wet += bandWet;
            }

            // A final nonlinear colour stage adds another layer of harmonics and density.
            const float colourDrive = 2.2f + 2.0f * (float) mode;
            const float colour = std::tanh(wet * colourDrive + asymmetry[mode] * 0.7f)
                               - std::tanh(asymmetry[mode] * 0.7f);
            const float colourNorm = colour / juce::jmax(0.25f, std::tanh(colourDrive));
            const float processed = wet * 0.28f + colourNorm * 0.92f;

            // Parallel blend with perceptual Amount taper. At 1%, intensity is already ~14.5%.
            const float output = dry + (processed - dry) * intensity;
            samples[n] = output;
        }
    }
}

juce::AudioProcessorEditor* ECGoodizerAudioProcessor::createEditor()
{
    return new ECGoodizerAudioProcessorEditor(*this);
}
void ECGoodizerAudioProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto stateCopy = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml(stateCopy.createXml());
    copyXmlToBinary(*xml, dest);
}
void ECGoodizerAudioProcessor::setStateInformation(const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, size));
    if (xml != nullptr && xml->hasTagName(parameters.state.getType()))
        parameters.replaceState(juce::ValueTree::fromXml(*xml));
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ECGoodizerAudioProcessor();
}

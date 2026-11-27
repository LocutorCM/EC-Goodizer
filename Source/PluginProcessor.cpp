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

    // The four voicings use progressively more drive and different spectral emphasis.
    const float drive[4]       = { 2.4f, 3.2f, 4.2f, 5.4f };
    const float compRatio[4]   = { 0.38f, 0.48f, 0.60f, 0.70f };
    const float lowGain[4]     = { 1.18f, 1.08f, 0.96f, 0.90f };
    const float midGain[4]     = { 1.02f, 1.12f, 1.20f, 1.14f };
    const float highGain[4]    = { 1.06f, 1.12f, 1.22f, 1.32f };

    const float sr = (float) sampleRate;
    const float cLow = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 150.0f / sr);
    const float cMid = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 3800.0f / sr);
    const float attack = 1.0f - std::exp(-1.0f / (0.0035f * sr));
    const float release = 1.0f - std::exp(-1.0f / (0.095f * sr));

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* samples = buffer.getWritePointer(ch);
        auto& s = state[juce::jmin(ch, 1)];

        for (int n = 0; n < buffer.getNumSamples(); ++n)
        {
            const float dry = samples[n];

            // Complementary three-band split; low + mid + high reconstructs the input.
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

                // Independent band compression with a lower threshold for the upper bands.
                const float threshold = b == 0 ? 0.22f : (b == 1 ? 0.15f : 0.105f);
                float reduction = 1.0f;
                if (*envelope > threshold)
                {
                    const float compressed = threshold + (*envelope - threshold) * compRatio[mode];
                    reduction = compressed / juce::jmax(*envelope, 1.0e-6f);
                }
                const float controlled = bands[b] * reduction;

                // Two-stage soft clipping generates audible harmonics while retaining body.
                const float bandDrive = 1.0f + amount * (drive[mode] * (b == 0 ? 0.82f : (b == 2 ? 1.18f : 1.0f)) - 1.0f);
                const float saturated = std::tanh(controlled * bandDrive) / juce::jmax(1.0f, bandDrive * 0.72f);
                const float parallel = controlled * 0.24f;
                const float bandWet = (saturated * 0.82f + parallel) * bandMakeup[b];
                wet += bandWet;
            }

            // Final glue stage, with mode-dependent density and a safety ceiling.
            const float glueDrive = 1.0f + amount * (1.1f + 0.55f * (float) mode);
            const float glued = std::tanh(wet * glueDrive) / juce::jmax(0.75f, std::tanh(glueDrive) * 1.18f);
            const float processed = glued * (1.0f + 0.28f * amount);

            // Amount is a true parallel mix: zero is bit-transparent, full is maximum character.
            const float mixed = dry + (processed - dry) * amount;
            const float safetyLimited = std::tanh(mixed * (1.0f + 0.18f * amount))
                                      / (1.0f + 0.08f * amount);
            // Preserve a true dry bypass at zero; blend the safety stage in with Amount.
            samples[n] = dry + (safetyLimited - dry) * amount;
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

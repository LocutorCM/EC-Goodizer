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
    p.push_back(std::make_unique<juce::AudioParameterFloat>("AMOUNT", "Amount",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));
    return { p.begin(), p.end() };
}

void ECGoodizerAudioProcessor::prepareToPlay(double sr, int)
{
    sampleRate = sr;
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
    const float amount = parameters.getRawParameterValue("AMOUNT")->load();

    // Four increasingly assertive analogue-inspired profiles.
    const float drive[4] = { 2.05f, 2.65f, 3.35f, 4.25f };
    const float comp[4] = { 0.48f, 0.58f, 0.68f, 0.76f };
    const float lowTrim[4] = { 1.04f, 1.02f, 0.98f, 0.94f };
    const float highLift[4] = { 1.04f, 1.09f, 1.15f, 1.20f };
    const float cLow = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 180.0f / (float) sampleRate);
    const float cMid = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 4200.0f / (float) sampleRate);
    const float attack = 1.0f - std::exp(-1.0f / (0.004f * (float) sampleRate));
    const float release = 1.0f - std::exp(-1.0f / (0.085f * (float) sampleRate));

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* x = buffer.getWritePointer(ch);
        auto& s = state[juce::jmin(ch, 1)];
        for (int n = 0; n < buffer.getNumSamples(); ++n)
        {
            const float dry = x[n];
            s.low += cLow * (dry - s.low);
            s.mid += cMid * (dry - s.mid);
            const float low = s.low;
            const float high = dry - s.mid;
            const float mid = s.mid - s.low;
            const float bands[3] = { low, mid, high };
            float wet = 0.0f;

            for (int b = 0; b < 3; ++b)
            {
                const float level = std::abs(bands[b]);
                float* env = b == 0 ? &s.envLow : (b == 1 ? &s.envMid : &s.envHigh);
                const float coefficient = level > *env ? attack : release;
                *env += coefficient * (level - *env);

                const float threshold = b == 0 ? 0.15f : (b == 1 ? 0.105f : 0.075f);
                const float compressed = *env > threshold
                    ? threshold + (*env - threshold) * (1.0f - comp[mode]) : *env;
                const float gain = *env > 1.0e-7f
                    ? juce::jlimit(0.38f, 1.0f, compressed / *env) : 1.0f;

                float shaped = bands[b] * gain;
                const float bandFactor = b == 0 ? 0.92f : (b == 2 ? 1.16f : 1.0f);
                const float stageDrive = drive[mode] * bandFactor;
                const float dynamicDrive = 1.0f + amount * (stageDrive * 1.65f - 1.0f);
                const float normaliser = std::tanh(dynamicDrive * 0.72f);
                shaped = std::tanh(shaped * dynamicDrive * 0.72f) / juce::jmax(0.001f, normaliser);
                shaped *= (b == 0 ? lowTrim[mode] : (b == 2 ? highLift[mode] : 1.0f));
                wet += shaped;
            }

            // A second, progressively driven saturation stage adds density without a large level jump.
            const float secondDrive = 1.0f + amount * (0.65f + 0.55f * (float) mode);
            const float dense = std::tanh(wet * secondDrive) / juce::jmax(0.001f, std::tanh(secondDrive));
            const float parallel = wet * (0.16f + 0.08f * amount);
            const float processed = dense * (0.92f - 0.08f * amount) + parallel;
            x[n] = dry + (processed - dry) * amount;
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

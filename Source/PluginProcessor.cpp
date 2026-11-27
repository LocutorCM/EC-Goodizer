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

    // Four original tonal profiles: distinct multiband drive, compression and spectral balance.
    const float drive[4] = { 1.35f, 1.60f, 1.85f, 2.10f };
    const float comp[4] = { 0.35f, 0.46f, 0.57f, 0.66f };
    const float lowTrim[4] = { 1.02f, 0.98f, 0.92f, 0.88f };
    const float highLift[4] = { 1.02f, 1.06f, 1.12f, 1.18f };

    const float cLow = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 180.0f / (float) sampleRate);
    const float cMid = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 4200.0f / (float) sampleRate);
    const float attack = 1.0f - std::exp(-1.0f / (0.010f * (float) sampleRate));
    const float release = 1.0f - std::exp(-1.0f / (0.100f * (float) sampleRate));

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

                const float threshold = b == 0 ? 0.18f : (b == 1 ? 0.13f : 0.095f);
                const float compressed = *env > threshold
                    ? threshold + (*env - threshold) * (1.0f - comp[mode]) : *env;
                const float gain = *env > 1.0e-7f ? juce::jlimit(0.55f, 1.0f, compressed / *env) : 1.0f;
                float shaped = bands[b] * gain;
                const float bandDrive = drive[mode] * (b == 0 ? 0.92f : (b == 2 ? 1.10f : 1.0f));
                const float norm = std::tanh(bandDrive);
                shaped = std::tanh(shaped * (1.0f + amount * (bandDrive - 1.0f))) / norm;
                shaped *= (b == 0 ? lowTrim[mode] : (b == 2 ? highLift[mode] : 1.0f));
                wet += shaped;
            }

            const float processed = wet * (1.0f + amount * 0.10f);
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

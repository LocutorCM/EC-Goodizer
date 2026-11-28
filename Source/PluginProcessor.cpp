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
        juce::StringArray { "A", "B" }, 0));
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
    const int mode = juce::jlimit(0, 1, (int) parameters.getRawParameterValue("MODE")->load());
    const float amount = juce::jlimit(0.0f, 1.0f, parameters.getRawParameterValue("AMOUNT")->load());

    // The dry path is never waveshaped, compressed or gain-reduced.
    // Amount controls only the level of a separately generated harmonic layer.
    if (amount <= 0.0f)
        return;

    const float drive[2] = { 2.35f, 2.75f };
    const float asymmetry[2] = { 0.025f, 0.045f };
    const float harmonicGain[2][3] = {
        { 0.78f, 1.18f, 1.05f }, // A: balanced, forward harmonic density
        { 0.62f, 1.12f, 1.32f }  // B: warmer body with a more open upper range
    };

    const float sr = (float) sampleRate;
    const float cLow = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 170.0f / sr);
    const float cMid = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * (mode == 0 ? 4200.0f : 5200.0f) / sr);
    const float cSibilance = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 6200.0f / sr);
    const float deEssAttack = 1.0f - std::exp(-1.0f / (0.0012f * sr));
    const float deEssRelease = 1.0f - std::exp(-1.0f / (0.065f * sr));

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* samples = buffer.getWritePointer(ch);
        auto& s = state[juce::jmin(ch, 1)];

        for (int n = 0; n < buffer.getNumSamples(); ++n)
        {
            const float dry = samples[n];

            // Three complementary bands feed only the parallel exciter.
            s.low += cLow * (dry - s.low);
            s.mid += cMid * (dry - s.mid);
            const float bands[3] = { s.low, s.mid - s.low, dry - s.mid };

            // Detect sibilance on the upper band. This gain reduction is applied
            // exclusively to generated harmonics; the original S/SH remains intact.
            s.sibilanceLowPass += cSibilance * (bands[2] - s.sibilanceLowPass);
            const float sibBand = bands[2] - s.sibilanceLowPass;
            const float sibMagnitude = std::abs(sibBand);
            s.envSibilance += (sibMagnitude > s.envSibilance ? deEssAttack : deEssRelease)
                            * (sibMagnitude - s.envSibilance);
            const float sibThreshold = mode == 0 ? 0.035f : 0.040f;
            const float sibOver = juce::jmax(0.0f, s.envSibilance - sibThreshold);
            const float deEssGain = 1.0f - juce::jlimit(0.0f, 0.55f,
                                      sibOver * (mode == 0 ? 3.2f : 2.8f));

            float harmonicLayer = 0.0f;
            for (int b = 0; b < 3; ++b)
            {
                const float x = bands[b];
                const float bandDrive = drive[mode] * (b == 0 ? 0.82f : (b == 2 ? 1.12f : 1.0f));
                const float bias = asymmetry[mode] * (b == 2 ? 1.25f : 1.0f);

                // Parallel harmonic exciter: normalize the waveshaper's fundamental,
                // then subtract the input. The remainder is the newly generated
                // harmonic content (even + odd), not a saturated replacement signal.
                const float shaped = (std::tanh(x * bandDrive + bias) - std::tanh(bias))
                                   / juce::jmax(0.5f, bandDrive);
                const float harmonicOnly = shaped - x;
                const float sibilanceControl = (b == 2 ? deEssGain : 1.0f);
                harmonicLayer += harmonicOnly * harmonicGain[mode][b] * sibilanceControl;
            }

            // Add the harmonic layer to the untouched dry signal. No compressor,
            // limiter, final clipper or nonlinear stage is inserted on the dry path.
            const float parallelLevel = amount * (mode == 0 ? 2.15f : 2.30f);
            samples[n] = dry + harmonicLayer * parallelLevel;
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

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

    // Linear wet/dry scaling: 1% means 1% of the full effect, 100% means full effect.
    // No perceptual boost at the bottom of the knob range.
    const float intensity = amount;

    // A preserves the established bold Goodizer tone. B is warmer with a smoother,
    // more open high end and a little less low-mid emphasis.
    const float drive[2]       = { 4.5f, 5.0f };
    const float asymmetry[2]   = { 0.035f, 0.075f };
    const float bandBlend[2]   = { 0.62f, 0.68f };
    const float lowGain[2]     = { 1.10f, 1.02f };
    const float midGain[2]     = { 1.08f, 1.12f };
    const float highGain[2]    = { 1.10f, 1.22f };

    const float sr = (float) sampleRate;
    const float cLow = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 170.0f / sr);
    const float cMid = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * (mode == 0 ? 4200.0f : 5200.0f) / sr);
    const float cSibilance = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 6200.0f / sr);
    const float attack = 1.0f - std::exp(-1.0f / (0.0018f * sr));
    const float release = 1.0f - std::exp(-1.0f / (0.075f * sr));
    const float deEssAttack = 1.0f - std::exp(-1.0f / (0.0012f * sr));
    const float deEssRelease = 1.0f - std::exp(-1.0f / (0.065f * sr));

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

            // Dedicated 6.2 kHz sibilance detector. It dynamically tames sharp S/SH
            // bursts without permanently dulling the whole top end.
            s.sibilanceLowPass += cSibilance * (bands[2] - s.sibilanceLowPass);
            const float sibBand = bands[2] - s.sibilanceLowPass;
            const float sibMagnitude = std::abs(sibBand);
            s.envSibilance += (sibMagnitude > s.envSibilance ? deEssAttack : deEssRelease)
                            * (sibMagnitude - s.envSibilance);
            const float sibThreshold = mode == 0 ? 0.035f : 0.040f;
            const float sibOver = juce::jmax(0.0f, s.envSibilance - sibThreshold);
            const float deEssReduction = 1.0f - juce::jlimit(0.0f, 0.48f, sibOver * (mode == 0 ? 3.0f : 2.6f));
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
                const float deEssGain = b == 2 ? deEssReduction : 1.0f;
                const float input = bands[b] * reduction * deEssGain;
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
            const float colourDrive = mode == 0 ? 2.2f : 2.7f;
            const float colour = std::tanh(wet * colourDrive + asymmetry[mode] * 0.7f)
                               - std::tanh(asymmetry[mode] * 0.7f);
            const float colourNorm = colour / juce::jmax(0.25f, std::tanh(colourDrive));
            const float processed = wet * 0.28f + colourNorm * 0.92f;

            // Linear parallel blend: every percentage point adds the same proportion of wet signal.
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

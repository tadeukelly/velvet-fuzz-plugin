#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace Param
{
    static constexpr auto fuzz       = "FUZZ";
    static constexpr auto distortion = "DISTORTION";
    static constexpr auto gain       = "GAIN";
    static constexpr auto bass       = "BASS";
    static constexpr auto treble     = "TREBLE";
    static constexpr auto presence   = "PRESENCE";
    static constexpr auto cabinet    = "CABINET";
    static constexpr auto bypass     = "BYPASS";
}

VelvetFuzzAudioProcessor::VelvetFuzzAudioProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "VELVET_FUZZ_STATE", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetFuzzAudioProcessor::createParameterLayout()
{
    using APF = juce::AudioParameterFloat;
    using Choice = juce::AudioParameterChoice;
    using Bool = juce::AudioParameterBool;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<APF> (Param::fuzz, "Fuzz",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.35f));
    layout.add (std::make_unique<APF> (Param::distortion, "Distortion",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.45f));
    layout.add (std::make_unique<APF> (Param::gain, "Gain",
        juce::NormalisableRange<float> (0.0f, 24.0f, 0.1f, 0.6f), 8.0f, "dB"));
    layout.add (std::make_unique<APF> (Param::bass, "Bass",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 2.0f, "dB"));
    layout.add (std::make_unique<APF> (Param::treble, "Treble",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), -3.0f, "dB"));
    layout.add (std::make_unique<APF> (Param::presence, "Presence",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), -2.0f, "dB"));
    layout.add (std::make_unique<Choice> (Param::cabinet, "Cabinet",
        juce::StringArray { "Dark Cab", "Vintage Cab", "Bright Cab" }, 1));
    layout.add (std::make_unique<Bool> (Param::bypass, "Bypass", false));
    return layout;
}

void VelvetFuzzAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    juce::dsp::ProcessSpec spec { sampleRate, 1, 1 };
    for (int ch = 0; ch < 2; ++ch)
    {
        bassFilters[(size_t) ch].prepare (spec);
        trebleFilters[(size_t) ch].prepare (spec);
        presenceFilters[(size_t) ch].prepare (spec);
        cabinetHighPass[(size_t) ch].prepare (spec);
        cabinetLowPass[(size_t) ch].prepare (spec);
        bassFilters[(size_t) ch].reset();
        trebleFilters[(size_t) ch].reset();
        presenceFilters[(size_t) ch].reset();
        cabinetHighPass[(size_t) ch].reset();
        cabinetLowPass[(size_t) ch].reset();
    }
    meterLevel.store (0.0f);
}

void VelvetFuzzAudioProcessor::releaseResources() {}

bool VelvetFuzzAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mainIn = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();
    if (mainIn != mainOut)
        return false;
    return mainOut == juce::AudioChannelSet::mono() || mainOut == juce::AudioChannelSet::stereo();
}

void VelvetFuzzAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = juce::jmin (buffer.getNumChannels(), 2);
    const int samples = buffer.getNumSamples();

    const bool bypassed = parameters.getRawParameterValue (Param::bypass)->load() > 0.5f;
    if (bypassed)
    {
        float peak = 0.0f;
        for (int ch = 0; ch < channels; ++ch)
            peak = juce::jmax (peak, buffer.getMagnitude (ch, 0, samples));
        meterLevel.store (peak);
        return;
    }

    const float fuzz = parameters.getRawParameterValue (Param::fuzz)->load();
    const float distortion = parameters.getRawParameterValue (Param::distortion)->load();
    const float gainDb = parameters.getRawParameterValue (Param::gain)->load();
    const float bassDb = parameters.getRawParameterValue (Param::bass)->load();
    const float trebleDb = parameters.getRawParameterValue (Param::treble)->load();
    const float presenceDb = parameters.getRawParameterValue (Param::presence)->load();
    const int cab = juce::roundToInt (parameters.getRawParameterValue (Param::cabinet)->load());

    const float inputGain = juce::Decibels:: decibelsToGain (gainDb);
    const float fuzzDrive = 1.0f + fuzz * 17.0f;
    const float distortionDrive = 1.0f + distortion * 13.0f;
    const float fuzzBlend = fuzz;

    // Tone stack: broad shelves and a focused presence band.
    for (int ch = 0; ch < channels; ++ch)
    {
        bassFilters[(size_t) ch].coefficients = juce::dsp::IIR::Coefficients<float>::makeLowShelf (
            currentSampleRate, 125.0f, 0.707f, juce::Decibels::decibelsToGain (bassDb));
        trebleFilters[(size_t) ch].coefficients = juce::dsp::IIR::Coefficients<float>::makeHighShelf (
            currentSampleRate, 4200.0f, 0.707f, juce::Decibels::decibelsToGain (trebleDb));
        presenceFilters[(size_t) ch].coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter (
            currentSampleRate, 2800.0f, 0.8f, juce::Decibels::decibelsToGain (presenceDb));

        const float hp = cab == 0 ? 48.0f : (cab == 1 ? 62.0f : 72.0f);
        const float lp = cab == 0 ? 2350.0f : (cab == 1 ? 3900.0f : 6100.0f);
        cabinetHighPass[(size_t) ch].coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (currentSampleRate, hp, 0.707f);
        cabinetLowPass[(size_t) ch].coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (currentSampleRate, lp, 0.707f);
    }

    float peak = 0.0f;
    for (int ch = 0; ch < channels; ++ch)
    {
        auto* data = buffer.getWritePointer (ch);
        auto& bass = bassFilters[(size_t) ch];
        auto& treble = trebleFilters[(size_t) ch];
        auto& presence = presenceFilters[(size_t) ch];
        auto& hp = cabinetHighPass[(size_t) ch];
        auto& lp = cabinetLowPass[(size_t) ch];

        for (int i = 0; i < samples; ++i)
        {
            float x = data[i] * inputGain;

            // Fuzz stage: asymmetric clipping adds a thicker, rougher harmonic texture.
            const float bias = 0.12f * fuzz;
            const float fuzzed = (std::tanh (x * fuzzDrive + bias) - std::tanh (bias))
                               / juce::jmax (0.25f, std::tanh (fuzzDrive));
            x += (fuzzed - x) * fuzzBlend;

            // Independent amp-like distortion stage.
            const float driven = std::tanh (x * distortionDrive);
            x = juce::jmap (distortion, x, driven);

            x = bass.processSample (x);
            x = treble.processSample (x);
            x = presence.processSample (x);
            x = hp.processSample (x);
            x = lp.processSample (x);

            // Conservative output trim keeps the first prototype manageable.
            x *= 0.82f;
            data[i] = x;
            peak = juce::jmax (peak, std::abs (x));
        }
    }

    meterLevel.store (juce::jlimit (0.0f, 1.0f, peak));
}

juce::AudioProcessorEditor* VelvetFuzzAudioProcessor::createEditor()
{
    return new VelvetFuzzAudioProcessorEditor (*this);
}

void VelvetFuzzAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void VelvetFuzzAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetFuzzAudioProcessor();
}

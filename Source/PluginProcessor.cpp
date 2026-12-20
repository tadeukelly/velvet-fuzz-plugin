#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace Param
{
    static constexpr auto fuzz       = "FUZZ";
    static constexpr auto distortion = "DISTORTION";
    static constexpr auto inputGain  = "GAIN";       // Keep the old ID for session compatibility.
    static constexpr auto output     = "OUTPUT";
    static constexpr auto bass       = "BASS";
    static constexpr auto treble     = "TREBLE";
    static constexpr auto presence   = "PRESENCE";
    static constexpr auto cabinet    = "CABINET";
    static constexpr auto bypass     = "BYPASS";
}

namespace
{
    float fuzzTransfer (float input, float amount)
    {
        if (amount <= 0.0001f)
            return input;

        // Asymmetric, diode-like clipping with a firmer knee and a little DC-bias character.
        const float drive = 1.0f + amount * 23.0f;
        const float bias = 0.055f + amount * 0.11f;
        float shaped = 0.0f;
        if (input >= 0.0f)
            shaped = std::tanh ((input + bias) * drive) - std::tanh (bias * drive);
        else
            shaped = 0.88f * (std::tanh ((input - bias) * drive) + std::tanh (bias * drive));

        const float normalized = shaped / juce::jmax (0.25f, std::tanh (drive));
        return juce::jlimit (-1.25f, 1.25f, normalized);
    }

    float ampDistortionTransfer (float input, float amount)
    {
        if (amount <= 0.0001f)
            return input;

        // Smooth, symmetrical preamp saturation; less gated and less compressed than the fuzz stage.
        const float drive = 1.0f + amount * 8.5f;
        const float driven = std::tanh (input * drive);
        const float normalized = driven / std::tanh (drive);
        return juce::jmap (amount, input, normalized);
    }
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
    // GAIN retains its ID so existing DAW sessions and automation remain connected.
    layout.add (std::make_unique<APF> (Param::inputGain, "Input Gain",
        juce::NormalisableRange<float> (-12.0f, 24.0f, 0.1f), 0.0f, "dB"));
    layout.add (std::make_unique<APF> (Param::output, "Output Volume",
        juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f, "dB"));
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

void VelvetFuzzAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
        2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    oversampling->initProcessing ((size_t) juce::jmax (1, samplesPerBlock));
    oversampling->reset();

    inputGainSmoothed.reset (sampleRate * 4.0, 0.025);
    fuzzSmoothed.reset (sampleRate * 4.0, 0.025);
    distortionSmoothed.reset (sampleRate * 4.0, 0.025);
    outputGainSmoothed.reset (sampleRate, 0.025);
    inputGainSmoothed.setCurrentAndTargetValue (1.0f);
    outputGainSmoothed.setCurrentAndTargetValue (1.0f);
    fuzzSmoothed.setCurrentAndTargetValue (0.35f);
    distortionSmoothed.setCurrentAndTargetValue (0.45f);

    juce::dsp::ProcessSpec filterSpec { sampleRate, 1, 1 };
    for (int ch = 0; ch < 2; ++ch)
    {
        bassFilters[(size_t) ch].prepare (filterSpec);
        trebleFilters[(size_t) ch].prepare (filterSpec);
        presenceFilters[(size_t) ch].prepare (filterSpec);
        cabinetHighPass[(size_t) ch].prepare (filterSpec);
        cabinetLowPass[(size_t) ch].prepare (filterSpec);
        bassFilters[(size_t) ch].reset();
        trebleFilters[(size_t) ch].reset();
        presenceFilters[(size_t) ch].reset();
        cabinetHighPass[(size_t) ch].reset();
        cabinetLowPass[(size_t) ch].reset();
    }
    meterLevel.store (0.0f);
}

void VelvetFuzzAudioProcessor::releaseResources()
{
    if (oversampling != nullptr)
        oversampling->reset();
}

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

    if (parameters.getRawParameterValue (Param::bypass)->load() > 0.5f)
    {
        float peak = 0.0f;
        for (int ch = 0; ch < channels; ++ch)
            peak = juce::jmax (peak, buffer.getMagnitude (ch, 0, samples));
        meterLevel.store (peak);
        return;
    }

    const float fuzzTarget = parameters.getRawParameterValue (Param::fuzz)->load();
    const float distortionTarget = parameters.getRawParameterValue (Param::distortion)->load();
    const float inputDb = parameters.getRawParameterValue (Param::inputGain)->load();
    const float outputDb = parameters.getRawParameterValue (Param::output)->load();
    const float bassDb = parameters.getRawParameterValue (Param::bass)->load();
    const float trebleDb = parameters.getRawParameterValue (Param::treble)->load();
    const float presenceDb = parameters.getRawParameterValue (Param::presence)->load();
    const int cab = juce::roundToInt (parameters.getRawParameterValue (Param::cabinet)->load());

    inputGainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (inputDb));
    outputGainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (outputDb));
    fuzzSmoothed.setTargetValue (fuzzTarget);
    distortionSmoothed.setTargetValue (distortionTarget);

    // Update tone and cabinet filters once per block.
    const float hpFrequency = cab == 0 ? 48.0f : (cab == 1 ? 62.0f : 72.0f);
    const float lpFrequency = cab == 0 ? 2350.0f : (cab == 1 ? 3900.0f : 6100.0f);
    for (int ch = 0; ch < channels; ++ch)
    {
        bassFilters[(size_t) ch].coefficients = juce::dsp::IIR::Coefficients<float>::makeLowShelf (
            currentSampleRate, 125.0f, 0.707f, juce::Decibels::decibelsToGain (bassDb));
        trebleFilters[(size_t) ch].coefficients = juce::dsp::IIR::Coefficients<float>::makeHighShelf (
            currentSampleRate, 4200.0f, 0.707f, juce::Decibels::decibelsToGain (trebleDb));
        presenceFilters[(size_t) ch].coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter (
            currentSampleRate, 2800.0f, 0.8f, juce::Decibels::decibelsToGain (presenceDb));
        cabinetHighPass[(size_t) ch].coefficients =
            juce::dsp::IIR::Coefficients<float>::makeHighPass (currentSampleRate, hpFrequency, 0.707f);
        cabinetLowPass[(size_t) ch].coefficients =
            juce::dsp::IIR::Coefficients<float>::makeLowPass (currentSampleRate, lpFrequency, 0.707f);
    }

    // Oversample the nonlinear section at 4x, then return to the host sample rate.
    juce::dsp::AudioBlock<float> hostBlock (buffer);
    auto highRateBlock = oversampling->processSamplesUp (hostBlock);
    const size_t highRateSamples = highRateBlock.getNumSamples();

    for (size_t ch = 0; ch < highRateBlock.getNumChannels(); ++ch)
    {
        auto* data = highRateBlock.getChannelPointer (ch);
        for (size_t i = 0; i < highRateSamples; ++i)
        {
            const float inputGain = inputGainSmoothed.getNextValue();
            const float fuzz = fuzzSmoothed.getNextValue();
            const float distortion = distortionSmoothed.getNextValue();

            float x = data[i] * inputGain;

            // Stage 1: asymmetric diode-like fuzz; distinctly harder and more compressed.
            if (fuzz > 0.0001f)
            {
                const float fuzzed = fuzzTransfer (x, fuzz);
                x = juce::jmap (fuzz, x, fuzzed);
            }

            // Stage 2: smoother, symmetrical amp/preamp saturation.
            if (distortion > 0.0001f)
                x = ampDistortionTransfer (x, distortion);

            data[i] = x;
        }
    }
    oversampling->processSamplesDown (hostBlock);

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
            float x = data[i];
            x = bass.processSample (x);
            x = treble.processSample (x);
            x = presence.processSample (x);
            x = hp.processSample (x);
            x = lp.processSample (x);
            x *= outputGainSmoothed.getNextValue();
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

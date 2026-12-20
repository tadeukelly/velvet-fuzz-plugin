#pragma once

#include <JuceHeader.h>
#include <array>
#include <memory>

class VelvetFuzzAudioProcessor final : public juce::AudioProcessor
{
public:
    VelvetFuzzAudioProcessor();
    ~VelvetFuzzAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState parameters;
    float getMeterLevel() const noexcept { return meterLevel.load(); }
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    using IIRFilter = juce::dsp::IIR::Filter<float>;
    std::array<IIRFilter, 2> bassFilters, trebleFilters, presenceFilters;
    std::array<IIRFilter, 2> cabinetHighPass, cabinetLowPass;

    // 4x oversampling is used only around the nonlinear stages.
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> inputGainSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outputGainSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> fuzzSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> distortionSmoothed;

    std::atomic<float> meterLevel { 0.0f };
    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetFuzzAudioProcessor)
};

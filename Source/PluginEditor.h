#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include <array>

class VelvetFuzzLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider&) override;
};

class VelvetFuzzAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                             private juce::Timer
{
public:
    explicit VelvetFuzzAudioProcessorEditor (VelvetFuzzAudioProcessor&);
    ~VelvetFuzzAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void setCabinet (int index);
    juce::Rectangle<float> designRect (float x, float y, float w, float h) const;

    VelvetFuzzAudioProcessor& audioProcessor;
    juce::Image panelImage;
    VelvetFuzzLookAndFeel velvetLook;
    // Six original controls plus the new independent Output Volume control.
    std::array<std::unique_ptr<juce::Slider>, 7> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 7> attachments;
    std::atomic<float> displayedMeter { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetFuzzAudioProcessorEditor)
};

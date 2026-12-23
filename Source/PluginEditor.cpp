#include "PluginEditor.h"

namespace
{
    constexpr int panelWidth = 1024;
    constexpr int panelHeight = 1536;
    const std::array<const char*, 6> parameterIDs {
        "GAIN", "FUZZ", "DISTORTION", "BASS", "TREBLE", "PRESENCE"
    };
}

void VelvetFuzzLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                               float sliderPos, float startAngle, float endAngle,
                                               juce::Slider&)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (5.0f);
    const float diameter = juce::jmin (bounds.getWidth(), bounds.getHeight());
    auto knob = bounds.withSizeKeepingCentre (diameter, diameter);
    const auto centre = knob.getCentre();
    const float radius = diameter * 0.5f;

    g.setColour (juce::Colour (0xff120b08).withAlpha (0.9f));
    g.fillEllipse (knob.expanded (2.0f));
    juce::ColourGradient metal (juce::Colour (0xffd5a76a), knob.getX(), knob.getY(),
                                juce::Colour (0xff3a2114), knob.getRight(), knob.getBottom(), false);
    metal.addColour (0.48, juce::Colour (0xff95643a));
    g.setGradientFill (metal);
    g.fillEllipse (knob);
    g.setColour (juce::Colour (0xffe2bd83).withAlpha (0.8f));
    g.drawEllipse (knob.reduced (3.0f), 1.5f);
    g.setColour (juce::Colour (0xff25150d));
    g.drawEllipse (knob.reduced (8.0f), 2.0f);

    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    juce::Path pointer;
    pointer.addRoundedRectangle (-2.5f, -radius + 9.0f, 5.0f, radius * 0.48f, 2.0f);
    g.setColour (juce::Colour (0xffffe0a5));
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
    g.setColour (juce::Colour (0xff1c100a));
    g.fillEllipse (centre.x - 5.0f, centre.y - 5.0f, 10.0f, 10.0f);
}

VelvetFuzzAudioProcessorEditor::VelvetFuzzAudioProcessorEditor (VelvetFuzzAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    panelImage = juce::ImageFileFormat::loadFrom (BinaryData::velvet_fuzz_panel_png,
                                                   BinaryData::velvet_fuzz_panel_pngSize);
    setLookAndFeel (&velvetLook);

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        knobs[i] = std::make_unique<juce::Slider>();
        knobs[i]->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knobs[i]->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        knobs[i]->setRange (0.0, 1.0, 0.001);
        knobs[i]->setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                       juce::MathConstants<float>::pi * 2.75f, true);
        addAndMakeVisible (*knobs[i]);
        attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            audioProcessor.parameters, parameterIDs[i], *knobs[i]);
    }

    setSize (512, 768);
    setResizable (true, true);
    setResizeLimits (410, 615, 768, 1152);
    startTimerHz (30);
}

VelvetFuzzAudioProcessorEditor::~VelvetFuzzAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

juce::Rectangle<float> VelvetFuzzAudioProcessorEditor::designRect (float x, float y, float w, float h) const
{
    const float sx = (float) getWidth() / (float) panelWidth;
    const float sy = (float) getHeight() / (float) panelHeight;
    return { x * sx, y * sy, w * sx, h * sy };
}

void VelvetFuzzAudioProcessorEditor::resized()
{
    // GAIN, FUZZ, DISTORTION on row one; BASS, TREBLE, PRESENCE on row two.
    const std::array<juce::Point<float>, 6> centres {{
        { 256.0f, 500.0f }, { 512.0f, 500.0f }, { 770.0f, 500.0f },
        { 256.0f, 775.0f }, { 512.0f, 775.0f }, { 770.0f, 775.0f }
    }};
    constexpr float diameter = 146.0f;
    for (size_t i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (designRect (centres[i].x - diameter * 0.5f,
                                         centres[i].y - diameter * 0.5f,
                                         diameter, diameter).toNearestInt());
}

void VelvetFuzzAudioProcessorEditor::paint (juce::Graphics& g)
{
    if (panelImage.isValid())
        g.drawImage (panelImage, getLocalBounds().toFloat());
    else
        g.fillAll (juce::Colour (0xff32170e));

    const int selectedCab = juce::roundToInt (audioProcessor.parameters.getRawParameterValue ("CABINET")->load());
    const std::array<juce::Point<float>, 3> ledCentres {{
        { 286.0f, 1004.0f }, { 512.0f, 1004.0f }, { 740.0f, 1004.0f }
    }};
    for (int i = 0; i < 3; ++i)
    {
        auto c = designRect (ledCentres[(size_t) i].x - 12.0f, ledCentres[(size_t) i].y - 12.0f, 24.0f, 24.0f);
        g.setColour (i == selectedCab ? juce::Colour (0xffffb52e) : juce::Colour (0xff411d10));
        g.fillEllipse (c);
        g.setColour (juce::Colour (0xffffdf9a).withAlpha (i == selectedCab ? 0.9f : 0.18f));
        g.drawEllipse (c, 1.5f);
    }

    const bool bypass = audioProcessor.parameters.getRawParameterValue ("BYPASS")->load() > 0.5f;
    auto bypassLed = designRect (488.0f, 1230.0f, 48.0f, 48.0f);
    g.setColour (bypass ? juce::Colour (0xff6b2517) : juce::Colour (0xffff3c19));
    g.fillEllipse (bypassLed);
    g.setColour (juce::Colour (0xffffb47a).withAlpha (0.8f));
    g.drawEllipse (bypassLed, 2.0f);
}

void VelvetFuzzAudioProcessorEditor::mouseDown (const juce::MouseEvent& event)
{
    const auto point = event.position;
    const std::array<juce::Point<float>, 3> cabCentres {{
        { 286.0f, 1080.0f }, { 512.0f, 1080.0f }, { 740.0f, 1080.0f }
    }};
    for (int i = 0; i < 3; ++i)
        if (designRect (cabCentres[(size_t) i].x - 65.0f, cabCentres[(size_t) i].y - 55.0f, 130.0f, 110.0f).contains (point))
        {
            setCabinet (i);
            return;
        }

    if (designRect (405.0f, 1280.0f, 214.0f, 190.0f).contains (point))
    {
        auto* value = audioProcessor.parameters.getRawParameterValue ("BYPASS");
        const bool next = value->load() < 0.5f;
        if (auto* parameter = audioProcessor.parameters.getParameter ("BYPASS"))
            parameter->setValueNotifyingHost (next ? 1.0f : 0.0f);
        repaint();
    }
}

void VelvetFuzzAudioProcessorEditor::setCabinet (int index)
{
    if (auto* parameter = audioProcessor.parameters.getParameter ("CABINET"))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) index));
    repaint();
}

void VelvetFuzzAudioProcessorEditor::timerCallback()
{
    repaint();
}

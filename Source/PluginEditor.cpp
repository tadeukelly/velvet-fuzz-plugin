#include "PluginEditor.h"

namespace
{
    constexpr int panelWidth = 1024;
    constexpr int panelHeight = 1536;
    const std::array<const char*, 7> parameterIDs {
        "FUZZ", "DISTORTION", "GAIN", "BASS", "TREBLE", "PRESENCE", "OUTPUT"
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
    // These hit areas sit directly over the six knobs in the supplied pedal artwork.
    const std::array<juce::Point<float>, 7> centres {{
        { 256.0f, 500.0f }, { 512.0f, 500.0f }, { 770.0f, 500.0f },
        { 256.0f, 775.0f }, { 512.0f, 775.0f }, { 770.0f, 775.0f },
        { 260.0f, 1300.0f }
    }};
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const float diameter = i == 6 ? 116.0f : 146.0f;
        knobs[i]->setBounds (designRect (centres[i].x - diameter * 0.5f,
                                         centres[i].y - diameter * 0.5f,
                                         diameter, diameter).toNearestInt());
    }
}

void VelvetFuzzAudioProcessorEditor::paint (juce::Graphics& g)
{
    if (panelImage.isValid())
        g.drawImage (panelImage, getLocalBounds().toFloat());
    else
        g.fillAll (juce::Colour (0xff32170e));

    // TUBE HEAT: glowing valve tubes behind a weathered ventilation grille.
    // The existing audio meter value drives the glow; a subtle idle glow remains.
    auto tubePanel = designRect (300.0f, 175.0f, 424.0f, 190.0f);
    const float level = juce::jlimit (0.0f, 1.0f, displayedMeter.load());
    const float heat = 0.16f + level * 0.84f;

    g.setColour (juce::Colour (0xff100b08));
    g.fillRoundedRectangle (tubePanel, 15.0f);
    g.setColour (juce::Colour (0xff68402a));
    g.drawRoundedRectangle (tubePanel, 15.0f, 3.0f);

    auto inner = tubePanel.reduced (12.0f, 10.0f);
    g.setColour (juce::Colour (0xff050403));
    g.fillRoundedRectangle (inner, 10.0f);

    juce::ColourGradient cavity (juce::Colour (0xff4a1609), inner.getCentreX(), inner.getY(),
                                 juce::Colour (0xff090605), inner.getCentreX(), inner.getBottom(), false);
    g.setGradientFill (cavity);
    g.fillRoundedRectangle (inner.reduced (3.0f), 8.0f);

    const float tubeW = inner.getWidth() * 0.17f;
    const float tubeH = inner.getHeight() * 0.78f;
    const float tubeY = inner.getY() + inner.getHeight() * 0.08f;
    const std::array<float, 3> tubeCentres {
        inner.getX() + inner.getWidth() * 0.22f,
        inner.getX() + inner.getWidth() * 0.50f,
        inner.getX() + inner.getWidth() * 0.78f
    };

    for (size_t i = 0; i < tubeCentres.size(); ++i)
    {
        const float cx = tubeCentres[i];
        auto tube = juce::Rectangle<float> (cx - tubeW * 0.5f, tubeY, tubeW, tubeH);

        const float haloAlpha = 0.10f + heat * 0.32f;
        juce::ColourGradient halo (juce::Colour (0xffff4b12).withAlpha (haloAlpha),
                                   cx, tube.getCentreY(),
                                   juce::Colour (0xffff2200).withAlpha (0.0f),
                                   cx, tube.getCentreY() + tubeH * 0.72f, true);
        g.setGradientFill (halo);
        g.fillEllipse (tube.expanded (tubeW * 0.72f, tubeH * 0.12f));

        juce::ColourGradient glass (juce::Colour (0xff7a3920).withAlpha (0.72f),
                                    tube.getX(), tube.getY(),
                                    juce::Colour (0xff160b08).withAlpha (0.96f),
                                    tube.getRight(), tube.getBottom(), false);
        glass.addColour (0.42, juce::Colour (0xff35160e).withAlpha (0.88f));
        g.setGradientFill (glass);
        g.fillRoundedRectangle (tube, tubeW * 0.42f);
        g.setColour (juce::Colour (0xffc18a5a).withAlpha (0.72f));
        g.drawRoundedRectangle (tube, tubeW * 0.42f, 1.5f);

        const float coreAlpha = 0.38f + heat * 0.62f;
        auto core = tube.reduced (tubeW * 0.31f, tubeH * 0.20f);
        juce::ColourGradient filamentGlow (juce::Colour (0xffffb02e).withAlpha (coreAlpha),
                                           core.getCentreX(), core.getY(),
                                           juce::Colour (0xffff2c08).withAlpha (coreAlpha * 0.35f),
                                           core.getCentreX(), core.getBottom(), false);
        g.setGradientFill (filamentGlow);
        g.fillRoundedRectangle (core, 4.0f);

        g.setColour (juce::Colour (0xffffe3a0).withAlpha (0.55f + heat * 0.40f));
        for (int filament = -1; filament <= 1; ++filament)
        {
            const float fx = core.getCentreX() + (float) filament * core.getWidth() * 0.27f;
            g.drawLine (fx, core.getY() + 3.0f, fx, core.getBottom() - 3.0f, 1.2f);
        }

        auto socket = juce::Rectangle<float> (cx - tubeW * 0.42f, tube.getBottom() - 3.0f,
                                              tubeW * 0.84f, tubeH * 0.16f);
        g.setColour (juce::Colour (0xff21130d));
        g.fillRoundedRectangle (socket, 3.0f);
        g.setColour (juce::Colour (0xffa66b3c));
        g.drawRoundedRectangle (socket, 3.0f, 1.0f);
    }

    // Horizontal ventilation slats are drawn over the tubes.
    const float slotLeft = inner.getX() + 5.0f;
    const float slotRight = inner.getRight() - 5.0f;
    const float slotTop = inner.getY() + 5.0f;
    const float slotBottom = inner.getBottom() - 5.0f;
    for (int slot = 0; slot < 9; ++slot)
    {
        const float y = juce::jmap ((float) slot, 0.0f, 8.0f, slotTop, slotBottom);
        g.setColour (juce::Colour (0xff050403).withAlpha (0.95f));
        g.drawLine (slotLeft, y + 2.0f, slotRight, y + 2.0f, 5.0f);
        juce::ColourGradient slat (juce::Colour (0xff9a6540), slotLeft, y - 2.0f,
                                   juce::Colour (0xff291912), slotLeft, y + 3.0f, false);
        slat.addColour (0.45, juce::Colour (0xff67432d));
        g.setGradientFill (slat);
        g.drawLine (slotLeft, y - 1.0f, slotRight, y - 1.0f, 3.0f);
    }

    g.setColour (juce::Colour (0xffb17a4b).withAlpha (0.8f));
    g.drawRoundedRectangle (inner, 10.0f, 2.0f);
    for (float x : { inner.getX() + 9.0f, inner.getRight() - 9.0f })
        for (float y : { inner.getY() + 9.0f, inner.getBottom() - 9.0f })
        {
            g.setColour (juce::Colour (0xff1a100b));
            g.fillEllipse (x - 3.0f, y - 3.0f, 6.0f, 6.0f);
            g.setColour (juce::Colour (0xffbd8a5b));
            g.drawLine (x - 2.0f, y, x + 2.0f, y, 0.8f);
        }

    // New Output Volume label in the free lower-left area of the pedal artwork.
    g.setColour (juce::Colour (0xffffd39a));
    g.setFont (juce::Font (juce::FontOptions (22.0f, juce::Font::bold)));
    g.drawFittedText ("OUTPUT", designRect (174.0f, 1380.0f, 172.0f, 36.0f).toNearestInt(),
                      juce::Justification::centred, 1);

    // Cabinet status LEDs: Dark, Vintage, Bright.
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
    displayedMeter.store (audioProcessor.getMeterLevel());
    repaint();
}

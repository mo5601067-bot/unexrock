#include "PluginEditor.h"

//==============================================================================
void NuclearLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                           float startAngle, float endAngle, juce::Slider& s)
{
    const bool big = (bool) s.getProperties()["big"];
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (big ? 6.0f : 4.0f);
    const float r = std::min (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    // cyan -> toxic green -> red as the knob goes nuclear
    const auto accent = big ? juce::Colour::fromHSV (0.52f * (1.0f - pos), 0.9f, 1.0f, 1.0f)
                            : juce::Colour (0xff7affc8);

    g.setColour (juce::Colour (0xdd0c0a16));
    g.fillEllipse (c.x - r * 0.78f, c.y - r * 0.78f, r * 1.56f, r * 1.56f);

    const float thick = big ? 9.0f : 4.0f, ar = r - thick * 0.5f;
    juce::Path track, value;
    track.addCentredArc (c.x, c.y, ar, ar, 0.0f, startAngle, endAngle, true);
    value.addCentredArc (c.x, c.y, ar, ar, 0.0f, startAngle, angle, true);
    g.setColour (juce::Colour (0xff2a2438));
    g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    if (big) { g.setColour (accent.withAlpha (0.25f)); g.strokePath (value, juce::PathStrokeType (thick + 8.0f)); }
    g.setColour (accent);
    g.strokePath (value, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

    const float pr = r * 0.78f;
    g.setColour (juce::Colours::white);
    g.drawLine (c.x + std::sin (angle) * pr * 0.3f, c.y - std::cos (angle) * pr * 0.3f,
                c.x + std::sin (angle) * pr * 0.95f, c.y - std::cos (angle) * pr * 0.95f, big ? 5.0f : 3.0f);
}

//==============================================================================
UnexrockEditor::UnexrockEditor (UnexrockProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setSize (760, 520);
    nuclearParam = proc.apvts.getRawParameterValue ("nuclear");

    const char* ids[9]   = { "nuclear", "tune", "decay", "glide", "punch", "punchTime", "tone", "sub", "level" };
    const char* names[9] = { "NUCLEAR", "TUNE", "DECAY", "GLIDE", "PUNCH", "P.TIME", "TONE", "SUB", "LEVEL" };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
        k.slider.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
        k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        k.slider.getProperties().set ("big", i == 0);
        k.slider.setLookAndFeel (&laf);
        addAndMakeVisible (k.slider);

        k.label.setText (names[i], juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        k.label.setColour (juce::Label::textColourId, juce::Colour (0xffd8d0ff));
        k.label.setFont (juce::Font (juce::FontOptions (i == 0 ? 20.0f : 12.0f, juce::Font::bold)));
        addAndMakeVisible (k.label);

        k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids[i], k.slider);
    }

    const auto& presets = unex::getPresets();
    for (size_t i = 0; i < presets.size(); ++i) presetBox.addItem (presets[i].name, (int) i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedItemIndex()); };
    addAndMakeVisible (presetBox);

    startTimerHz (30);
}

UnexrockEditor::~UnexrockEditor()
{
    stopTimer();
    for (auto& k : knobs) k.slider.setLookAndFeel (nullptr);
}

void UnexrockEditor::resized()
{
    const int w = getWidth(), h = getHeight();
    presetBox.setBounds ((w - 240) / 2, 14, 240, 28);

    auto place = [] (Knob& k, int x, int y, int size)
    {
        k.label.setBounds (x, y, size, 16);
        k.slider.setBounds (x, y + 16, size, size + 8);
    };
    for (int i = 0; i < 4; ++i)
    {
        place (knobs[(size_t) (1 + i)], 18, 62 + i * 108, 92);
        place (knobs[(size_t) (5 + i)], w - 110, 62 + i * 108, 92);
    }
    knobs[0].label.setBounds ((w - 220) / 2, h - 272, 220, 26);
    knobs[0].slider.setBounds ((w - 220) / 2, h - 246, 220, 240);
}

void UnexrockEditor::timerCallback()
{
    time += 1.0f / 30.0f;
    const float n = nuclearParam->load();
    const float target = juce::jlimit (0.0f, 1.0f, (n - 0.45f) / 0.5f);   // girl -> zombie between 45 % and 95 %
    zombieShown += (target - zombieShown) * 0.18f;
    repaint();
}

void UnexrockEditor::paint (juce::Graphics& g)
{
    const int w = getWidth(), h = getHeight();
    const float n = nuclearParam->load(), z = zombieShown;

    // background: night purple -> toxic green / blood red as it goes nuclear
    juce::ColourGradient grad (juce::Colour (0xff1a0d33).interpolatedWith (juce::Colour (0xff0d2a12), z), 0.0f, 0.0f,
                               juce::Colour (0xff06050e).interpolatedWith (juce::Colour (0xff340808), n), 0.0f, (float) h, false);
    g.setGradientFill (grad);
    g.fillAll();

    // radiation pulse rings behind the character
    if (n > 0.3f)
    {
        const float phase = std::fmod (time * (0.5f + n), 1.0f);
        for (int i = 0; i < 3; ++i)
        {
            const float p = std::fmod (phase + (float) i / 3.0f, 1.0f);
            const float rr = 80.0f + p * 260.0f;
            g.setColour (juce::Colour::fromHSV (0.28f * (1.0f - n * 0.6f), 0.9f, 1.0f, (1.0f - p) * 0.22f * n));
            g.drawEllipse ((float) w * 0.5f - rr, 230.0f - rr, rr * 2.0f, rr * 2.0f, 3.0f);
        }
    }

    // pixel character (128x128 scaled 4x, nearest neighbour), shakes when very nuclear
    art.render (frameImg, z, time, rng);
    const int scale = 4, size = PixelArt::N * scale;
    const float shake = std::max (0.0f, (n - 0.8f) / 0.2f) * 6.0f;
    const int ox = (w - size) / 2 + (int) (shake * (rng.nextFloat() - 0.5f)) ;
    const int oy = 6 + (int) (std::sin (time * 3.0f) * 3.0f) + (int) (shake * (rng.nextFloat() - 0.5f));
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
    g.drawImage (frameImg, ox, oy, size, size, 0, 0, PixelArt::N, PixelArt::N);

    // scanlines + vignette
    g.setColour (juce::Colours::black.withAlpha (0.16f));
    for (int y = 0; y < h; y += 3) g.fillRect (0, y, w, 1);
    juce::ColourGradient vig (juce::Colours::transparentBlack, (float) w * 0.5f, (float) h * 0.45f,
                              juce::Colours::black.withAlpha (0.7f), 0.0f, 0.0f, true);
    g.setGradientFill (vig);
    g.fillAll();

    // control panels (readability over the artwork)
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (10.0f, 56.0f, 108.0f, 440.0f, 10.0f);
    g.fillRoundedRectangle ((float) w - 118.0f, 56.0f, 108.0f, 440.0f, 10.0f);
    g.fillRoundedRectangle ((float) (w - 240) / 2.0f, (float) h - 276.0f, 240.0f, 270.0f, 16.0f);

    // title
    g.setColour (juce::Colour::fromHSV (0.52f * (1.0f - n), 0.8f, 1.0f, 1.0f));
    g.setFont (juce::Font (juce::FontOptions (28.0f, juce::Font::bold)));
    g.drawText ("unexrock", 14, 8, 200, 30, juce::Justification::centredLeft);
    g.setColour (juce::Colours::white.withAlpha (0.75f));
    g.setFont (juce::Font (juce::FontOptions (13.0f)));
    g.drawText ("@prodbyunexx", 16, 34, 200, 16, juce::Justification::centredLeft);
}

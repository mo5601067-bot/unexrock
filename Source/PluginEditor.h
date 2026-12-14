#pragma once
#include "PluginProcessor.h"
#include "PixelArt.h"

class NuclearLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override;
};

class UnexrockEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit UnexrockEditor (UnexrockProcessor&);
    ~UnexrockEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    UnexrockProcessor& proc;
    PixelArt art;
    juce::Image frameImg { juce::Image::ARGB, PixelArt::N, PixelArt::N, true };
    juce::Random rng;
    NuclearLookAndFeel laf;
    std::array<Knob, 9> knobs;   // 0 = NUCLEAR (big), 1-4 left column, 5-8 right column
    juce::ComboBox presetBox;
    juce::Label nuclearTitle;
    std::atomic<float>* nuclearParam = nullptr;
    float zombieShown = 0.0f, time = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UnexrockEditor)
};

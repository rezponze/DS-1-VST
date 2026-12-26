#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

// Knobs are drawn by the editor (rotated cut-outs of the skin), so the
// sliders themselves are invisible hit areas.
class InvisibleKnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float,
                           juce::Slider&) override {}
};

class Footswitch : public juce::ToggleButton
{
public:
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

class TangerineDSEditor : public juce::AudioProcessorEditor
{
public:
    explicit TangerineDSEditor (TangerineDSProcessor&);
    ~TangerineDSEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct KnobSpot
    {
        juce::Slider* slider;
        juce::Point<float> centre; // in skin pixels
        float radius;              // rotating cap radius, skin pixels
    };

    float scale() const { return (float) getWidth() / (float) skin.getWidth(); }
    void drawKnob (juce::Graphics&, const KnobSpot&) const;

    juce::Image skin, background;
    InvisibleKnobLookAndFeel lnf;

    juce::Slider level, tone, dist;
    Footswitch footswitch;
    std::array<KnobSpot, 3> knobs;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SA> levelAtt, toneAtt, distAtt;
    std::unique_ptr<BA> footAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TangerineDSEditor)
};

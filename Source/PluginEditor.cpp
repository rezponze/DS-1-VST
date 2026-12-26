#include "PluginEditor.h"
#if TANGERINE_PHOTO_SKIN
 #include "BinaryData.h"
#endif

namespace
{
// Skin layout, in skin pixels (840 x 1500). Shared by the drawn and photo skins.
const juce::Point<float> kLedCentre { 420.0f, 82.0f };
constexpr float kLedRadius = 9.0f;
const juce::Rectangle<float> kPadArea { 68.0f, 905.0f, 704.0f, 465.0f };

constexpr float kRotationRange = juce::MathConstants<float>::pi * (280.0f / 180.0f); // ±140°
constexpr float kDefaultScale = 0.42f;

#if ! TANGERINE_PHOTO_SKIN
juce::Rectangle<float> circle (juce::Point<float> centre, float radius)
{
    return juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre);
}

// Knob at noon. The pointer is only drawn on the top layer: the static
// background must not show one outside the disc that rotates.
void drawSkinKnob (juce::Graphics& g, juce::Point<float> c, float r, bool withPointer)
{
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.fillEllipse (circle (c, r * 1.1f).translated (0.0f, r * 0.08f));
    g.setColour (juce::Colour (0xff101010));
    g.fillEllipse (circle (c, r * 1.08f));
    g.setColour (juce::Colour (0xff262626));
    g.fillEllipse (circle (c, r * 0.94f));

    for (int i = 0; i < 24; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / 24.0f;
        g.setColour (juce::Colour (0xff080808));
        g.drawLine ({ c.getPointOnCircumference (r * 0.8f, a),
                      c.getPointOnCircumference (r * 0.94f, a) }, 3.0f);
    }

    g.setColour (juce::Colour (0xff3a3a3a));
    g.fillEllipse (circle (c, r * 0.66f));

    if (withPointer)
    {
        g.setColour (juce::Colours::white);
        g.fillRoundedRectangle (c.x - 5.0f, c.y - r * 0.94f, 10.0f, r * 0.6f, 4.0f);
    }
}

juce::Image drawSkin (bool withPointers)
{
    juce::Image image (juce::Image::ARGB, 840, 1500, true);
    juce::Graphics g (image);
    const juce::Colour orange (0xffef7d1a), ink (0xff1b1b1b);

    g.fillAll (juce::Colour (0xff222222));
    const juce::Rectangle<float> box (30.0f, 14.0f, 780.0f, 1472.0f);
    g.setGradientFill ({ orange.brighter (0.15f), box.getTopLeft(),
                         orange.darker (0.15f), box.getBottomRight(), false });
    g.fillRoundedRectangle (box, 36.0f);
    g.setColour (orange.darker (0.35f));
    g.drawRoundedRectangle (box, 36.0f, 4.0f);

    drawSkinKnob (g, { 222.0f, 182.0f }, 98.0f, withPointers);
    drawSkinKnob (g, { 422.0f, 316.0f }, 78.0f, withPointers);
    drawSkinKnob (g, { 614.0f, 182.0f }, 98.0f, withPointers);

    auto text = [&g] (const char* t, float size, float cx, float cy)
    {
        g.setFont (juce::FontOptions (size, juce::Font::bold));
        g.drawText (t, juce::Rectangle<float> (600.0f, size * 1.3f).withCentre ({ cx, cy }),
                    juce::Justification::centred);
    };
    g.setColour (ink);
    text ("ON", 28.0f, 420.0f, 48.0f);
    text ("TONE", 40.0f, 222.0f, 330.0f);
    text ("LEVEL", 40.0f, 422.0f, 436.0f);
    text ("DIST", 40.0f, 614.0f, 330.0f);
    g.fillEllipse (circle (kLedCentre, kLedRadius * 1.6f));

    const juce::Rectangle<float> plate (68.0f, 610.0f, 704.0f, 170.0f);
    g.fillRoundedRectangle (plate, 12.0f);
    g.setColour (orange);
    text ("TANGERINE DS", 78.0f, 420.0f, 672.0f);
    text ("DISTORTION", 34.0f, 420.0f, 740.0f);

    g.setColour (ink);
    g.fillRoundedRectangle (kPadArea, 18.0f);
    g.setColour (juce::Colour (0xff303030));
    for (float y = kPadArea.getY() + 45.0f; y < kPadArea.getBottom() - 30.0f; y += 42.0f)
        g.fillRoundedRectangle (kPadArea.getX() + 40.0f, y, kPadArea.getWidth() - 80.0f, 10.0f, 5.0f);

    return image;
}
#endif
}

//==============================================================================
void Footswitch::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    // The pad is part of the skin image; just give press/hover feedback.
    auto b = getLocalBounds().toFloat();
    if (down)
    {
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillRoundedRectangle (b, 6.0f);
    }
    else if (highlighted)
    {
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.fillRoundedRectangle (b, 6.0f);
    }
}

//==============================================================================
TangerineDSEditor::TangerineDSEditor (TangerineDSProcessor& p)
    : AudioProcessorEditor (&p)
{
#if TANGERINE_PHOTO_SKIN
    skin = juce::ImageCache::getFromMemory (BinaryData::pedal_jpg, BinaryData::pedal_jpgSize);

    // Static background: same photo with the outer part of the TONE/DIST pointer
    // marks (which sits outside the rotating disc) cloned over with the knob skirt.
    background = skin.createCopy();
    {
        const juce::Image::BitmapData px (background, juce::Image::BitmapData::readWrite);
        for (int tickX : { 220, 610 })
            for (int y = 66; y <= 86; ++y)
                for (int x = tickX - 11; x <= tickX + 11; ++x)
                {
                    const auto l = px.getPixelColour (x - 24, y);
                    const auto r = px.getPixelColour (x + 24, y);
                    px.setPixelColour (x, y, l.interpolatedWith (r, 0.5f));
                }
    }
#else
    skin = drawSkin (true);
    background = drawSkin (false);
#endif

    knobs = { KnobSpot { &tone,  { 222.0f, 182.0f }, 98.0f },
              KnobSpot { &level, { 422.0f, 316.0f },  78.0f },
              KnobSpot { &dist,  { 614.0f, 182.0f }, 98.0f } };

    for (auto& k : knobs)
    {
        auto* s = k.slider;
        s->setLookAndFeel (&lnf);
        s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s->setRotaryParameters (-kRotationRange * 0.5f, kRotationRange * 0.5f, true);
        s->setDoubleClickReturnValue (true, 5.0);
        s->setPopupDisplayEnabled (true, true, this);
        s->onValueChange = [this] { repaint(); };
        addAndMakeVisible (*s);
    }

    levelAtt = std::make_unique<SA> (p.apvts, "level", level);
    toneAtt  = std::make_unique<SA> (p.apvts, "tone",  tone);
    distAtt  = std::make_unique<SA> (p.apvts, "dist",  dist);

    footswitch.setClickingTogglesState (true);
    footswitch.onStateChange = [this] { repaint(); };
    addAndMakeVisible (footswitch);
    footAtt = std::make_unique<BA> (p.apvts, "on", footswitch);

    const int w = skin.getWidth(), h = skin.getHeight();
    setResizable (true, true);
    setResizeLimits (w / 4, h / 4, w, h);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) w / (double) h);
    setSize (juce::roundToInt ((float) w * kDefaultScale), juce::roundToInt ((float) h * kDefaultScale));
}

TangerineDSEditor::~TangerineDSEditor()
{
    for (auto* s : { &level, &tone, &dist })
        s->setLookAndFeel (nullptr);
}

void TangerineDSEditor::drawKnob (juce::Graphics& g, const KnobSpot& k) const
{
    // The skin shows every knob at noon (value 5). Rotate a circular cut-out of
    // the knob cap around its centre to show the current value.
    const auto range = k.slider->getRange();
    const float norm = (float) ((k.slider->getValue() - range.getStart()) / range.getLength());
    const float angle = (norm - 0.5f) * kRotationRange;

    juce::Graphics::ScopedSaveState state (g);
    juce::Path disc;
    disc.addEllipse (juce::Rectangle<float> (k.radius * 2.0f, k.radius * 2.0f).withCentre (k.centre));
    g.reduceClipRegion (disc);
    g.drawImageTransformed (skin, juce::AffineTransform::rotation (angle, k.centre.x, k.centre.y));
}

void TangerineDSEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::white);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

    juce::Graphics::ScopedSaveState state (g);
    g.addTransform (juce::AffineTransform::scale (scale()));

    g.drawImageAt (background, 0, 0);

    for (const auto& k : knobs)
        drawKnob (g, k);

    // CHECK LED
    const auto led = juce::Rectangle<float> (kLedRadius * 2.0f, kLedRadius * 2.0f).withCentre (kLedCentre);
    if (footswitch.getToggleState())
    {
        juce::ColourGradient glow (juce::Colour (0xccff3020), kLedCentre.x, kLedCentre.y,
                                   juce::Colour (0x00ff3020), kLedCentre.x + kLedRadius * 3.5f, kLedCentre.y, true);
        g.setGradientFill (glow);
        g.fillEllipse (led.expanded (kLedRadius * 2.5f));
        g.setColour (juce::Colour (0xffff4030));
        g.fillEllipse (led.reduced (1.5f));
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.fillEllipse (led.reduced (5.0f).translated (-1.5f, -1.5f));
    }
    else
    {
        g.setColour (juce::Colour (0xff3a0806));
        g.fillEllipse (led.reduced (1.5f));
    }
}

void TangerineDSEditor::resized()
{
    const float s = scale();
    for (const auto& k : knobs)
        k.slider->setBounds ((juce::Rectangle<float> (k.radius * 2.2f, k.radius * 2.2f)
                                  .withCentre (k.centre) * s).toNearestInt());

    footswitch.setBounds ((kPadArea * s).toNearestInt());
}

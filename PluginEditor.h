#pragma once
#include "PluginProcessor.h"

namespace Look
{
    inline const juce::Colour panel (0xff0f0f12);
    inline const juce::Colour line  (0xff26262d);
    inline const juce::Colour text  (0xffc3c7cf);
    inline const juce::Colour dim   (0xff6a6f78);
    inline const juce::Colour acid  (0xffb6ff00);   // toxic green
    inline const juce::Colour blood (0xffff4332);
}

inline juce::Font mono (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h,
                                          bold ? juce::Font::bold : juce::Font::plain));
}

//==============================================================================================
class UndergroundLookAndFeel : public juce::LookAndFeel_V4
{
public:
    UndergroundLookAndFeel()
    {
        using namespace juce;
        setColour (TextButton::buttonColourId, Colour (0xff17171c));
        setColour (TextButton::textColourOffId, Look::text);
        setColour (TextButton::textColourOnId, Look::acid);
        setColour (Slider::textBoxTextColourId, Look::text);
        setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour (Label::textColourId, Look::text);
        setColour (PopupMenu::backgroundColourId, Colour (0xff0c0c0f));
        setColour (PopupMenu::textColourId, Look::text);
        setColour (PopupMenu::highlightedBackgroundColourId, Look::acid.withAlpha (0.18f));
        setColour (PopupMenu::highlightedTextColourId, Look::acid);
        setColour (TextEditor::backgroundColourId, Colour (0xff070709));
        setColour (TextEditor::textColourId, Look::text);
        setColour (TextEditor::outlineColourId, Look::line);
        setColour (TextEditor::focusedOutlineColourId, Look::acid.withAlpha (0.7f));
        setColour (TextEditor::highlightColourId, Look::acid.withAlpha (0.3f));
        setColour (TextEditor::highlightedTextColourId, Colours::white);
        setColour (CaretComponent::caretColourId, Look::acid);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override { return mono (12.0f, true); }
    juce::Font getPopupMenuFont() override { return mono (13.0f); }
    juce::Font getLabelFont (juce::Label&) override { return mono (11.0f); }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg,
                               bool hl, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool flat = (bool) b.getProperties().getWithDefault ("flat", false);

        auto c = bg;
        if (down)    c = c.brighter (0.25f);
        else if (hl) c = c.brighter (0.12f);

        if (flat)
        {
            if (hl || down) { g.setColour (Look::acid.withAlpha (0.10f)); g.fillRoundedRectangle (r, 3.0f); }
            return;
        }
        g.setColour (c);
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (hl ? Look::acid.withAlpha (0.5f) : juce::Colour (0xff34343c));
        g.drawRoundedRectangle (r, 2.0f, 1.0f);
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool) override
    {
        auto r = b.getLocalBounds().toFloat();
        auto led = juce::Rectangle<float> (r.getX() + 4.0f, r.getCentreY() - 5.0f, 10.0f, 10.0f);
        const bool on = b.getToggleState();

        if (on)
        {
            g.setColour (Look::acid.withAlpha (0.22f));
            g.fillRoundedRectangle (led.expanded (3.0f), 3.0f);
        }
        g.setColour (on ? Look::acid : juce::Colour (0xff2a2a31));
        g.fillRoundedRectangle (led, 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawRoundedRectangle (led, 2.0f, 1.0f);

        g.setColour (on ? Look::text : Look::dim);
        g.setFont (mono (12.0f, true));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (22.0f), juce::Justification::centredLeft, false);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (7.0f);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float ang = startAngle + pos * (endAngle - startAngle);

        // body
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff26262c), c.x, c.y - r, juce::Colour (0xff101013), c.x, c.y + r, false));
        g.fillEllipse (c.x - r * 0.68f, c.y - r * 0.68f, r * 1.36f, r * 1.36f);
        g.setColour (juce::Colour (0xff000000).withAlpha (0.7f));
        g.drawEllipse (c.x - r * 0.68f, c.y - r * 0.68f, r * 1.36f, r * 1.36f, 1.2f);

        // ring
        juce::Path track, value;
        track.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, endAngle, true);
        value.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, ang, true);
        g.setColour (juce::Colour (0xff25252b));
        g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        g.setColour (Look::acid.withAlpha (0.25f));
        g.strokePath (value, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        g.setColour (Look::acid);
        g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

        // pointer
        juce::Path p;
        p.addRectangle (-1.3f, -r * 0.64f, 2.6f, r * 0.34f);
        g.setColour (juce::Colours::white);
        g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
    }
};

//==============================================================================================
class WaveDisplay : public juce::Component, private juce::ChangeListener
{
public:
    explicit WaveDisplay (CatacombProcessor& p)
        : proc (p), cache (8), thumb (512, p.formatManager, cache)
    {
        thumb.addChangeListener (this);
    }
    ~WaveDisplay() override { thumb.removeChangeListener (this); }

    void setFile (const juce::File& f)
    {
        if (f.existsAsFile()) thumb.setSource (new juce::FileInputSource (f));
        else                  thumb.clear();
        repaint();
    }

    static juce::String fmt (double s)
    {
        const int m = (int) (s / 60.0);
        return juce::String::formatted ("%d:%04.1f", m, s - m * 60.0);
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        const int w = getWidth(), h = getHeight();

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0b140d), 0, 0, juce::Colour (0xff040605), 0, (float) h, false));
        g.fillRoundedRectangle (b, 3.0f);

        // grid
        g.setColour (Look::acid.withAlpha (0.05f));
        for (int i = 1; i < 16; ++i)
            g.drawVerticalLine (juce::roundToInt (w * i / 16.0f), 0.0f, (float) h);
        for (int i = 1; i < 4; ++i)
            g.drawHorizontalLine (juce::roundToInt (h * i / 4.0f), 0.0f, (float) w);

        const double len = proc.getLengthSeconds();
        if (len > 0.0 && thumb.getTotalLength() > 0.0)
        {
            const auto area = getLocalBounds().reduced (4, 14);
            g.setColour (Look::acid.withAlpha (0.85f));
            thumb.drawChannels (g, area, 0.0, thumb.getTotalLength(), 1.0f);

            const float px = (float) (proc.getPositionSeconds() / len) * (float) w;
            g.setColour (Look::acid.withAlpha (0.07f));
            g.fillRect (0.0f, 0.0f, px, (float) h);
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.drawVerticalLine (juce::roundToInt (px), 0.0f, (float) h);

            g.setColour (Look::text.withAlpha (0.8f));
            g.setFont (mono (11.0f, true));
            g.drawText (fmt (proc.getPositionSeconds()) + " / " + fmt (len), getLocalBounds().reduced (8, 4),
                        juce::Justification::bottomRight, false);
        }
        else
        {
            g.setColour (Look::dim);
            g.setFont (mono (13.0f, true).withExtraKerningFactor (0.2f));
            g.drawText ("NO SIGNAL", getLocalBounds().withTrimmedBottom (18), juce::Justification::centred, false);
            g.setFont (mono (11.0f));
            g.drawText ("drop an audio file here or rip a link below", getLocalBounds().withTrimmedTop (22),
                        juce::Justification::centred, false);
        }

        // scanlines
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        for (int y = 0; y < h; y += 3)
            g.drawHorizontalLine (y, 0.0f, (float) w);

        g.setColour (Look::line);
        g.drawRoundedRectangle (b.reduced (0.5f), 3.0f, 1.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override { seek (e); }
    void mouseDrag (const juce::MouseEvent& e) override { seek (e); }

private:
    void seek (const juce::MouseEvent& e)
    {
        const double len = proc.getLengthSeconds();
        if (len > 0.0)
            proc.setPositionSeconds (juce::jlimit (0.0, len, (double) e.x / (double) getWidth() * len));
    }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }

    CatacombProcessor& proc;
    juce::AudioThumbnailCache cache;
    juce::AudioThumbnail thumb;
};

//==============================================================================================
class CatacombEditor : public juce::AudioProcessorEditor,
                       public juce::FileDragAndDropTarget,
                       private juce::Timer
{
public:
    explicit CatacombEditor (CatacombProcessor&);
    ~CatacombEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void timerCallback() override;
    void drawPanel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title);
    void drawMeter (juce::Graphics&, juce::Rectangle<float>, float level);
    juce::Array<juce::File> library() const;
    void stepTrack (int dir);
    void showLibraryMenu();
    void startRip();

    CatacombProcessor& proc;
    UndergroundLookAndFeel lnf;
    WaveDisplay wave;

    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, nameBtn, playBtn { "PLAY" }, stopBtn { "STOP" },
                     loadBtn { "LOAD..." }, folderBtn { "RIPS DIR" }, ripBtn { "RIP LINK" };
    juce::ToggleButton loopBtn { "LOOP" }, syncBtn { "SYNC" };
    juce::TextEditor urlBox;
    juce::Slider knobs[4];
    std::unique_ptr<SliderAtt> knobAtt[4];
    std::unique_ptr<ButtonAtt> loopAtt, syncAtt;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Image noise;
    juce::String lastPath, statusMsg { "READY" }, toolsInfo;
    Ripper::State statusState = Ripper::State::idle;
    float ripProgress = 0.0f, meterTrack = 0.0f, meterOut = 0.0f;
    int tick = 0;

    static constexpr int rowKnobX = 400, rowKnobY = 344, knobW = 74, knobH = 112;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CatacombEditor)
};

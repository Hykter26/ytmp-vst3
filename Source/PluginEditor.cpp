#include "PluginEditor.h"

CatacombEditor::CatacombEditor (CatacombProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p), wave (p)
{
    setLookAndFeel (&lnf);
    setSize (760, 480);

    // grain overlay tile
    noise = juce::Image (juce::Image::ARGB, 128, 128, true);
    juce::Random rnd (1337);
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x)
        {
            auto v = (juce::uint8) rnd.nextInt (256);
            noise.setPixelAt (x, y, juce::Colour::fromRGBA (v, v, v, (juce::uint8) rnd.nextInt (20)));
        }

    for (auto* b : { &prevBtn, &nextBtn, &nameBtn, &playBtn, &stopBtn, &loadBtn, &folderBtn, &ripBtn })
        addAndMakeVisible (*b);
    addAndMakeVisible (wave);
    addAndMakeVisible (loopBtn);
    addAndMakeVisible (syncBtn);
    addAndMakeVisible (urlBox);

    for (auto* b : { &prevBtn, &nextBtn, &nameBtn })
        b->getProperties().set ("flat", true);
    nameBtn.setColour (juce::TextButton::textColourOffId, Look::acid);
    prevBtn.setColour (juce::TextButton::textColourOffId, Look::text);
    nextBtn.setColour (juce::TextButton::textColourOffId, Look::text);
    ripBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2a0e0b));
    ripBtn.setColour (juce::TextButton::textColourOffId, Look::blood);
    nameBtn.setButtonText ("- NO TRACK LOADED -");

    prevBtn.onClick   = [this] { stepTrack (-1); };
    nextBtn.onClick   = [this] { stepTrack (1); };
    nameBtn.onClick   = [this] { showLibraryMenu(); };
    playBtn.onClick   = [this] { if (proc.isPlaying()) proc.pause(); else proc.play(); };
    stopBtn.onClick   = [this] { proc.stopAndRewind(); };
    folderBtn.onClick = [this] { CatacombPaths::rips().revealToUser(); };
    ripBtn.onClick    = [this] { startRip(); };
    loadBtn.onClick   = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Load audio", CatacombPaths::rips(),
                                                       "*.mp3;*.wav;*.m4a;*.aac;*.flac;*.ogg;*.aiff");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  auto f = fc.getResult();
                                  if (f.existsAsFile())
                                      proc.requestLoad (f);
                              });
    };

    urlBox.setFont (mono (13.0f));
    urlBox.setTextToShowWhenEmpty ("paste a youtube link...", Look::dim);
    urlBox.setIndents (8, 6);
    urlBox.onReturnKey = [this] { startRip(); };

    const char* ids[4] = { "piano", "track", "lowpass", "highpass" };
    for (int i = 0; i < 4; ++i)
    {
        auto& s = knobs[i];
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 16);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        addAndMakeVisible (s);
        knobAtt[i] = std::make_unique<SliderAtt> (proc.apvts, ids[i], s);
    }
    loopAtt = std::make_unique<ButtonAtt> (proc.apvts, "loop", loopBtn);
    syncAtt = std::make_unique<ButtonAtt> (proc.apvts, "sync", syncBtn);

    startTimerHz (30);
    timerCallback();
}

CatacombEditor::~CatacombEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================================
void CatacombEditor::resized()
{
    prevBtn.setBounds (262, 16, 26, 24);
    nameBtn.setBounds (290, 16, 320, 24);
    nextBtn.setBounds (612, 16, 26, 24);

    wave.setBounds (16, 60, 728, 196);

    playBtn.setBounds (16, 266, 76, 28);
    stopBtn.setBounds (96, 266, 64, 28);
    loopBtn.setBounds (172, 266, 70, 28);
    syncBtn.setBounds (246, 266, 70, 28);
    loadBtn.setBounds (580, 266, 78, 28);
    folderBtn.setBounds (662, 266, 82, 28);

    urlBox.setBounds (28, 336, 340, 28);
    ripBtn.setBounds (28, 372, 130, 28);

    for (int i = 0; i < 4; ++i)
        knobs[i].setBounds (rowKnobX + i * knobW, rowKnobY, knobW, knobH);
}

void CatacombEditor::drawPanel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
{
    g.setColour (Look::panel);
    g.fillRoundedRectangle (r.toFloat(), 3.0f);
    g.setColour (Look::line);
    g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 3.0f, 1.0f);
    g.setColour (Look::acid);
    g.fillRect (r.getX() + 8, r.getY() + 8, 4, 4);
    g.setColour (Look::dim);
    g.setFont (mono (10.0f, true).withExtraKerningFactor (0.15f));
    g.drawText (title, r.getX() + 18, r.getY() + 3, 240, 14, juce::Justification::centredLeft, false);
    g.setColour (Look::line);
    g.drawHorizontalLine (r.getY() + 20, (float) r.getX() + 1.0f, (float) r.getRight() - 1.0f);
}

void CatacombEditor::drawMeter (juce::Graphics& g, juce::Rectangle<float> r, float level)
{
    g.setColour (juce::Colour (0xff060608));
    g.fillRect (r);
    const float db = juce::Decibels::gainToDecibels (level, -60.0f);
    const float norm = juce::jlimit (0.0f, 1.0f, juce::jmap (db, -60.0f, 0.0f, 0.0f, 1.0f));
    const int segs = 20;
    const float sh = r.getHeight() / (float) segs;
    for (int i = 0; i < segs; ++i)
    {
        const bool lit = ((float) i / (float) segs) < norm;
        auto col = i > 17 ? Look::blood : (i > 13 ? juce::Colour (0xffffc400) : Look::acid);
        g.setColour (lit ? col : juce::Colour (0xff17171b));
        g.fillRect (r.getX() + 1.0f, r.getBottom() - (float) (i + 1) * sh + 1.0f, r.getWidth() - 2.0f, sh - 1.5f);
    }
}

void CatacombEditor::paint (juce::Graphics& g)
{
    const int w = getWidth();

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff141418), 0, 0, juce::Colour (0xff060607), 0, (float) getHeight(), false));
    g.fillAll();

    // hazard strip
    g.saveState();
    g.reduceClipRegion (0, 0, w, 4);
    g.setColour (Look::acid.withAlpha (0.85f));
    for (int x = -8; x < w; x += 16)
    {
        juce::Path p;
        p.addQuadrilateral ((float) x, 4.0f, (float) x + 8.0f, 4.0f, (float) x + 12.0f, 0.0f, (float) x + 4.0f, 0.0f);
        g.fillPath (p);
    }
    g.restoreState();

    // logo
    g.setColour (Look::text);
    g.setFont (juce::Font (juce::FontOptions ("Impact", 30.0f, juce::Font::plain)).withExtraKerningFactor (0.08f));
    g.drawText ("CATACOMB", 18, 8, 230, 34, juce::Justification::centredLeft, false);
    g.setColour (Look::acid);
    g.setFont (mono (9.0f, true).withExtraKerningFactor (0.2f));
    g.drawText ("UNDERGROUND SAMPLE VAULT", 20, 38, 230, 12, juce::Justification::centredLeft, false);

    // serum-style browser bar
    auto bar = juce::Rectangle<float> (256.0f, 12.0f, 388.0f, 32.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff050506), 0, bar.getY(), juce::Colour (0xff101013), 0, bar.getBottom(), false));
    g.fillRoundedRectangle (bar, 4.0f);
    g.setColour (Look::line);
    g.drawRoundedRectangle (bar.reduced (0.5f), 4.0f, 1.0f);

    g.setColour (Look::dim);
    g.setFont (mono (9.0f));
    g.drawText ("VST3 / FX / v0.1", w - 120, 14, 104, 12, juce::Justification::centredRight, false);
    g.drawText ("NO GODS. NO MASTERS.", w - 160, 28, 144, 12, juce::Justification::centredRight, false);

    g.setColour (Look::line);
    g.drawHorizontalLine (54, 0.0f, (float) w);

    g.setColour (Look::dim);
    g.setFont (mono (10.0f));
    g.drawText ("SYNC = FOLLOW FL TRANSPORT  /  DROP FILES ANYWHERE", 330, 266, 240, 28, juce::Justification::centred, true);

    // panels
    const juce::Rectangle<int> ripPanel (16, 308, 364, 156), mixPanel (392, 308, 352, 156);
    drawPanel (g, ripPanel, "// EXTRACT");
    drawPanel (g, mixPanel, "// MIX");

    // rip status
    const auto statusCol = statusState == Ripper::State::failed ? Look::blood
                         : statusState == Ripper::State::done   ? Look::acid : Look::text;
    g.setColour (statusCol);
    g.setFont (mono (11.0f, true));
    g.drawText (statusMsg, 168, 372, 200, 28, juce::Justification::centredLeft, true);

    auto prog = juce::Rectangle<float> (28.0f, 410.0f, 340.0f, 6.0f);
    g.setColour (juce::Colour (0xff060608));
    g.fillRect (prog);
    g.setColour (statusState == Ripper::State::failed ? Look::blood : Look::acid);
    g.fillRect (prog.withWidth (prog.getWidth() * ripProgress));
    g.setColour (Look::line);
    g.drawRect (prog, 1.0f);

    g.setColour (Look::dim);
    g.setFont (mono (10.0f));
    g.drawFittedText (toolsInfo, 28, 424, 340, 32, juce::Justification::topLeft, 3);

    // knob names
    const char* names[4] = { "PIANO", "TRACK", "LOWPASS", "HIGHPASS" };
    g.setFont (mono (10.0f, true).withExtraKerningFactor (0.1f));
    g.setColour (Look::dim);
    for (int i = 0; i < 4; ++i)
        g.drawText (names[i], rowKnobX + i * knobW, 328, knobW, 14, juce::Justification::centred, false);

    // meters
    drawMeter (g, { 706.0f, 344.0f, 14.0f, 96.0f }, meterTrack);
    drawMeter (g, { 724.0f, 344.0f, 14.0f, 96.0f }, meterOut);
    g.setColour (Look::dim);
    g.setFont (mono (9.0f, true));
    g.drawText ("TRK", 700, 444, 26, 12, juce::Justification::centred, false);
    g.drawText ("OUT", 718, 444, 26, 12, juce::Justification::centred, false);
}

void CatacombEditor::paintOverChildren (juce::Graphics& g)
{
    g.setTiledImageFill (noise, 0, 0, 1.0f);
    g.fillRect (getLocalBounds());
}

//==============================================================================================
void CatacombEditor::timerCallback()
{
    const auto f = proc.getCurrentFile();
    if (f.getFullPathName() != lastPath)
    {
        lastPath = f.getFullPathName();
        wave.setFile (f);
        nameBtn.setButtonText (f.existsAsFile() ? f.getFileNameWithoutExtension().toUpperCase()
                                                : juce::String ("- NO TRACK LOADED -"));
    }

    playBtn.setButtonText (proc.isPlaying() ? "PAUSE" : "PLAY");

    const auto st = proc.ripper.getStatus();
    statusMsg = st.message;
    statusState = st.state;
    ripProgress = st.progress;
    ripBtn.setEnabled (! proc.ripper.isBusy());

    if (tick++ % 60 == 0)
    {
        const bool hasYt = Ripper::findTool ("yt-dlp").existsAsFile();
        const bool hasFf = Ripper::findTool ("ffmpeg").existsAsFile();
        toolsInfo = juce::String (hasYt ? "yt-dlp: ready" : "yt-dlp: auto-downloads on first rip")
                    + "\n" + (hasFf ? "ffmpeg: found -> MP3 output" : "ffmpeg: missing -> M4A output (still plays)")
                    + "\nrips folder: " + CatacombPaths::rips().getFullPathName();
    }

    meterTrack = juce::jmax (proc.trackLevel.exchange (0.0f), meterTrack * 0.82f);
    meterOut   = juce::jmax (proc.outLevel.exchange (0.0f),   meterOut * 0.82f);

    wave.repaint();
    repaint (16, 308, 728, 156);
}

//==============================================================================================
juce::Array<juce::File> CatacombEditor::library() const
{
    juce::Array<juce::File> files;
    for (auto& f : CatacombPaths::rips().findChildFiles (juce::File::findFiles, false))
        if (isAudioFile (f))
            files.add (f);

    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getLastModificationTime() > b.getLastModificationTime(); });
    return files;
}

void CatacombEditor::stepTrack (int dir)
{
    auto files = library();
    if (files.isEmpty()) return;
    int idx = files.indexOf (proc.getCurrentFile());
    idx = idx < 0 ? 0 : (idx + dir + files.size()) % files.size();
    proc.requestLoad (files[idx]);
}

void CatacombEditor::showLibraryMenu()
{
    auto files = library();
    juce::PopupMenu m;
    if (files.isEmpty())
        m.addItem (-1, "(no ripped tracks yet)", false);

    const auto cur = proc.getCurrentFile();
    for (int i = 0; i < juce::jmin (40, files.size()); ++i)
        m.addItem (i + 1, files[i].getFileNameWithoutExtension(), true, files[i] == cur);

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (nameBtn),
                     [safe = juce::Component::SafePointer<CatacombEditor> (this), files] (int r)
                     {
                         if (safe != nullptr && r > 0 && r <= files.size())
                             safe->proc.requestLoad (files[r - 1]);
                     });
}

void CatacombEditor::startRip()
{
    proc.ripper.start (urlBox.getText());
}

bool CatacombEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (isAudioFile (juce::File (f)))
            return true;
    return false;
}

void CatacombEditor::filesDropped (const juce::StringArray& files, int, int)
{
    for (auto& f : files)
        if (isAudioFile (juce::File (f)))
        {
            proc.requestLoad (juce::File (f));
            return;
        }
}

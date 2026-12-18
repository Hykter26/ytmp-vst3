#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        using namespace juce;
        std::vector<std::unique_ptr<RangedAudioParameter>> p;

        auto dbText = [] (float v, int) { return v <= -59.9f ? String ("-inf") : String (v, 1) + " dB"; };
        auto hzText = [] (float v, int)
        {
            return v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String (roundToInt (v)) + " Hz";
        };

        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "track", 1 }, "Track",
            NormalisableRange<float> (-60.0f, 12.0f, 0.1f), -4.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction (dbText)));

        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "piano", 1 }, "Piano",
            NormalisableRange<float> (-60.0f, 12.0f, 0.1f), 0.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction (dbText)));

        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "lowpass", 1 }, "Track Lowpass",
            NormalisableRange<float> (200.0f, 20000.0f, 1.0f, 0.3f), 20000.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction (hzText)));

        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "highpass", 1 }, "Track Highpass",
            NormalisableRange<float> (20.0f, 2000.0f, 1.0f, 0.4f), 20.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction (hzText)));

        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "loop", 1 }, "Loop", true));
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "sync", 1 }, "Sync To Host", true));

        return { p.begin(), p.end() };
    }
}

CatacombProcessor::CatacombProcessor()
    : juce::AudioProcessor (BusesProperties()
                                .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    formatManager.registerBasicFormats();
    readThread.startThread();

    trackParam = apvts.getRawParameterValue ("track");
    pianoParam = apvts.getRawParameterValue ("piano");
    lpfParam   = apvts.getRawParameterValue ("lowpass");
    hpfParam   = apvts.getRawParameterValue ("highpass");
    loopParam  = apvts.getRawParameterValue ("loop");
    syncParam  = apvts.getRawParameterValue ("sync");

    apvts.addParameterListener ("loop", this);
    ripper.onFinished = [this] (const juce::File& f) { requestLoad (f); };
}

CatacombProcessor::~CatacombProcessor()
{
    ripper.stop();
    cancelPendingUpdate();
    apvts.removeParameterListener ("loop", this);
    transport.setSource (nullptr);
    readThread.stopThread (2000);
}

void CatacombProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sampleRateHz = sampleRate;
    transport.prepareToPlay (samplesPerBlock, sampleRate);
    trackBuffer.setSize (2, samplesPerBlock);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    lowpass.prepare (spec);
    highpass.prepare (spec);
    lowpass.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    highpass.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    lowpass.reset();
    highpass.reset();
    hostWasPlaying = false;
}

void CatacombProcessor::releaseResources()
{
    transport.releaseResources();
}

bool CatacombProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono())
           && layouts.getMainInputChannelSet() == out;
}

void CatacombProcessor::followHost (int n)
{
    if (syncParam->load() < 0.5f)
    {
        hostWasPlaying = false;
        return;
    }

    auto* head = getPlayHead();
    if (head == nullptr)
        return;

    auto pos = head->getPosition();
    if (! pos.hasValue())
        return;

    const bool playing = pos->getIsPlaying();
    const double t = pos->getTimeInSeconds().orFallback (0.0);

    if (playing)
    {
        // (re)align on start, on loop-jumps and on scrubbing
        if (! hostWasPlaying || std::abs (t - expectedHostTime) > 0.05)
        {
            const double len = transport.getLengthInSeconds();
            if (len > 0.0)
            {
                const bool loop = loopParam->load() > 0.5f;
                const double target = loop ? std::fmod (t, len) : t;
                if (target < len)
                {
                    transport.setPosition (target);
                    transport.start();
                }
                else
                    transport.stop();
            }
        }
        expectedHostTime = t + (double) n / sampleRateHz;
    }
    else if (hostWasPlaying)
    {
        transport.stop();
    }

    hostWasPlaying = playing;
}

void CatacombProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();

    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);

    followHost (n);

    trackBuffer.setSize (2, n, false, false, true);
    trackBuffer.clear();
    juce::AudioSourceChannelInfo info (&trackBuffer, 0, n);
    transport.getNextAudioBlock (info);

    juce::dsp::AudioBlock<float> block (trackBuffer);
    juce::dsp::ProcessContextReplacing<float> ctx (block);
    if (lpfParam->load() < 19990.0f)
    {
        lowpass.setCutoffFrequency (lpfParam->load());
        lowpass.process (ctx);
    }
    if (hpfParam->load() > 21.0f)
    {
        highpass.setCutoffFrequency (hpfParam->load());
        highpass.process (ctx);
    }

    const float pianoGain = juce::Decibels::decibelsToGain (pianoParam->load(), -59.9f);
    const float trackGain = juce::Decibels::decibelsToGain (trackParam->load(), -59.9f);

    buffer.applyGain (pianoGain);
    for (int c = 0; c < buffer.getNumChannels(); ++c)
        buffer.addFrom (c, 0, trackBuffer, juce::jmin (c, 1), 0, n, trackGain);

    trackLevel.store (juce::jmax (trackLevel.load(), trackBuffer.getMagnitude (0, n) * trackGain));
    outLevel.store (juce::jmax (outLevel.load(), buffer.getMagnitude (0, n)));
}

// ---------------------------------------------------------------------------------------------

void CatacombProcessor::requestLoad (const juce::File& f)
{
    {
        const juce::ScopedLock sl (lock);
        pendingFile = f;
    }
    triggerAsyncUpdate();
}

void CatacombProcessor::handleAsyncUpdate()
{
    juce::File f;
    {
        const juce::ScopedLock sl (lock);
        f = pendingFile;
        pendingFile = juce::File();
    }

    if (f != juce::File())
        loadNow (f);

    if (readerSource != nullptr)
        readerSource->setLooping (loopParam->load() > 0.5f);
}

void CatacombProcessor::loadNow (const juce::File& f)
{
    if (! f.existsAsFile())
        return;

    auto* reader = formatManager.createReaderFor (f);
    if (reader == nullptr)
        return;

    const double sr = reader->sampleRate;
    auto newSource = std::make_unique<juce::AudioFormatReaderSource> (reader, true);

    transport.stop();
    transport.setSource (nullptr);                 // detach before the old source is destroyed
    readerSource = std::move (newSource);
    readerSource->setLooping (loopParam->load() > 0.5f);
    transport.setSource (readerSource.get(), 32768, &readThread, sr);

    const juce::ScopedLock sl (lock);
    currentFile = f;
}

juce::File CatacombProcessor::getCurrentFile() const
{
    const juce::ScopedLock sl (lock);
    return currentFile;
}

void CatacombProcessor::play()
{
    if (transport.getLengthInSeconds() <= 0.0)
        return;
    if (transport.hasStreamFinished())
        transport.setPosition (0.0);
    transport.start();
}

void CatacombProcessor::pause() { transport.stop(); }

void CatacombProcessor::stopAndRewind()
{
    transport.stop();
    transport.setPosition (0.0);
}

// ---------------------------------------------------------------------------------------------

juce::AudioProcessorEditor* CatacombProcessor::createEditor() { return new CatacombEditor (*this); }

void CatacombProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("trackPath", getCurrentFile().getFullPathName(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void CatacombProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (vt);
            auto path = vt.getProperty ("trackPath").toString();
            if (path.isNotEmpty())
                requestLoad (juce::File (path));
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CatacombProcessor(); }

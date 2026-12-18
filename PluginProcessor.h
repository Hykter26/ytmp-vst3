#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "Ripper.h"

inline bool isAudioFile (const juce::File& f)
{
    return f.hasFileExtension ("mp3;wav;m4a;aac;flac;ogg;aiff;aif;wma");
}

class CatacombProcessor : public juce::AudioProcessor,
                          private juce::AsyncUpdater,
                          private juce::AudioProcessorValueTreeState::Listener
{
public:
    CatacombProcessor();
    ~CatacombProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Catacomb"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- track player API (message thread) ----
    void requestLoad (const juce::File&);          // safe from any thread
    juce::File getCurrentFile() const;
    void play();
    void pause();
    void stopAndRewind();
    bool isPlaying() const { return transport.isPlaying(); }
    double getPositionSeconds() const { return transport.getCurrentPosition(); }
    double getLengthSeconds() const { return transport.getLengthInSeconds(); }
    void setPositionSeconds (double s) { transport.setPosition (s); }

    juce::AudioProcessorValueTreeState apvts;
    juce::AudioFormatManager formatManager;
    Ripper ripper;
    std::atomic<float> trackLevel { 0.0f }, outLevel { 0.0f };

private:
    void handleAsyncUpdate() override;
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void loadNow (const juce::File&);
    void followHost (int numSamples);

    juce::TimeSliceThread readThread { "catacomb-read" };
    std::unique_ptr<juce::AudioFormatReaderSource> readerSource;
    juce::AudioTransportSource transport;
    juce::AudioBuffer<float> trackBuffer;
    juce::dsp::StateVariableTPTFilter<float> lowpass, highpass;

    std::atomic<float>* trackParam = nullptr;
    std::atomic<float>* pianoParam = nullptr;
    std::atomic<float>* lpfParam   = nullptr;
    std::atomic<float>* hpfParam   = nullptr;
    std::atomic<float>* loopParam  = nullptr;
    std::atomic<float>* syncParam  = nullptr;

    mutable juce::CriticalSection lock;
    juce::File currentFile, pendingFile;

    double sampleRateHz = 44100.0;
    bool hostWasPlaying = false;
    double expectedHostTime = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CatacombProcessor)
};

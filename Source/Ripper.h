#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

namespace CatacombPaths
{
    juce::File appData();
    juce::File rips();   // where downloaded tracks live
    juce::File bin();    // where yt-dlp / ffmpeg can be dropped
}

// Background worker that wraps yt-dlp (auto-downloaded on first use) to pull audio from a link.
class Ripper : private juce::Thread
{
public:
    enum class State { idle, working, done, failed };
    struct Status { State state = State::idle; float progress = 0.0f; juce::String message = "READY"; };

    Ripper();
    ~Ripper() override;

    void start (const juce::String& url);
    void stop();
    bool isBusy() const { return isThreadRunning(); }
    Status getStatus() const;

    std::function<void (const juce::File&)> onFinished;   // called on the worker thread

    static juce::File findTool (const juce::String& baseName);

private:
    void run() override;
    bool fetchYtDlp (const juce::File& dest);
    void setStatus (State, float, const juce::String&);
    juce::File newestAudioFile (juce::Time since) const;

    juce::String urlToRip;
    mutable juce::CriticalSection lock;
    Status status;
    juce::ChildProcess proc;
};

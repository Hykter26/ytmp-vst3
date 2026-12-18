#include "Ripper.h"

namespace CatacombPaths
{
    juce::File appData()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Catacomb");
    }
    juce::File rips() { auto d = appData().getChildFile ("rips"); d.createDirectory(); return d; }
    juce::File bin()  { auto d = appData().getChildFile ("bin");  d.createDirectory(); return d; }
}

#if JUCE_WINDOWS
 static const char* kExeSuffix = ".exe";
 static const char* kYtDlpAsset = "yt-dlp.exe";
 static const char* kPathSep = ";";
#elif JUCE_MAC
 static const char* kExeSuffix = "";
 static const char* kYtDlpAsset = "yt-dlp_macos";
 static const char* kPathSep = ":";
#else
 static const char* kExeSuffix = "";
 static const char* kYtDlpAsset = "yt-dlp";
 static const char* kPathSep = ":";
#endif

Ripper::Ripper() : juce::Thread ("catacomb-ripper") {}
Ripper::~Ripper() { stop(); }

void Ripper::stop()
{
    signalThreadShouldExit();
    proc.kill();
    stopThread (4000);
}

Ripper::Status Ripper::getStatus() const
{
    const juce::ScopedLock sl (lock);
    return status;
}

void Ripper::setStatus (State s, float p, const juce::String& m)
{
    const juce::ScopedLock sl (lock);
    status.state = s;
    status.progress = p;
    status.message = m;
}

juce::File Ripper::findTool (const juce::String& baseName)
{
    const juce::String exe = baseName + kExeSuffix;

    const juce::File candidates[] = {
        CatacombPaths::bin().getChildFile (exe),
        juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory().getChildFile (exe)
    };
    for (auto& c : candidates)
        if (c.existsAsFile())
            return c;

    for (auto& dir : juce::StringArray::fromTokens (juce::SystemStats::getEnvironmentVariable ("PATH", {}), kPathSep, "\""))
    {
        if (dir.trim().isEmpty()) continue;
        auto f = juce::File (dir.trim()).getChildFile (exe);
        if (f.existsAsFile())
            return f;
    }
    return {};
}

void Ripper::start (const juce::String& url)
{
    if (isThreadRunning())
        return;

    auto u = url.trim();
    if (! (u.startsWithIgnoreCase ("http://") || u.startsWithIgnoreCase ("https://")))
    {
        setStatus (State::failed, 0.0f, "PASTE A FULL LINK (https://...)");
        return;
    }

    urlToRip = u;
    setStatus (State::working, 0.0f, "STARTING...");
    startThread();
}

bool Ripper::fetchYtDlp (const juce::File& dest)
{
    setStatus (State::working, 0.0f, "FETCHING YT-DLP (ONE TIME)...");
    dest.getParentDirectory().createDirectory();

    juce::URL u (juce::String ("https://github.com/yt-dlp/yt-dlp/releases/latest/download/") + kYtDlpAsset);
    auto stream = u.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                           .withConnectionTimeoutMs (20000)
                                           .withNumRedirectsToFollow (10));
    if (stream == nullptr)
        return false;

    const auto total = stream->getTotalLength();
    juce::TemporaryFile tmp (dest);
    {
        juce::FileOutputStream out (tmp.getFile());
        if (out.failedToOpen())
            return false;

        std::vector<char> buf (65536);
        juce::int64 got = 0;
        while (! threadShouldExit())
        {
            const auto n = stream->read (buf.data(), (int) buf.size());
            if (n <= 0) break;
            out.write (buf.data(), (size_t) n);
            got += n;
            if (total > 0)
                setStatus (State::working, 0.9f * (float) got / (float) total, "FETCHING YT-DLP...");
        }
        out.flush();
    }

    if (tmp.getFile().getSize() < 1000000)
        return false;

    if (! tmp.overwriteTargetFileWithTemporary())
        return false;

    dest.setExecutePermission (true);
    return true;
}

juce::File Ripper::newestAudioFile (juce::Time since) const
{
    juce::File best;
    juce::Time bestTime;
    for (auto& f : CatacombPaths::rips().findChildFiles (juce::File::findFiles, false))
    {
        if (! f.hasFileExtension ("mp3;m4a;wav;flac;ogg;opus;aac;webm")) continue;
        auto t = f.getLastModificationTime();
        if (t >= since - juce::RelativeTime::seconds (3) && (best == juce::File() || t > bestTime))
        {
            best = f;
            bestTime = t;
        }
    }
    return best;
}

void Ripper::run()
{
    const auto startedAt = juce::Time::getCurrentTime();

    auto ytdlp = findTool ("yt-dlp");
    if (! ytdlp.existsAsFile())
    {
        ytdlp = CatacombPaths::bin().getChildFile (juce::String ("yt-dlp") + kExeSuffix);
        if (! fetchYtDlp (ytdlp))
        {
            if (! threadShouldExit())
                setStatus (State::failed, 0.0f, "COULD NOT GET YT-DLP (CHECK INTERNET)");
            return;
        }
    }

    const auto ffmpeg = findTool ("ffmpeg");
    const bool wantMp3 = ffmpeg.existsAsFile();

    juce::StringArray args;
    args.add (ytdlp.getFullPathName());
    args.addArray ({ "--no-playlist", "--newline", "--no-mtime", "--windows-filenames",
                     "--trim-filenames", "120", "--encoding", "utf-8" });

    if (wantMp3)
        args.addArray ({ "-f", "bestaudio/best", "-x", "--audio-format", "mp3", "--audio-quality", "0",
                         "--ffmpeg-location", ffmpeg.getParentDirectory().getFullPathName() });
    else
        args.addArray ({ "-f", "bestaudio[ext=m4a]/bestaudio" });

    args.add ("-o");
    args.add (CatacombPaths::rips().getChildFile ("%(title)s.%(ext)s").getFullPathName());
    args.add (urlToRip);

    setStatus (State::working, 0.02f, "CONTACTING SOURCE...");

    if (! proc.start (args, juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr))
    {
        setStatus (State::failed, 0.0f, "COULD NOT LAUNCH YT-DLP");
        return;
    }

    juce::String destPath, lastError;
    std::string raw;
    char chunk[1024];

    auto handleLine = [&] (const juce::String& line)
    {
        if (line.startsWith ("ERROR"))
            lastError = line.fromFirstOccurrenceOf (":", false, false).trim();

        const auto d = line.fromFirstOccurrenceOf ("Destination: ", false, false);
        if (line.contains ("Destination: ") && d.isNotEmpty())
            destPath = d.trim();

        if (line.contains ("has already been downloaded"))
            destPath = line.fromFirstOccurrenceOf ("[download] ", false, false)
                           .upToLastOccurrenceOf (" has already been downloaded", false, false).trim();

        if (line.contains ("[download]") && line.contains ("%"))
        {
            const float pct = line.upToFirstOccurrenceOf ("%", false, false)
                                  .fromLastOccurrenceOf (" ", false, false).getFloatValue();
            setStatus (State::working, juce::jlimit (0.0f, 1.0f, pct / 100.0f) * 0.9f,
                       "RIPPING " + juce::String (juce::roundToInt (pct)) + "%");
        }
        else if (line.contains ("[ExtractAudio]"))
            setStatus (State::working, 0.95f, "CONVERTING TO MP3...");
    };

    while (! threadShouldExit())
    {
        const int n = proc.readProcessOutput (chunk, (int) sizeof (chunk));
        if (n <= 0) break;
        raw.append (chunk, (size_t) n);

        size_t p;
        while ((p = raw.find_first_of ("\r\n")) != std::string::npos)
        {
            auto line = juce::String::fromUTF8 (raw.data(), (int) p);
            raw.erase (0, p + 1);
            if (line.isNotEmpty())
                handleLine (line);
        }
    }

    if (threadShouldExit())
    {
        proc.kill();
        return;
    }

    proc.waitForProcessToFinish (10000);
    const auto code = proc.getExitCode();

    if (code != 0)
    {
        auto msg = lastError.isNotEmpty() ? lastError : "YT-DLP EXIT CODE " + juce::String ((int) code);
        setStatus (State::failed, 0.0f, "FAILED: " + msg.substring (0, 100));
        return;
    }

    juce::File result (destPath);
    if (! result.existsAsFile())
        result = newestAudioFile (startedAt);

    if (! result.existsAsFile())
    {
        setStatus (State::failed, 0.0f, "DONE BUT FILE NOT FOUND - CHECK RIPS FOLDER");
        return;
    }

    setStatus (State::done, 1.0f, "LOADED: " + result.getFileNameWithoutExtension());
    if (onFinished)
        onFinished (result);
}

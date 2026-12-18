# CATACOMB — underground sample vault (VST3 effect)

Drop it on the mixer insert of your piano. It passes the piano through untouched and mixes in a
built-in player with a link ripper. Dark, grainy, Serum-style UI with a toxic-green display.

## Build (Windows, FL Studio)
**Option A – locally:** install Visual Studio 2022 (Desktop C++), CMake, Git, then run `build_windows.bat`.
**Option B – no tools:** push this folder to a GitHub repo; the Actions tab builds it
(`.github/workflows/build-windows.yml`) and gives you a downloadable `Catacomb.vst3`.

Copy the `Catacomb.vst3` folder to `C:\Program Files\Common Files\VST3\`.

## Use in FL Studio
1. Options > Manage plugins > **Find installed plugins** (verify, fast scan).
2. Route your piano channel to a mixer insert. Load **Catacomb** in an FX slot after the piano.
3. Paste a link in the EXTRACT box, hit **RIP LINK**. First run auto-downloads yt-dlp.
   - Put `ffmpeg.exe` in `%APPDATA%\Catacomb\bin\` (or on PATH) to get real MP3s. Without it you get M4A, which still plays.
4. **SYNC** on = the track follows FL's transport (starts/stops/loops with the playlist). Off = use PLAY/STOP manually.
5. TRACK / PIANO set the blend; LOWPASS / HIGHPASS carve the track so it sits under your keys.

Tracks are saved to `%APPDATA%\Catacomb\rips\`; the title bar arrows and menu browse them. You can also drag audio files onto the window.
The loaded track is stored in your FL project.

## Notes
- Only rip audio you have the rights to use. Downloading from YouTube may violate its Terms of Service.
- JUCE is AGPLv3 / commercial licensed. Fine for personal use; check JUCE's license before distributing.

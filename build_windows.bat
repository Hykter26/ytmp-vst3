@echo off
REM Needs: Visual Studio 2022 (Desktop C++ workload), CMake 3.22+, Git
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target Catacomb_VST3
echo.
echo Built: build\Catacomb_artefacts\Release\VST3\Catacomb.vst3
echo Copy that folder to  C:\Program Files\Common Files\VST3\  then rescan plugins in FL Studio.
pause

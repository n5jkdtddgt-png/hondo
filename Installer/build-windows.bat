@echo off
rem Builds and tests Hondo on Windows 10/11 x64. Needs Visual Studio 2022
rem (Desktop development with C++), CMake and Git. Run from any folder.
cd /d "%~dp0.."
cmake -B build -G "Visual Studio 17 2022" -A x64 || exit /b 1
cmake --build build --config Release --parallel || exit /b 1
ctest --test-dir build -C Release --output-on-failure || exit /b 1
echo.
echo Plug-in: build\Hondo_artefacts\Release\VST3\Hondo.vst3
echo Copy that folder to C:\Program Files\Common Files\VST3
if exist "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" Installer\hondo.iss

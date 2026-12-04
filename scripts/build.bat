@echo off
REM Build Discord Memory (VST3 + Standalone) on Windows.
setlocal
cd /d "%~dp0.."

cmake -S . -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 goto :fail

cmake --build build --config Release --parallel
if errorlevel 1 goto :fail

echo.
echo Done:
echo   VST3:       build\DiscordMemory_artefacts\Release\VST3\Discord Memory.vst3
echo   Standalone: build\DiscordMemory_artefacts\Release\Standalone\Discord Memory.exe
exit /b 0

:fail
echo Build failed.
exit /b 1

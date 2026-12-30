@echo off
rem usage: build.bat [target...]   (PlugxolotiSynth_VST3, PlugxolotiFX_VST3, plxtest, ...)
setlocal
cd /d "%~dp0"
if not exist .tools\JUCE\CMakeLists.txt call setup.bat || exit /b 1
if defined VCINSTALLDIR goto compiler
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VS="
if exist "%VSWHERE%" for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS echo Visual Studio with "Desktop development with C++" was not found.& exit /b 1
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul
:compiler
set "PATH=%~dp0.tools\venv\Scripts;%PATH%"
rem The LV2 and VST3 build steps start the plugin once: keep that away from the real %%APPDATA%%\Plugxoloti
set "PLUGXOLOTI_HOME=%~dp0build\home"
if not exist build\home mkdir build\home
>build\home\library.txt echo %~dp0library
if not exist build\build.ninja cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release || exit /b 1
if "%~1"=="" (cmake --build build) else (cmake --build build --target %*)

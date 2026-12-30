@echo off
rem Downloads what the build needs into .tools: JUCE and clap-juce-extensions in the tested versions, and CMake and Ninja if they are missing.
rem Safe to run again. Needs Git, and Python only if CMake or Ninja is missing.
setlocal
cd /d "%~dp0"
set "JUCE=2c30378c68f3a28774cb91b27bd2321992767d96"
set "CLAP=b37119e4ddf7da3cc386370ae51831c6b37c0333"
call :fetch JUCE https://github.com/juce-framework/JUCE.git %JUCE% || goto failed
call :fetch clap-juce-extensions https://github.com/free-audio/clap-juce-extensions.git %CLAP% || goto failed
git -C .tools\clap-juce-extensions submodule update -q --init --depth 1 || goto failed

rem Marks the CV buses as control voltage in VST3
git -C .tools\JUCE apply --reverse --check ..\..\tools\juce-cv-flag.patch 2>nul || git -C .tools\JUCE apply ..\..\tools\juce-cv-flag.patch || goto failed

set "PATH=%~dp0.tools\venv\Scripts;%PATH%"
where /q cmake && where /q ninja && goto done
echo Installing CMake and Ninja into .tools\venv
python -m venv .tools\venv && .tools\venv\Scripts\python -m pip install -q cmake==4.5.2 ninja==1.13.2 || goto failed
:done
echo Ready. Now run build.bat
exit /b 0

:failed
echo Setup failed, see the message above.
exit /b 1

:fetch
rem fetch <folder> <repository> <commit>
if not exist ".tools\%1\.git" git init -q ".tools\%1" || exit /b 1
git -C ".tools\%1" cat-file -e %3 2>nul || (
    echo Downloading %1
    git -C ".tools\%1" fetch -q --depth 1 %2 %3 || exit /b 1
)
for /f %%h in ('git -C ".tools\%1" rev-parse -q --verify HEAD') do if "%%h"=="%3" exit /b 0
git -C ".tools\%1" -c core.autocrlf=false -c core.longpaths=true -c advice.detachedHead=false checkout -q -f %3
exit /b

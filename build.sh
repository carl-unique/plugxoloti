#!/bin/bash
# Linux and Mac. usage: bash build.sh [target...]   (PlugxolotiSynth_VST3, PlugxolotiApp_Standalone, plxtest, ...)
# A Mac build runs on Apple and Intel processors.
set -e
cd "$(dirname "$0")"
[ -f .tools/JUCE/CMakeLists.txt ] || bash setup.sh
export PATH="$PWD/.tools/venv/bin:$PATH"
# The LV2 and VST3 build steps start the plugin once: keep that away from the real folder of Plugxoloti
export PLUGXOLOTI_HOME="$PWD/build/home"
mkdir -p build/home
echo "$PWD/library" > build/home/library.txt
if [ ! -f build/build.ninja ]; then
    if [ "$(uname)" = Darwin ]; then cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64"
    else cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release; fi
fi
if [ $# -eq 0 ]; then cmake --build build; else cmake --build build --target "$@"; fi

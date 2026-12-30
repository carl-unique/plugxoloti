#!/bin/bash
# Linux and Mac: downloads what the build needs into .tools: JUCE and clap-juce-extensions in the tested versions, and CMake and Ninja if they are missing.
# Safe to run again. On Windows use setup.bat; keep the versions in both files the same.
set -e
cd "$(dirname "$0")"
JUCE=2c30378c68f3a28774cb91b27bd2321992767d96
CLAP=b37119e4ddf7da3cc386370ae51831c6b37c0333

fetch() {      # fetch <folder> <repository> <commit>
    local d=".tools/$1"
    [ -d "$d/.git" ] || git init -q "$d"
    if ! git -C "$d" cat-file -e "$3" 2>/dev/null; then echo "Downloading $1"; git -C "$d" fetch -q --depth 1 "$2" "$3"; fi
    [ "$(git -C "$d" rev-parse -q --verify HEAD || true)" = "$3" ] || git -C "$d" -c advice.detachedHead=false checkout -q -f "$3"
}
fetch JUCE https://github.com/juce-framework/JUCE.git $JUCE
fetch clap-juce-extensions https://github.com/free-audio/clap-juce-extensions.git $CLAP
git -C .tools/clap-juce-extensions submodule update -q --init --depth 1

# Marks the CV buses as control voltage in VST3
git -C .tools/JUCE apply --reverse --check ../../tools/juce-cv-flag.patch 2>/dev/null || git -C .tools/JUCE apply ../../tools/juce-cv-flag.patch

export PATH="$PWD/.tools/venv/bin:$PATH"
if ! command -v cmake >/dev/null || ! command -v ninja >/dev/null; then
    echo "Installing CMake and Ninja into .tools/venv"
    python3 -m venv .tools/venv
    .tools/venv/bin/python -m pip install -q cmake==4.5.2 ninja==1.13.2
fi
echo "Ready. Now run: bash build.sh"

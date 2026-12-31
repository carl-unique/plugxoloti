#!/bin/bash
# Puts the finished plugins and the app into dist. Plugxoloti-v0.1.0-windows.zip holds everything, Plugxoloti-v0.1.0-windows-VST3.zip and so on only one
# kind (Linux: .tar.gz). The version comes from CMakeLists.txt. Used by the GitHub workflow; on Windows run it in Git Bash.
set -e
cd "$(dirname "$0")/.."
version="$(sed -n 's/^project(Plugxoloti VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)"; [ -n "$version" ]
rm -rf dist; mkdir -p dist/Plugxoloti; out=dist/Plugxoloti
for t in Synth FX; do for f in VST3/*.vst3 LV2/*.lv2 CLAP/*.clap AU/*.component; do
    for p in "build/Plugxoloti${t}_artefacts/Release/"$f; do [ -e "$p" ] && cp -R "$p" "$out/"; done
done; done
case "$(uname)" in
    Darwin) system=macos; app=Plugxoloti.app ;;
    Linux)  system=linux; app=Plugxoloti ;;
    *)      system=windows; app=Plugxoloti.exe ;;
esac
cp -R "build/PlugxolotiApp_artefacts/Release/Standalone/$app" README.md LICENSE library/SOURCES.txt "$out/"
case $system in
    macos) for b in "$out"/*.app "$out"/*.vst3 "$out"/*.component "$out"/*.clap; do codesign --force --deep --sign - "$b"; done ;;      # signed for nobody: enough to run, but macOS asks at the first start
    linux) find "$out" -type f \( -name '*.so' -o -name '*.clap' -o -name Plugxoloti \) -exec strip --strip-unneeded {} + ;;
esac

pack() {     # pack <folder> <name>: archives the folder "Plugxoloti" inside <folder>
    case $system in
        macos)   ditto -c -k --keepParent "$1/Plugxoloti" "dist/$2.zip" ;;
        linux)   tar -czf "dist/$2.tar.gz" -C "$1" Plugxoloti ;;
        windows) powershell -NoProfile -Command "Compress-Archive '$1/Plugxoloti' 'dist/$2.zip'" ;;
    esac
}
name="Plugxoloti-v$version-$system"; pack dist "$name"
for kind in VST3 LV2 CLAP AU App; do
    case $kind in
        VST3) set -- "$out"/*.vst3 ;;
        LV2)  set -- "$out"/*.lv2 ;;
        CLAP) set -- "$out"/*.clap ;;
        AU)   set -- "$out"/*.component; [ $system = macos ] || continue ;;
        App)  set -- "$out/$app" ;;
    esac
    one="dist/one/Plugxoloti"; mkdir -p "$one"; cp -R "$@" "$out/README.md" "$out/LICENSE" "$out/SOURCES.txt" "$one/"
    pack dist/one "$name-$kind"; rm -r dist/one
done
ls -l dist

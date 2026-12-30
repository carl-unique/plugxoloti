#!/bin/bash
# Puts the finished plugins and the app into dist/Plugxoloti-<system>.zip (Linux: .tar.gz). Used by the GitHub workflow; on Windows run it in Git Bash.
set -e
cd "$(dirname "$0")/.."
rm -rf dist; mkdir -p dist/Plugxoloti; out="$PWD/dist/Plugxoloti"
for t in Synth FX; do for f in VST3/*.vst3 LV2/*.lv2 CLAP/*.clap AU/*.component; do
    for p in "build/Plugxoloti${t}_artefacts/Release/"$f; do [ -e "$p" ] && cp -R "$p" "$out/"; done
done; done
app=build/PlugxolotiApp_artefacts/Release/Standalone
cp README.md LICENSE library/SOURCES.txt "$out/"
case "$(uname)" in
    Darwin) cp -R "$app/Plugxoloti.app" "$out/"
            for b in "$out"/*.app "$out"/*.vst3 "$out"/*.component "$out"/*.clap; do codesign --force --deep --sign - "$b"; done      # signed for nobody: enough to run, but macOS asks at the first start
            ditto -c -k --keepParent "$out" dist/Plugxoloti-macos.zip ;;
    Linux)  cp "$app/Plugxoloti" "$out/"; find "$out" -type f \( -name '*.so' -o -name '*.clap' -o -name Plugxoloti \) -exec strip --strip-unneeded {} +
            tar -czf dist/Plugxoloti-linux.tar.gz -C dist Plugxoloti ;;
    *)      cp "$app/Plugxoloti.exe" "$out/"; (cd dist && powershell -NoProfile -Command "Compress-Archive Plugxoloti Plugxoloti-windows.zip") ;;
esac
ls -l dist

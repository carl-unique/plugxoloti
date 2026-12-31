#!/bin/bash
# tools/release.sh <folder with the archives>: checks that no archive is missing. If TAG is set (v0.1.0), it also creates a draft release on GitHub
# with all of them, marked as a pre-release. Used by the GitHub workflow.
set -e
version="v$(sed -n 's/^project(Plugxoloti VERSION \([0-9.]*\).*/\1/p' "$(dirname "$0")/../CMakeLists.txt")"
if [ -n "$TAG" ] && [ "$TAG" != "$version" ]; then echo "The tag is $TAG, but CMakeLists.txt says $version."; exit 1; fi
cd "$1"; missing=""; files=(); page="$GITHUB_SERVER_URL/$GITHUB_REPOSITORY/releases/download/$version"
table="| | Everything | VST3 | LV2 | CLAP | AU | App |"$'\n'"|---|---|---|---|---|---|---|"
for s in windows linux macos; do
    case $s in windows) e=zip; row="| **Windows** |" ;; linux) e=tar.gz; row="| **Linux** |" ;; macos) e=zip; row="| **Mac** |" ;; esac
    for k in "" -VST3 -LV2 -CLAP -AU -App; do
        if [ "$k" = -AU ] && [ $s != macos ]; then row="$row – |"; continue; fi
        f="Plugxoloti-$version-$s$k.$e"; files+=("$f"); [ -s "$f" ] || missing="$missing $f"
        t="${k#-}"; row="$row [${t:-all}]($page/$f) |"
    done
    table="$table"$'\n'"$row"
done
ls -l
[ -z "$missing" ] || { echo "Missing:$missing"; exit 1; }
echo "All ${#files[@]} archives are there."
[ -n "$TAG" ] || exit 0
gh release create "$TAG" "${files[@]}" --repo "$GITHUB_REPOSITORY" --draft --prerelease --verify-tag --title "Plugxoloti $version" --notes "$table

Each plugin file holds the instrument and the effect. \"Everything\" is all plugins and the standalone app together.

- **Windows:** 64-bit.
- **Linux:** needs glibc 2.38 or newer, for example Ubuntu 24.04 or Debian 13.
- **Mac:** for Intel and Apple Silicon. It passed the automatic tests, but nobody has tried it by hand in a DAW yet. The files are not signed by a registered developer, so macOS blocks them at first: the README explains how to allow them."

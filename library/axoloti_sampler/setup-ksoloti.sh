#!/usr/bin/env bash
# (Re-)install the Ksoloti patcher (works with the original Axoloti Core) and its udev rules.
#
#   ./setup-ksoloti.sh               install/update to newest release incl. prereleases (default)
#   ./setup-ksoloti.sh --stable      newest stable release only
#   ./setup-ksoloti.sh --tag 1.0.12-8   a specific release tag
#   ./setup-ksoloti.sh --force       re-download even if that version is already installed
#   ./setup-ksoloti.sh --udev-only   only (re)install the udev rules (needs sudo)
#   ./setup-ksoloti.sh --no-udev     skip the udev step
#
# Layout:
#   ~/.local/opt/ksoloti/<tag>/      unpacked release (bundled JRE + ARM toolchain)
#   ~/.local/opt/ksoloti/current     symlink to the active version
#   ~/.local/bin/ksoloti             launcher
#   ~/.local/share/applications/ksoloti.desktop
set -euo pipefail

REPO="ksoloti/ksoloti"
PREFIX="${KSOLOTI_PREFIX:-$HOME/.local/opt/ksoloti}"
BIN_DIR="$HOME/.local/bin"
APP_DIR="$HOME/.local/share/applications"
RULES_FILE="/etc/udev/rules.d/49-axoloti.rules"

channel=pre tag="" force=0 do_udev=1 do_app=1
while [[ $# -gt 0 ]]; do
  case "$1" in
    --stable) channel=stable ;;
    --pre) channel=pre ;;
    --tag) tag="$2"; shift ;;
    --force) force=1 ;;
    --udev-only) do_app=0 ;;
    --no-udev) do_udev=0 ;;
    -h|--help) sed -n '2,17p' "$0"; exit 0 ;;
    *) echo "unknown option: $1" >&2; exit 1 ;;
  esac
  shift
done

log() { printf '\033[1;32m==>\033[0m %s\n' "$*"; }
die() { printf '\033[1;31merror:\033[0m %s\n' "$*" >&2; exit 1; }

install_udev() {
  log "Installing udev rules to $RULES_FILE (sudo)"
  sudo tee "$RULES_FILE" >/dev/null <<'EOF'
# Axoloti / Ksoloti Core access for the Ksoloti patcher (installed by setup-ksoloti.sh)
# 16C0:0442 Axoloti Core | 16C0:0447 Axoloti Core USB Audio fw
# 16C0:0444 Ksoloti Core | 16C0:0446 Ksoloti Core USB Audio fw
# 0483:DF11 STM32 DFU bootloader (rescue mode / firmware flashing)
SUBSYSTEMS=="usb", ATTRS{idVendor}=="16c0", ATTRS{idProduct}=="0442", MODE="0666", TAG+="uaccess"
SUBSYSTEMS=="usb", ATTRS{idVendor}=="16c0", ATTRS{idProduct}=="0447", MODE="0666", TAG+="uaccess"
SUBSYSTEMS=="usb", ATTRS{idVendor}=="16c0", ATTRS{idProduct}=="0444", MODE="0666", TAG+="uaccess"
SUBSYSTEMS=="usb", ATTRS{idVendor}=="16c0", ATTRS{idProduct}=="0446", MODE="0666", TAG+="uaccess"
SUBSYSTEMS=="usb", ATTRS{idVendor}=="0483", ATTRS{idProduct}=="df11", MODE="0666", TAG+="uaccess"
EOF
  sudo udevadm control --reload-rules
  sudo udevadm trigger --subsystem-match=usb --attr-match=idVendor=16c0
  sudo udevadm trigger --subsystem-match=usb --attr-match=idVendor=0483
  log "udev rules active (replug the Core if it still isn't accessible)"
}

install_app() {
  command -v curl >/dev/null || die "curl is required"
  command -v python3 >/dev/null || die "python3 is required"

  local api
  if [[ -n "$tag" ]]; then api="https://api.github.com/repos/$REPO/releases/tags/$tag"
  else api="https://api.github.com/repos/$REPO/releases?per_page=20"; fi

  # -> "<tag>\t<asset url>" of the chosen release's linux x64 tarball
  local sel
  sel=$(curl -fsSL "$api" | python3 -I -c '
import json, sys
data = json.load(sys.stdin)
rels = data if isinstance(data, list) else [data]
want_pre = sys.argv[1] == "pre"
for r in rels:
    if r.get("draft") or (r.get("prerelease") and not want_pre and len(rels) > 1):
        continue
    for a in r["assets"]:
        n = a["name"].lower()
        if "linux" in n and "aarch64" not in n and "arm64" not in n and n.endswith((".tar.gz", ".tgz")):
            print(r["tag_name"] + "\t" + a["browser_download_url"]); sys.exit()
sys.exit("no linux x64 release asset found")
' "$channel") || die "could not determine release"
  local rtag="${sel%%$'\t'*}" url="${sel#*$'\t'}"
  local dest="$PREFIX/$rtag"

  if [[ -x "$dest/Ksoloti" && $force -eq 0 ]]; then
    log "Ksoloti $rtag already installed at $dest (use --force to reinstall)"
  else
    log "Downloading Ksoloti $rtag"
    local tmp; tmp=$(mktemp -d); trap 'rm -rf "$tmp"' RETURN
    curl -fL --progress-bar -o "$tmp/k.tgz" "$url"
    log "Unpacking to $dest"
    rm -rf "$dest.partial"; mkdir -p "$dest.partial"
    tar xzf "$tmp/k.tgz" -C "$dest.partial" --strip-components=1
    [[ -f "$dest.partial/Ksoloti" ]] || die "unexpected archive layout (no Ksoloti launcher)"
    chmod +x "$dest.partial/Ksoloti"
    rm -rf "$dest"; mv "$dest.partial" "$dest"
  fi
  ln -sfn "$rtag" "$PREFIX/current"

  mkdir -p "$BIN_DIR" "$APP_DIR"
  cat > "$BIN_DIR/ksoloti" <<EOF
#!/bin/sh
cd "$PREFIX/current" && exec ./Ksoloti "\$@"
EOF
  chmod +x "$BIN_DIR/ksoloti"

  local icon; icon=$(ls "$PREFIX/current"/*icon*.png 2>/dev/null | head -n1 || true)
  cat > "$APP_DIR/ksoloti.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Ksoloti Patcher
Comment=Patcher for Axoloti / Ksoloti Core
Exec=$BIN_DIR/ksoloti %f
Icon=${icon:-audio-x-generic}
Terminal=false
Categories=AudioVideo;Audio;Midi;
MimeType=application/x-axoloti-patch;
EOF
  command -v update-desktop-database >/dev/null && update-desktop-database -q "$APP_DIR" || true

  log "Installed Ksoloti $rtag -> run 'ksoloti' or use the 'Ksoloti Patcher' menu entry"
  case ":$PATH:" in *":$BIN_DIR:"*) ;; *) echo "   note: $BIN_DIR is not in your PATH" ;; esac
  ls -1d "$PREFIX"/*/ 2>/dev/null | grep -v "/current/$" | sed 's|^|   installed: |'
}

[[ $do_app -eq 1 ]] && install_app
[[ $do_udev -eq 1 ]] && install_udev
log "Done."

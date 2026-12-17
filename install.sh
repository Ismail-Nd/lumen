#!/bin/bash
# Installs or updates Lumen from its latest GitHub release, as a pacman
# package, so it is removed like any other (sudo pacman -R lumen-player).
#   curl -fsSL https://raw.githubusercontent.com/Ismail-Nd/lumen/master/install.sh | bash
set -euo pipefail

repo="Ismail-Nd/lumen"

if ! command -v pacman >/dev/null; then
  echo "Lumen's package is for Arch Linux and Omarchy (pacman was not found)." >&2
  exit 1
fi

echo "Looking up the latest Lumen release…"
release=$(curl -fsSL -H "Accept: application/vnd.github+json" "https://api.github.com/repos/$repo/releases/latest")
tag=$(grep -m1 '"tag_name"' <<<"$release" | sed -E 's/.*"tag_name": *"([^"]+)".*/\1/')
url=$(grep -oE '"browser_download_url": *"[^"]+lumen-player-[0-9][^"]*-x86_64\.pkg\.tar\.zst"' <<<"$release" \
      | grep -v -- '-debug-' | head -1 | sed -E 's/.*"(https[^"]+)"/\1/')

if [ -z "$url" ]; then
  echo "The latest release ($tag) has no package to install yet." >&2
  exit 1
fi

installed=$(pacman -Q lumen-player 2>/dev/null | awk '{print $2}' || true)
if [ -n "$installed" ] && [ "${installed%-*}" = "${tag#v}" ]; then
  echo "Lumen ${tag#v} is already installed."
  exit 0
fi

dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
file="$dir/${url##*/}"
echo "Downloading Lumen ${tag#v}…"
curl -fL --progress-bar "$url" -o "$file"
echo "Installing (pacman asks for your password)…"
sudo pacman -U --needed --noconfirm "$file"
echo "Lumen ${tag#v} is installed. Open it from the app launcher, or run: lumen"

#!/usr/bin/env bash
# Build immich desktop with Homebrew's Qt, install it to ~/Applications and start it.
set -euo pipefail

project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
build_directory="${BUILD_DIR:-$project_root/build-macos}"

if [[ "${1:-}" != "--no-build" ]]; then
    if ! command -v brew >/dev/null 2>&1; then
        echo "Homebrew is required: https://brew.sh" >&2
        exit 1
    fi

    for package in qt cmake ninja jpeg-xl pkgconf; do
        brew list --versions "$package" >/dev/null 2>&1 || brew install "$package"
    done

    echo "Configuring immich for macOS..."
    # The updater only knows Windows/Linux release packages, so it stays off here.
    cmake -S "$project_root" -B "$build_directory" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_PREFIX_PATH="$(brew --prefix qt)" \
        -DIMMICH_ENABLE_UPDATER=OFF

    echo "Building immich..."
    cmake --build "$build_directory" --parallel
fi

bundle="$build_directory/immich.app"
if [[ ! -d "$bundle" ]]; then
    echo "immich.app was not found. Run this script without --no-build first." >&2
    exit 1
fi

# A fixed place keeps the Dock icon and the login item pointing at the same app.
installed="$HOME/Applications/immich.app"
if [[ "${1:-}" != "--no-build" ]]; then
    echo "Installing to $installed..."
    osascript -e 'quit app id "app.immich.desktop"' >/dev/null 2>&1 || true
    mkdir -p "$HOME/Applications"
    rm -rf "$installed"
    ditto "$bundle" "$installed"
fi

echo "Starting immich..."
open "$installed"

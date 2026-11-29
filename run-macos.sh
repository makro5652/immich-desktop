#!/usr/bin/env bash
# Build and start immich desktop on macOS with Homebrew's Qt.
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

executable="$build_directory/immich"
if [[ ! -x "$executable" ]]; then
    echo "immich was not found. Run this script without --no-build first." >&2
    exit 1
fi

echo "Starting immich..."
exec "$executable"

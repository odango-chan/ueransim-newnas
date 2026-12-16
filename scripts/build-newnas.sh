#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
UPSTREAM_URL="https://github.com/aligungr/UERANSIM.git"
UPSTREAM_TAG="v3.3.0"
UPSTREAM_SHA="6bf5a1a96aaef6ae8778b9d8b477ac6e2bbf8156"
PATCH_FILE="$ROOT_DIR/patches/newnas/0001-newnas-lcp1.patch"
BUILD_DIR="${BUILD_DIR:-$ROOT_DIR/.work/build}"
JOBS="${JOBS:-2}"

if [[ -n "${UERANSIM_SOURCE_DIR:-}" ]]; then
    UPSTREAM_DIR="$(cd "$UERANSIM_SOURCE_DIR" && pwd)"
    if [[ ! -d "$UPSTREAM_DIR/.git" ]]; then
        echo "UERANSIM_SOURCE_DIR must point to a Git checkout." >&2
        exit 2
    fi
    actual_sha="$(git -C "$UPSTREAM_DIR" rev-parse HEAD)"
    if [[ "$actual_sha" != "$UPSTREAM_SHA" ]]; then
        echo "Expected pristine UERANSIM $UPSTREAM_TAG at $UPSTREAM_SHA, got $actual_sha." >&2
        exit 2
    fi
else
    UPSTREAM_DIR="$ROOT_DIR/.work/ueransim"
    mkdir -p "$ROOT_DIR/.work"
    rm -rf "$UPSTREAM_DIR"
    git clone --depth 1 --branch "$UPSTREAM_TAG" "$UPSTREAM_URL" "$UPSTREAM_DIR"
    actual_sha="$(git -C "$UPSTREAM_DIR" rev-parse HEAD)"
    if [[ "$actual_sha" != "$UPSTREAM_SHA" ]]; then
        echo "Upstream tag resolved to unexpected commit: $actual_sha" >&2
        exit 2
    fi
fi

if git -C "$UPSTREAM_DIR" apply --reverse --check "$PATCH_FILE" >/dev/null 2>&1; then
    echo "NewNAS patch is already applied."
else
    if [[ -n "${UERANSIM_SOURCE_DIR:-}" && -n "$(git -C "$UPSTREAM_DIR" status --porcelain)" ]]; then
        echo "UERANSIM_SOURCE_DIR must have a clean working tree before patching." >&2
        exit 2
    fi
    git -C "$UPSTREAM_DIR" apply --check "$PATCH_FILE"
    git -C "$UPSTREAM_DIR" apply "$PATCH_FILE"
fi

# Upstream uses GLOB_RECURSE; configure from scratch after adding NewNAS files.
cmake -S "$ROOT_DIR/tests" -B "$BUILD_DIR" \
    -DUERANSIM_SOURCE_DIR="$UPSTREAM_DIR" \
    -DCMAKE_BUILD_TYPE=Release

cmake --build "$BUILD_DIR" --target newnas-codec-test nr-ue nr-cli nr-gnb --parallel "$JOBS"
ctest --test-dir "$BUILD_DIR" --output-on-failure

echo "NewNAS UERANSIM build and unit tests completed."
echo "Source tree: $UPSTREAM_DIR"
echo "Build tree:  $BUILD_DIR"

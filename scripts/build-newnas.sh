#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
UPSTREAM_URL="https://github.com/aligungr/UERANSIM.git"
UPSTREAM_TAG="v3.3.0"
UPSTREAM_SHA="6bf5a1a96aaef6ae8778b9d8b477ac6e2bbf8156"
PATCH_FILE="$ROOT_DIR/patches/newnas/0001-newnas-lcp1.patch"
BUILD_DIR="${BUILD_DIR:-$ROOT_DIR/.work/build}"
JOBS="${JOBS:-2}"

verify_applied_patch_only() {
    local expected_dir
    expected_dir="$(mktemp -d)"

    if ! git -C "$UPSTREAM_DIR" archive HEAD | tar -x -C "$expected_dir"; then
        rm -rf "$expected_dir"
        echo "Failed to materialize the pristine upstream tree for patch verification." >&2
        return 1
    fi

    if ! (cd "$expected_dir" && git apply "$PATCH_FILE"); then
        rm -rf "$expected_dir"
        echo "Failed to apply the NewNAS patch to the pristine upstream tree for verification." >&2
        return 1
    fi

    if ! git -C "$UPSTREAM_DIR" diff --cached --quiet; then
        rm -rf "$expected_dir"
        echo "The already-applied UERANSIM source tree has staged changes in its Git index." >&2
        return 1
    fi

    local -a expected_paths actual_paths
    mapfile -t expected_paths < <(sed -n 's#^diff --git a/\(.*\) b/.*#\1#p' "$PATCH_FILE" | sort)
    mapfile -t actual_paths < <(
        git -C "$UPSTREAM_DIR" status --porcelain=v1 --untracked-files=all --ignored=matching |
            sed -E 's/^...//' | sort
    )

    if [[ "${expected_paths[*]}" != "${actual_paths[*]}" ]]; then
        rm -rf "$expected_dir"
        echo "The already-applied UERANSIM tree contains changes beyond the NewNAS patch." >&2
        return 1
    fi

    local path expected_exec actual_exec
    for path in "${expected_paths[@]}"; do
        if [[ -L "$expected_dir/$path" || ! -f "$expected_dir/$path" ||
            -L "$UPSTREAM_DIR/$path" || ! -f "$UPSTREAM_DIR/$path" ]]; then
            rm -rf "$expected_dir"
            echo "The already-applied UERANSIM file must remain a regular file: $path" >&2
            return 1
        fi

        if ! cmp -s "$expected_dir/$path" "$UPSTREAM_DIR/$path"; then
            rm -rf "$expected_dir"
            echo "The already-applied UERANSIM file differs from the exact NewNAS patch: $path" >&2
            return 1
        fi

        expected_exec=0
        actual_exec=0
        [[ -x "$expected_dir/$path" ]] && expected_exec=1
        [[ -x "$UPSTREAM_DIR/$path" ]] && actual_exec=1
        if [[ "$expected_exec" != "$actual_exec" ]]; then
            rm -rf "$expected_dir"
            echo "The already-applied UERANSIM file mode differs from the NewNAS patch: $path" >&2
            return 1
        fi
    done

    rm -rf "$expected_dir"
}

verify_patch_targets_are_regular_files() {
    local -a patch_paths
    mapfile -t patch_paths < <(
        sed -n 's#^diff --git a/\\(.*\\) b/.*#\\1#p' "$PATCH_FILE" | sort -u
    )

    local path current component
    local -a components
    for path in "${patch_paths[@]}"; do
        IFS='/' read -r -a components <<< "$path"
        current="$UPSTREAM_DIR"
        for component in "${components[@]}"; do
            current="$current/$component"
            if [[ -L "$current" ]]; then
                echo "The UERANSIM patch target must remain a regular file: $path" >&2
                return 1
            fi
        done

        if [[ -e "$UPSTREAM_DIR/$path" && ! -f "$UPSTREAM_DIR/$path" ]]; then
            echo "The UERANSIM patch target must remain a regular file: $path" >&2
            return 1
        fi
    done
}

if [[ -n "${UERANSIM_SOURCE_DIR:-}" ]]; then
    UPSTREAM_DIR="$(cd "$UERANSIM_SOURCE_DIR" && pwd)"
    if ! git -C "$UPSTREAM_DIR" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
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

# Reject symlink/non-regular patch targets before Patch-state detection. A symlink
# makes reverse-check fail and would otherwise be misreported as a dirty tree.
verify_patch_targets_are_regular_files

if git -C "$UPSTREAM_DIR" apply --reverse --check "$PATCH_FILE" >/dev/null 2>&1; then
    if [[ -n "${UERANSIM_SOURCE_DIR:-}" ]]; then
        verify_applied_patch_only
    fi
    echo "NewNAS patch is already applied and the source tree matches it exactly."
else
    if [[ -n "${UERANSIM_SOURCE_DIR:-}" && -n "$(git -C "$UPSTREAM_DIR" status --porcelain=v1 --untracked-files=all --ignored=matching)" ]]; then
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

#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)"
MANIFEST="$ROOT_DIR/bundle/manifest.json"
OUT_DIR="${OUT_DIR:-$ROOT_DIR/.work/dist}"

fail() { printf '[FAIL] %s\n' "$1" >&2; exit 1; }

[[ -f "$MANIFEST" ]] || fail "candidate Bundle manifest is missing"
command -v python3 >/dev/null 2>&1 || fail "python3 is required"
command -v sha256sum >/dev/null 2>&1 || fail "sha256sum is required"
command -v tar >/dev/null 2>&1 || fail "tar is required"
command -v gzip >/dev/null 2>&1 || fail "gzip is required"

mapfile -t manifest_fields < <(python3 - "$MANIFEST" <<'PY'
import json
import sys

with open(sys.argv[1], encoding="utf-8") as stream:
    manifest = json.load(stream)

if manifest.get("schema_version") != 1:
    raise SystemExit("unsupported Bundle manifest schema")
if manifest.get("status") != "candidate":
    raise SystemExit("this script only packages candidate Bundles")
patches = manifest.get("patches")
if not isinstance(patches, list) or len(patches) != 1:
    raise SystemExit("expected exactly one NewNAS source patch")
patch = patches[0]
for key in ("bundle_version", "extension_source_commit"):
    value = manifest.get(key)
    if not isinstance(value, str) or not value:
        raise SystemExit(f"manifest field is missing: {key}")
for key in ("path", "sha256"):
    value = patch.get(key)
    if not isinstance(value, str) or not value:
        raise SystemExit(f"patch field is missing: {key}")
print(manifest["bundle_version"])
print(patch["path"])
print(patch["sha256"])
PY
) || fail "invalid candidate Bundle manifest"

[[ "${#manifest_fields[@]}" -eq 3 ]] || fail "unexpected manifest field count"
BUNDLE_VERSION="${manifest_fields[0]}"
PATCH_REL="${manifest_fields[1]}"
EXPECTED_PATCH_SHA="${manifest_fields[2]}"
PATCH_FILE="$ROOT_DIR/$PATCH_REL"
[[ -f "$PATCH_FILE" ]] || fail "manifest patch does not exist: $PATCH_REL"

ACTUAL_PATCH_SHA="$(sha256sum "$PATCH_FILE" | awk '{print $1}')"
[[ "$ACTUAL_PATCH_SHA" == "$EXPECTED_PATCH_SHA" ]] || fail "Patch SHA-256 does not match bundle/manifest.json"

for file in LICENSE UPSTREAM.md; do
  [[ -f "$ROOT_DIR/$file" ]] || fail "required provenance file is missing: $file"
done

STAGING_DIR="$(mktemp -d)"
trap 'rm -rf "$STAGING_DIR"' EXIT
mkdir -p "$STAGING_DIR/patches/newnas"
cp "$MANIFEST" "$STAGING_DIR/manifest.json"
cp "$PATCH_FILE" "$STAGING_DIR/patches/newnas/$(basename "$PATCH_FILE")"
cp "$ROOT_DIR/LICENSE" "$STAGING_DIR/LICENSE"
cp "$ROOT_DIR/UPSTREAM.md" "$STAGING_DIR/UPSTREAM.md"

mkdir -p "$OUT_DIR"
BUNDLE_FILE="$OUT_DIR/ueransim-newnas-$BUNDLE_VERSION.tar.gz"
(
  cd "$STAGING_DIR"
  tar --sort=name --mtime='@0' --owner=0 --group=0 --numeric-owner -cf - .
) | gzip -n > "$BUNDLE_FILE"
sha256sum "$BUNDLE_FILE" > "$BUNDLE_FILE.sha256"

printf '[PASS] candidate Bundle: %s\n' "$BUNDLE_FILE"
printf '[PASS] candidate Bundle SHA-256: %s\n' "$(awk '{print $1}' "$BUNDLE_FILE.sha256")"

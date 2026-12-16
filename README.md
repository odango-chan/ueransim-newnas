# UERANSIM NewNAS

A reproducible UERANSIM v3.3.0 source derivative implementing the UE-side NewNAS UL/DL Cooperation extension.

## Upstream baseline

- Upstream: [aligungr/UERANSIM](https://github.com/aligungr/UERANSIM)
- Tag: `v3.3.0`
- Commit: `6bf5a1a96aaef6ae8778b9d8b477ac6e2bbf8156`
- License: AGPL-3.0

This repository keeps the NewNAS source delta as a reviewable patch and provides a build/test harness that materializes a complete working tree from the exact upstream commit. It does not mirror thousands of unchanged upstream files. The resulting working source tree is separate from `env-ueransim`.

## Scope

The implementation follows UERANSIM-FD-001 v0.5:

- NAS message types `0xE1` (UL Cooperation) and `0xE2` (DL Cooperation) under EPD `0x7E`.
- Capability negotiation with variable-length capability values (one-byte length fields) and AP Container IE encoding/decoding.
- AP Container entry format: `type / length / pti / payload_id / flags / fragment_offset / payload`.
- One complete UL entry per message; independent DL message parsing in wire order.
- The `nr-cli cooperation` command, including capability, intent/dialog/service shortcuts, raw type parsing, and UTF-8 payload joining.
- Reuse of UERANSIM's existing NAS security path.

LCP-1 does **not** add UE-side UL fragmentation, DL cross-message reassembly, PendingRequest state, response correlation, response waiting, or retries. The gNB remains a transparent NAS transport path.

NewNAS is a vendor-specific extension, not a standardized 3GPP 6G NAS procedure.

## Build and test

Requirements: Git, CMake, a C++17 toolchain, and UERANSIM's normal Linux build dependencies.

```bash
bash scripts/build-newnas.sh
```

The script checks out the pinned upstream tag into `.work/ueransim`, verifies the exact commit, applies `patches/newnas/0001-newnas-lcp1.patch`, performs a fresh CMake configure (required because upstream uses recursive source globs), builds `nr-ue`, `nr-cli`, `nr-gnb`, and runs the codec/CLI unit tests.

To use an existing pristine checkout instead:

```bash
UERANSIM_SOURCE_DIR=/path/to/UERANSIM-v3.3.0 bash scripts/build-newnas.sh
```

Before the first application, the script requires that checkout to be clean and at the pinned commit. If the exact patch is already applied, the script detects that state and reuses the working tree.

## Current validation status

The first implementation slice and test harness are committed on `feat/newnas-lcp1`. CI passed on head `0fcd4f5f401e5ff00cdca79e3ef5a89f881e1f65` (2026-12-16): `nr-ue`, `nr-cli`, and `nr-gnb` built successfully; the NewNAS codec/CLI CTest executable passed. Real-AMF interoperability and full Registration/PDU-session/user-plane regression remain NOT_RUN and are separate acceptance steps. The modified v3.2.6 source tree and its complete diff are not currently archived, so source-level equivalence to that unavailable tree is not claimed.

See [UPSTREAM.md](UPSTREAM.md), [AGENTS.md](AGENTS.md), and the [NewNAS patch](patches/newnas/0001-newnas-lcp1.patch).

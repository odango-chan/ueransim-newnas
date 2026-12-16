# UERANSIM NewNAS

An independent UE-side NewNAS UL/DL Cooperation extension for official UERANSIM v3.3.0.

This repository is the canonical source for the NewNAS implementation, reviewable source Patch, extension-level build harness, and unit tests. `env-ueransim` is a separate integration environment: after this extension is independently accepted, that repository will consume a versioned Patch Bundle and build it for its target Host. It must not maintain a second copy of the NewNAS implementation.

## Upstream baseline

- Upstream: [aligungr/UERANSIM](https://github.com/aligungr/UERANSIM)
- Tag: `v3.3.0`
- Commit: `6bf5a1a96aaef6ae8778b9d8b477ac6e2bbf8156`
- License: AGPL-3.0

The repository keeps the project-owned source delta as a reviewable patch and provides a build/test harness that materializes a complete working tree from the exact upstream commit. It does not mirror thousands of unchanged upstream files. The resulting working source tree is separate from `env-ueransim`.

## Scope and wire-validation rules

The implementation follows UERANSIM-FD-001 v0.14 and the NewNAS Protocol Specification v0.10.

- The implementation preserves the Owner-confirmed private NewNAS wire format: EPD `0x7E`, UL Message Type `0xE1`, and DL Message Type `0xE2`. The TS 24.501 V19.6.2 §9.7 range difference is recorded as an accepted project-specific deviation (OI-08); do not remap these values or introduce an alternate envelope. These values are not 3GPP-standard allocated 5GMM Message Types, and generic 5GMM standards conformance is not claimed.
- For Message ID `0x01`, UL UE Capability and OS Type are optional independently; DL Network Capability is optional. If a Capability IE is present, its value length must be 1..255 octets.
- Message ID `0x02` uses AP Container IE `0x71`. The current LCP-1 implementation requires this IE; protocol question OI-01 remains open, so this is an implementation-profile constraint, not a claim that the protocol question is resolved.
- A present AP Container must contain one or more complete entries. Both NAS encoding and decoding validate the nested Entry boundaries and flags; non-empty malformed raw bytes are not accepted. A zero-length application payload inside a complete Entry remains valid; an empty AP Container is not.
- AP Container Entry flags accept only the confirmed values `0x00`, `0x02`, and `0x04`. `DO_NOT_FRAGMENT` (`0x02`) requires `fragment_offset=0`. Other fragment offsets are preserved; the UE does not reassemble fragments.
- Duplicate optional IEs and IEs used with the wrong Message ID or direction are rejected.
- Entry format: `type / length / pti / payload_id / flags / fragment_offset / payload`.
- UL sends exactly one complete Entry per message with `flags=0x02` and `fragment_offset=0`; DL entries are parsed independently in wire order.
- The `nr-cli cooperation` command retains capability, intent/dialog/service shortcuts, raw type parsing, and UTF-8 payload joining.
- The UE reuses UERANSIM's existing NAS security path.

LCP-1 does **not** add UE-side UL fragmentation, DL cross-message reassembly, PendingRequest state, response correlation, response waiting, or retries. The gNB remains a transparent NAS transport path.

NewNAS is a vendor-specific extension, not a standardized 3GPP 6G NAS procedure.

## Cross-repository delivery

- `ueransim-newnas` owns the implementation Patch, extension-level tests, and eventual immutable Patch Bundle.
- The Bundle will carry a manifest with the extension version, source commit, compatible upstream commit, Patch list, and SHA-256.
- `env-ueransim` will pin and verify that Bundle in its integration lock, apply it only to a temporary source tree, and perform environment/Host/AMF validation.
- A candidate Bundle manifest (`bundle/manifest.json`, version `0.1.0-rc.1`) now pins the Patch SHA-256 and compatible upstream commit. CI packages it deterministically as a workflow artifact for integration validation; this is a candidate artifact, not a release, tag, or public distribution. The first-distribution license review remains pending. `env-ueransim` must consume the manifest and Patch from a commit-pinned source reference rather than copy the Patch.

## Build and test

Requirements: Git, CMake, a C++17 toolchain, and UERANSIM's normal Linux build dependencies.

```bash
bash scripts/build-newnas.sh
```

The script checks out the pinned upstream tag into `.work/ueransim`, verifies the exact commit, applies `patches/newnas/0001-newnas-lcp1.patch`, performs a fresh CMake configure (required because upstream uses recursive source globs), builds `nr-ue`, `nr-cli`, and `nr-gnb`, and runs the codec/CLI unit tests.

To use an existing pristine checkout instead:

```bash
UERANSIM_SOURCE_DIR=/path/to/UERANSIM-v3.3.0 bash scripts/build-newnas.sh
```

Before the first application, the script requires that checkout to be clean and at the pinned commit. If the patch is already applied, the script reconstructs the expected patched tree from upstream HEAD, requires a clean Git index, compares all patch-touched regular-file contents/modes, and checks the complete modified, untracked, and ignored path set. Symlink substitutions and any additional source delta are rejected.

## Current validation status

Round 3 implementation hardening adds the following checks:

- The UL NAS encode boundary enforces the LCP-1 profile: exactly one complete AP Container Entry, `flags=0x02`, and `fragment_offset=0`.
- DL encoding continues to allow multiple Entries and preserves wire order and the currently defined `0x00` / `0x04` offset values; no fragment reassembly or additional offset semantics are introduced.
- The already-patched source-tree verifier rejects staged index changes and symlink substitutions, in addition to extra modified, untracked, and ignored paths.
- CI includes negative tests for each source-tree tamper case and unit tests for the UL/DL encode boundaries and decimal CLI type parsing.

The current PR branch is **OPEN / Draft**. Check the PR's latest GitHub Actions runs for the exact branch-head build and unit-test result. CI covers the pinned upstream commit, Patch application, `nr-ue` / `nr-cli` / `nr-gnb` builds, and codec/CLI CTest; a passing CI run is not a real-AMF or target-Host E2E result.

OI-01 and OI-06 remain open and are not silently resolved by this implementation. The current LCP-1 AP Container requirement is an implementation-profile constraint, and the decoder's current optional-IE ordering behavior is not promoted to a protocol guarantee. The implementation continues to follow the Owner-confirmed NewNAS private profile for EPD `0x7E` / UL `0xE1` / DL `0xE2`; OI-08 is an accepted deviation, not an implementation blocker. No codepoint remapping or alternate envelope is part of this PR.

A candidate Patch Bundle (`0.1.0-rc.1`) is defined by the commit-pinned manifest plus its SHA-256-verified Patch. CI packages a deterministic candidate archive as an artifact; no release or tag is published. `env-ueransim` remains a separate integration consumer and must replace its duplicate implementation with the commit-pinned manifest/Patch consumption path after this extension is independently accepted and the first-distribution license review is complete. Real-AMF interoperability, specified WSL2 Host build, Registration/Authentication/Security Mode regression, successful Handler response, large DL response behavior, multi-UE isolation, PDU Session, and user-plane regression remain **NOT_RUN**. No GitHub approval has been applied; PR #1 remains **OPEN / Draft**.

The modified v3.2.6 source tree, its commit identifier, and complete diff are not archived. This project validates against the approved behavior description and preserved external NAS samples; it does not claim source-level equivalence with the unavailable modified source tree.

See [UPSTREAM.md](UPSTREAM.md), [AGENTS.md](AGENTS.md), and the [NewNAS Patch](patches/newnas/0001-newnas-lcp1.patch).

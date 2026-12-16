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

The implementation follows UERANSIM-FD-001 v0.11 and the NewNAS Protocol Specification v0.7.

- NAS message types `0xE1` (UL Cooperation) and `0xE2` (DL Cooperation) currently use EPD `0x7E`. This allocation is **BLOCKED by OI-08**: in [3GPP TS 24.501 V19.6.2 §9.7](https://www.etsi.org/deliver/etsi_ts/124500_124599/124501/19.06.02_60/ts_124501v190602p.pdf#page=865), 5GMM message types use the `01` bit-prefix range, while `0xE1/0xE2` have the `11` prefix associated with the 5GSM message-type range. This is a namespace/range mismatch, not an approved private 5GMM allocation. The protocol Owner must decide a compliant message-type allocation or dedicated envelope; do not change codepoints by guess.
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
- No release Bundle has been published from this Draft PR. Do not copy the Patch into `env-ueransim`.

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

Before the first application, the script requires that checkout to be clean and at the pinned commit. If the patch is already applied, the script reconstructs the expected patched tree from upstream HEAD and compares all patch-touched file contents/modes plus the complete modified, untracked, and ignored path set. It reuses the tree only when the NewNAS Patch is the exact and only source delta; extra local changes are rejected.

## Current validation status

The second-pass code review found two additional hardening gaps and both are now fixed: NAS encoders validate the nested AP Container Entry structure (not just outer IE presence/length), and the build harness verifies that an already-patched upstream tree contains exactly the NewNAS Patch with no extra modified, untracked, or ignored paths. Negative tests now also cover malformed nested containers and unknown Message IDs/IEs.

Implementation/test code commits: `526908f` and `1d693c4`. Build-harness hardening is at `28ea9c4`. GitHub Actions runs #49752802327 (push) and #49752805313 (pull request) passed on that validation head:

- Pinned upstream verification and Patch application passed.
- `nr-ue`, `nr-cli`, and `nr-gnb` built successfully.
- The NewNAS codec/CLI CTest target passed (1/1).
- The pre-applied source-tree tamper test correctly rejected an unrelated source edit.

The second-pass code review outcome is **CHANGES_REQUIRED / BLOCKED** by OI-08: the current `0xE1/0xE2` message types do not match the 5GMM message-type bit range under EPD `0x7E`. This requires an explicit protocol Owner decision and protocol-spec update; no codepoint or envelope was changed by guess. No GitHub approval was applied. PR #1 remains **OPEN / Draft**. OI-06 (receiver behavior for non-canonical optional-IE order) also remains unresolved and is not treated as a protocol decision. Real-AMF interoperability, specified WSL2 Host build, Registration/Security Mode regression, large DL response behavior, multi-UE isolation, PDU Session, and user-plane regression remain **NOT_RUN**. Passing CI is not an E2E result.

The modified v3.2.6 source tree, its commit identifier, and complete diff are not archived. This project validates against the approved behavior description and preserved external NAS samples; it does not claim source-level equivalence with the unavailable modified source tree.

See [UPSTREAM.md](UPSTREAM.md), [AGENTS.md](AGENTS.md), and the [NewNAS Patch](patches/newnas/0001-newnas-lcp1.patch).

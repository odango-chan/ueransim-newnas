# Repository working rules

## Project boundary

- This repository owns the canonical NewNAS UE Extension implementation, reviewable source Patch, extension-level tests, and reproducible build/test harness.
- The upstream source baseline is exactly `aligungr/UERANSIM@6bf5a1a96aaef6ae8778b9d8b477ac6e2bbf8156` (`v3.3.0`).
- `env-ueransim` is a separate integration environment. It must consume a versioned Patch Bundle from this repository; do not copy or maintain a second NewNAS Patch there.
- Do not describe NewNAS as a standardized 3GPP 6G NAS procedure. It is a vendor-specific extension.
- Treat the current authoritative NewNAS protocol specification v0.10 as the source of truth for EPD, Message Type, IE, and Entry semantics. The project Owner explicitly confirmed retaining EPD `0x7E`, UL `0xE1`, and DL `0xE2`; OI-08 is recorded as an accepted project-specific deviation from the TS 24.501 V19.6.2 §9.7 5GMM Message Type range. Preserve these values; do not remap codepoints or introduce another envelope. Do not claim these values are 3GPP-standard allocated 5GMM Message Types or claim generic 5GMM standards conformance.

## LCP-1 implementation constraints

- Implement only the documented UE-side UL/DL Cooperation behavior.
- Reuse UERANSIM's existing `NasMm::sendNasMessage()` and receive/decryption path. Do not change NAS algorithms, keys, COUNT handling, replay protection, or security-context behavior.
- Do not add a NewNAS-specific local security-context gate.
- Do not add UE-side UL fragmentation, DL cross-message reassembly, PendingRequest state, response correlation, response waiting, or retries.
- UL AP Container sends exactly one complete Entry with `flags=0x02` and `fragment_offset=0`; enforce this at the NAS encode boundary, not only in the UE convenience sender.
- Do not apply the UL single-Entry restriction to DL; DL may carry multiple Entries and must preserve wire order and defined field values.
- DL AP Container messages are parsed independently, in wire order. Do not sort entries or assemble fragments.
- Error entries use `type=0x1000`; their payload is UTF-8 text. Do not log ordinary business payload bytes by default.
- Keep the public CLI command name `cooperation`. Do not introduce public `newnas capability/send` commands.
- Preserve CLI type parsing for decimal, `0x` hexadecimal, and `0b` binary; preserve positional order and payload joining with spaces. Empty payload remains valid unless a newer approved design explicitly changes this.

## Wire validation

- For Message ID `0x01`, UL UE Capability and OS Type are optional independently; DL Network Capability is optional.
- A present UL UE Capability or DL Network Capability value must contain 1..255 octets. Reject zero-length values on both encode and decode.
- Keep IE scope directional and Message-ID-specific: UL Capability/OS Type only on UL Message ID `0x01`; DL Network Capability only on DL Message ID `0x01`; AP Container IE `0x71` only on Message ID `0x02`.
- Reject duplicate optional IEs and reject unknown optional IEs.
- The current LCP-1 implementation requires AP Container IE `0x71` on Message ID `0x02`. Protocol question OI-01 remains open; keep this as an implementation-profile rule and do not claim the protocol-level MUST/MAY question is resolved.
- A present AP Container must contain at least one complete Entry. An Entry may carry a zero-length application payload.
- Validate nested AP Container Entry structure at the NAS encode boundary as well as during decode; do not let a non-empty raw byte string bypass Entry length, flags, or offset validation.
- Accept only the confirmed AP Container flags values `0x00`, `0x02`, and `0x04`; reject all other values/combinations. `DO_NOT_FRAGMENT` (`0x02`) requires `fragment_offset=0`. Do not invent additional offset rules while OI-04 remains open.
- OI-06 remains open for non-canonical optional-IE order. Do not present the current decoder's ordering behavior as a protocol guarantee or change it without an explicit Owner decision.
- Malformed decode paths must release partially constructed NAS message objects before propagating errors.

## Upstream compatibility

- Do not modify `src/gnb/**` for NewNAS. gNB remains a transparent NAS transport path.
- Preserve v3.3.0 Registration behavior, including the upstream `extractSliceInfoAndModifyPdu()` path in `src/gnb/ngap/nas.cpp`.
- New `.cpp/.hpp` files are discovered by upstream recursive CMake globs. Always rerun CMake configure after applying the Patch.
- When a Patch is already applied to an external upstream checkout, the build harness must verify the complete source delta against a pristine archive of the pinned HEAD; require a clean Git index, reject symlink substitutions for patch targets, and reject extra modified, untracked, or ignored files.

## Evidence and review

- Keep exact NAS byte vectors, parser tests, build output, and test results.
- Distinguish unit tests, build validation, and real-AMF E2E validation. A passing unit test is not an E2E result.
- The modified v3.2.6 source tree and full diff are not archived. Do not claim source-level equivalence without recovering and independently reviewing that source.
- Keep implementation slices in Draft PRs until independently reviewed. Do not self-merge, release, tag, or publish.

# Repository working rules

## Project boundary

- This repository owns the NewNAS-enabled UERANSIM v3.3.0 source delta and its reproducible build/test harness.
- The upstream source baseline is exactly `aligungr/UERANSIM@6bf5a1a96aaef6ae8778b9d8b477ac6e2bbf8156`.
- `env-ueransim` remains a separate environment wrapper. Do not modify it, its pristine upstream snapshot, its build source, or its source-verification rules.
- Do not describe NewNAS as a standardized 3GPP 6G NAS procedure. It is a vendor-specific extension using private 5GMM message types `0xE1/0xE2`.

## LCP-1 implementation constraints

- Implement only the documented UE-side UL/DL Cooperation behavior.
- Reuse UERANSIM's existing `NasMm::sendNasMessage()` and receive/decryption path. Do not change NAS algorithms, keys, COUNT handling, replay protection, or security-context behavior.
- Do not add a NewNAS-specific local security-context gate.
- Do not add UE-side UL fragmentation, DL cross-message reassembly, PendingRequest state, response correlation, response waiting, or retries.
- UL AP Container sends exactly one complete entry with `flags=0x02` and `fragment_offset=0`.
- DL AP Container messages are parsed independently, in wire order. Do not sort entries or assemble fragments.
- Error entries use `type=0x1000`; their payload is UTF-8 text. Do not log ordinary business payload bytes by default.
- Keep the public CLI command name `cooperation`. Do not introduce public `newnas capability/send` commands.
- Preserve CLI type parsing for decimal, `0x` hexadecimal, and `0b` binary; preserve positional order and payload joining with spaces. Empty payload remains valid unless a newer approved design explicitly changes this.

## Upstream compatibility

- Do not modify `src/gnb/**` for NewNAS. gNB remains a transparent NAS transport path.
- Preserve v3.3.0 Registration behavior, including the upstream `extractSliceInfoAndModifyPdu()` path in `src/gnb/ngap/nas.cpp`.
- New `.cpp/.hpp` files are discovered by upstream recursive CMake globs. Always rerun CMake configure after applying the patch.

## Evidence and review

- Keep exact NAS byte vectors, parser tests, build output, and test results.
- Distinguish unit tests, build validation, and real-AMF E2E validation. A passing unit test is not an E2E result.
- The modified v3.2.6 source tree and full diff are not currently archived. Do not claim source-level equivalence without recovering and independently reviewing that source.
- Keep implementation slices in Draft PRs until independently reviewed. Do not self-merge, release, tag, or publish.

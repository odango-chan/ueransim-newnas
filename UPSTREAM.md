# Upstream baseline and provenance

## Pinned target

| Item | Value |
|---|---|
| Project | [aligungr/UERANSIM](https://github.com/aligungr/UERANSIM) |
| Target tag | `v3.3.0` |
| Target commit | `6bf5a1a96aaef6ae8778b9d8b477ac6e2bbf8156` |
| License at target tag | AGPL-3.0 |
| Comparison tag | `v3.2.6` |
| Comparison commit | `384636f4fcf46b8c86109790ff3e2cd242b53556` |

The official v3.2.6 tag is only an upstream comparison point. It is **not** the modified v3.2.6 NewNAS source tree.

## Source provenance limitation

The historical NewNAS migration document and real NAS samples describe the modified v3.2.6 behavior, but the modified source tree's exact commit and complete diff have not been archived. Therefore this project can validate against the documented behavior and preserved byte samples, but must not claim source-level equivalence with the unavailable modified source tree.

## Version comparison notes

The following UERANSIM files differ between the official v3.2.6 and v3.3.0 tags and must be treated as v3.3.0-native adaptation points:

- `src/lib/nas/enums.hpp`
- `src/lib/nas/msg.hpp`
- `src/lib/nas/msg.cpp`
- `src/lib/nas/encode.cpp`
- `src/lib/app/cli_cmd.hpp`
- `src/lib/app/cli_cmd.cpp`
- `src/ue/app/cmd_handler.cpp`
- `src/ue/nas/mm/mm.hpp`
- `src/ue/nas/mm/messaging.cpp`

The upstream `src/gnb/ngap/nas.cpp` also differs: v3.3.0 contains `extractSliceInfoAndModifyPdu()`, which is absent from official v3.2.6. This is an upstream Registration/NAS transport behavior difference, not a NewNAS change. NewNAS must not add gNB-specific parsing or forwarding logic; Registration regression must continue to cover this v3.3.0 behavior.

## License

UERANSIM v3.3.0 is licensed under AGPL-3.0. The official v3.2.6 tag used GPL-3.0; the license change between tags is material and must not be silently reverted. This repository includes the v3.3.0 license text and retains upstream attribution in the generated source tree.

## Materialization model

This repository stores the NewNAS source delta as a reviewable patch and provides a reproducible script to materialize a complete working source tree from the exact pinned upstream commit. The resulting source tree is built outside `env-ueransim`. No NewNAS patch queue or source changes are placed in `env-ueransim/upstream`.

# UERANSIM NewNAS

A maintained UERANSIM v3.3.0 derivative for the vendor-specific NewNAS UL/DL Cooperation extension.

## Upstream baseline

- Upstream: [aligungr/UERANSIM](https://github.com/aligungr/UERANSIM)
- Upstream tag: `v3.3.0`
- Upstream commit: `6bf5a1a96aaef6ae8778b9d8b477ac6e2bbf8156`
- Upstream license: GNU Affero General Public License v3.0 (AGPL-3.0)

The upstream source is retained as the complete baseline. NewNAS changes are maintained as ordinary, reviewable commits on top of that baseline; this repository is not an overlay or patch queue for `env-ueransim`.

## Scope

This project ports the existing UE-side NewNAS (UL/DL Cooperation) behavior to UERANSIM v3.3.0. The initial scope is defined by UERANSIM-FD-001 v0.5 and includes:

- NAS message types `0xE1` (UL Cooperation) and `0xE2` (DL Cooperation) under EPD `0x7E`.
- Direction-specific IE and AP Container encoding/decoding.
- One complete UL AP Container entry per message and independent parsing of each DL Cooperation message.
- Existing `nr-cli` `cooperation` command behavior.
- Reuse of UERANSIM's existing NAS security path.

The first implementation does **not** add UE-side UL fragmentation, cross-message DL reassembly, pending-request tracking, response correlation, response waiting, or retry logic. The gNB remains a transparent NAS transport path.

NewNAS is a vendor-specific extension; it is not represented as a standardized 3GPP 6G NAS procedure.

## Repository boundaries

- This repository owns the complete UERANSIM-derived source and NewNAS implementation.
- `env-ueransim` remains a separate environment wrapper. Its pristine upstream snapshot and build source are not modified by this project.
- `nas-codec` is used only as a protocol reference and cross-validation source, not as a C++ runtime dependency.

## Status

The repository is being initialized from the pinned upstream baseline. NewNAS implementation and target-version validation are tracked separately; no build or interoperability result should be inferred from the repository's creation.

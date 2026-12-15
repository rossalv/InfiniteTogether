#pragma once

namespace it::core {

inline constexpr const char* kModName = "InfiniteTogether";
// At most 96 characters (net::proto::kMaxStr): Hello carries it, and a longer one arrives cut
// short, so two equal builds warned "Peer runs mod ..." at every connect (Ross's PC, 2026-12-15).
inline constexpr const char* kModVersion =
    "0.12.0 (Phase 6: arenas, Elizabeth, skylines, rejoin, two copies, lobby Play, armory ready-up)";

// The exact BioShockInfinite.exe this build was verified against.
// Legacy Edition, Steam build 26635214, Changelist 29795, built 2026-11-12.
// Update this (and re-verify every signature in docs/signatures.md) after a game patch.
inline constexpr const char* kExpectedExeSha256 =
    "BFE69D104A1D83CB25EEE33155D31F57321D0CDDFB6E6DEFCDC533488CA876C4";
inline constexpr const char* kExpectedBuildDesc = "Legacy Edition, Steam build 26635214, CL 29795";

}  // namespace it::core

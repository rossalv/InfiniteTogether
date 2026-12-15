#pragma once

namespace it::core {

inline constexpr const char* kModName = "InfiniteTogether";
inline constexpr const char* kModVersion = "0.12.0 (Phase 6, all four arenas, Elizabeth, skylines, rejoin, installer, two copies on one PC, Play from the lobby, armory ready-up)";

// The exact BioShockInfinite.exe this build was verified against.
// Legacy Edition, Steam build 26635214, Changelist 29795, built 2026-11-12.
// Update this (and re-verify every signature in docs/signatures.md) after a game patch.
inline constexpr const char* kExpectedExeSha256 =
    "BFE69D104A1D83CB25EEE33155D31F57321D0CDDFB6E6DEFCDC533488CA876C4";
inline constexpr const char* kExpectedBuildDesc = "Legacy Edition, Steam build 26635214, CL 29795";

}  // namespace it::core

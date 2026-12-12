#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "game/gait.h"
#include "game/ident.h"
#include "net/protocol.h"

// How an enemy walks, read on the PC that runs its AI and replayed on the other PC's copy of it
// (Phase 6, CopyMode 2: a copy whose AI is suspended keeps its animation, and its legs follow
// its movement model, XPawn.ActionModel.MovementModel).
//
// Source for what to read and write: the published notes of another BioShock Infinite co-op
// project, measured there on another exe build (Steam build 10404041):
//   https://github.com/cranebeaker/coop-anything  games/bioshock-infinite/NOTES.md
//   ("Host-authoritative enemies" v20, "Enemy locomotion, stops and turns on the client" v24-v26)
// Every class and field below is looked up by name through reflection on this build (the names
// were checked against this exe's class dump, 2026-12-12); a part whose names are missing is
// switched off and logged, and every write first checks that the object is of the class that
// declares the field.
//
// Sender (any thread, guarded reads): Read() gives an enemy's Gait (is it accelerating, has its
// movement model arrived, pedal / move type / intent), whether it crouches, and its floating
// section.
//
// Receiver (game thread), every frame for each suspended copy, Apply():
// - standing (gait.h Idle: the sender's enemy is not accelerating): HasArrived and
//   bMovementIsFrozen, no manual steering, zero Acceleration;
// - walking: bManualSteeringMode toward a point one second ahead along the sender's velocity
//   (TargetLocation and ManualSteeringModeDestination), Acceleration along it, and the sender's
//   pedal type (backward walking), move type, intent and bManageSmartCombatTrackPedalMoveType;
// - the face tracker's target (ActionModel.FaceTracker.TrackTargetEntries) is cleared: it is the
//   target the copy's own AI had picked (our player), and the action graph keeps turning the
//   copy toward it. It is put back when the copy returns to its AI;
// - the aim and look trackers' targets get TurnToThresholdOverride 180 (no turning on the spot
//   toward them); back to -1 on release;
// - while any copy is steered, every XAction_TurnTo's MoveDirectionTurnTresholdDeg is 180 (the
//   action is shared by all enemies and read live): a walking copy is not turned on the spot
//   because its heading and its steering direction disagree. Restored when none is steered.
namespace it::game::steer {

namespace proto = net::proto;

// What Apply may do ([Combat] CopySteer in InfiniteTogether.ini, a bit mask, default all; the
// dev command "steer <mask>" changes it while the game runs). Kill switches for in-game tests.
inline constexpr int kOptGait = 1;        // the sender's pedal / move type / intent / arrived bits
inline constexpr int kOptTrackers = 2;    // face target cleared, aim and look turn thresholds
inline constexpr int kOptTurnBlock = 4;   // XAction_TurnTo.MoveDirectionTurnTresholdDeg = 180
inline constexpr int kOptManualDest = 8;  // also write ManualSteeringModeDestination
inline constexpr int kOptCrouch = 16;     // raise a standing copy of a crouching enemy (all copy modes)
inline constexpr int kOptAll = 31;
int Options();
void SetOptions(int mask);  // not saved

// Sampler thread: resolves the fields (a few object-table scans, so never on the game thread)
// and, while copies are steered, finds the XAction_TurnTo objects for the turn block. Call at
// the sampler's rate; cheap once resolved.
void Tick();

// ---- sender ------------------------------------------------------------------------------------
struct Walk {
  proto::Gait gait;
  bool crouched = false;
  int section = -1;  // Actor.XFloatingSectionIndex; -1 = not read
};
// Any thread, guarded reads. `pawn`: a live XPawn (the caller checked). `own_ai`: this PC's AI
// drives it; false for a pawn this PC holds as a copy (its gait would be what Apply wrote, so
// only the section and the crouch are read). All defaults before Tick() has resolved the fields.
Walk Read(uintptr_t pawn, bool own_ai);

// ---- receiver (game thread only) ---------------------------------------------------------------
// Per steered pawn; kept by the caller with its record of the held pawn.
struct State {
  gait::Decider decider;
  bool begun = false;        // Apply ran for this pawn since the last Release
  bool logged = false;
  float accel_rate = 0;      // Pawn.AccelRate (0 = not read yet)
  uint64_t trackers_at = 0;  // last tracker pass
  // The movement model's gait fields as they were before we wrote them (put back on release).
  bool model_saved = false;
  gait::Model saved_model;
  // Face tracker targets we cleared.
  struct FaceTarget {
    int32_t handle = 0;  // the entry's Handle (its index if entries have none)
    ident::Ref actor;
  };
  std::vector<FaceTarget> face;
  bool thresholds = false;  // aim/look overrides were written
};

struct Input {
  float loc[3] = {};  // where the copy was just put, in floating section `section`
  float vel[3] = {};  // the sender's Actor.Velocity
  int32_t yaw = 0;
  proto::Gait gait;   // the sender's (all zero: none sent)
  int section = -1;   // the floating section `loc` is in (-1: the copy's own)
};
// Every frame for a copy whose AI is suspended. `pawn`: a live XPawn (the caller checked).
void Apply(uintptr_t pawn, State& st, const Input& in, uint64_t now_ms);
// The copy goes back to its own AI (or dies): no leftover steering. `pawn` is still live.
void Release(uintptr_t pawn, State& st);
// Once per frame (more often is harmless), also in frames without any Apply: keeps the turn
// block on while copies are steered and takes it off after.
void EndFrame(uint64_t now_ms);

// How far a copy must be raised above the sender's position: the sender's enemy crouches and
// this pawn stands (gait.h CrouchLift). `sender_crouch`: 0 standing .. 1 crouching, taken from
// the same interpolated pose as the position (interp.h), so the lift and the position change
// together. 0 if unknown or switched off. Guarded reads.
float CrouchLift(uintptr_t pawn, float sender_crouch);
// Actor.XFloatingSectionIndex of `pawn`; -1 if not read. Guarded reads.
int SectionOf(uintptr_t pawn);

struct Stats {
  bool resolved = false;
  std::string parts;         // what was found, e.g. "steer gait trackers turn crouch section"
  int steered = 0, idle = 0;  // copies steered in the last frame, and how many of them stand
  uint32_t starts = 0, stops = 0;  // stand -> walk and walk -> stand switches, all copies
  uint32_t with_gait = 0;     // of the steered copies, how many get a Gait from the other PC
  uint32_t face_cleared = 0;  // face tracker targets cleared so far
  int turn_actions = 0;       // XAction_TurnTo objects held at 180 right now
};
Stats GetStats();

}  // namespace it::game::steer

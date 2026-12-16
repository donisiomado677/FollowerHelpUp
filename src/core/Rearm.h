#pragma once
// When to switch a helper's combat area back on after the engine has given
// it up. A probe in stability-14 ([Probe] AreaRearm); always on since the
// user's play of 2026-12-16: without it the area died, no helper came and
// the player died; with it 12 falls of 12 were raised with no order.
//
// The engine gives up an area whose way in it finds out of reach: one
// failed path and the area is off for as long as that combat controller
// lives (research 2026-12-16, I1-I4: nothing but a constructor or a load
// switches it back on). This decides, from what one look sees, whether to
// switch it on again now. Each switch costs the engine a path search and
// drops what the helper was walking to, so not every look:
//
//   - at the start of a run, at once, if it is off;
//   - after it drops during the run: 1 s later, then 2 s, then 4 s;
//   - never again this run after three of those, or after it has dropped
//     twice with the helper no nearer than when it was put back -- a wall
//     or a ledge, not a crowd.
//
// The game side reads the flag and writes it (game/CombatArea.cpp). No
// Skyrim.

namespace fhu
{

// Seconds after a drop before the area is put back: the first, second and
// third time this run.
inline constexpr double kRearmDelays[] = {1.0, 2.0, 4.0};
// Nearer by less than this since it was put back: no progress.
inline constexpr float kRearmProgress = 32.0f;
// Drops without progress before it is left off.
inline constexpr int kRearmStillDrops = 2;

struct RearmState
{
    bool lastValid{true};
    int timedRearms{0};
    int stillDrops{0};
    double dueAt{-1.0};          // when to put it back; below zero: nothing due
    float distanceAtRearm{-1.0f}; // below zero: never put back this run
    bool givenUp{false};
};

struct RearmSeen
{
    bool runStart{false}; // the first look of a run
    bool valid{true};     // the engine's word on the area now
    double now{0.0};
    float distance{0.0f}; // from the helper to the one they run to
};

struct RearmStep
{
    bool rearm{false};  // switch it back on now
    bool dropped{false}; // it went off since the last look
    bool gaveUp{false};  // this look decided to leave it off for the run
};

// One look. `state` carries over from look to look within a run; a run
// start begins it afresh.
[[nodiscard]] RearmStep StepRearm(RearmState &state, const RearmSeen &seen) noexcept;

} // namespace fhu

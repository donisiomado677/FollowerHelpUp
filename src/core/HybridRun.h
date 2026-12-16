#pragma once
// The hybrid run to the fallen player ([Probe] RunOrder 5, asked by the user
// 2026-12-16). A helper on their way is led by the combat area first, and
// fights as they go (game/CombatArea.h). Only once they have come no closer
// for a moment does the order to run there take over (game/RunOrder.h): out
// of the fight, straight to the player. They are let go again as they
// cross a ring round the fallen, and the area leads them the last of the
// way, fighting.
//
//   - The moment grows with how long the player waits down (the menu's
//     "wait for a helper", 5 to 60 s): 1.5 s at the default 20, 3.5 s at
//     60, never under 1 s or over 4 s. The user's own numbers: 1-2 s for
//     20, 3-4 for 60.
//   - "Closer" is closer than the best yet by 32 units, as the walk's own
//     stall counts it (core/Approach.h); but on the clock of play time,
//     staggers and all. The walk's own clock stands still while they are
//     knocked about, and a staggered helper is the one the order is for.
//   - Two orders a run at most, and one let-go at the ring: the second
//     order runs them all the way, so a helper stuck on the ring's edge
//     is not switched in and out of the order at every step.
//   - An order begun inside the ring runs all the way too: there is no
//     ring left to cross.
//
// No Skyrim.

#include <cstdint>

namespace fhu
{

inline constexpr double kHybridStuckMinSeconds = 1.0;
inline constexpr double kHybridStuckMaxSeconds = 4.0;
inline constexpr float kHybridProgress = 32.0f;
inline constexpr int kHybridMaxOrders = 2;
// How much later than the hybrid's own moment the walk's stall gives a run
// up while the area leads: two looks, so the order always comes first.
inline constexpr double kHybridStallMargin = 1.0;

// The ring's radius round the fallen, in units ([Probe] HybridRing). Small
// by default: in the user's play of 2026-12-16 with the area alone, the
// helpers stood stuck as often 200-400 units from the player as further
// off (75 of 200 looks there, 37 of 92 at 400-600), so every unit the
// area leads them is a unit they may stand in. 200 is the reach: the order
// then runs all the way, as in RunOrder 3.
inline constexpr float kHybridRingDefault = 400.0f;
inline constexpr float kHybridRingMin = 200.0f;
inline constexpr float kHybridRingMax = 2000.0f;

// The moment without coming closer after which the order takes over, by
// the player's wait in seconds.
[[nodiscard]] double HybridStuckSeconds(double waitSeconds) noexcept;

// The walk's own stall (core/Approach.h) for the moment: under the order,
// its usual 3 s; led by the area, later than the hybrid's moment, so that a
// helper stuck in the fight is ordered over rather than given up.
[[nodiscard]] double HybridWalkStallSeconds(bool ordered, double stuckSeconds) noexcept;

enum class HybridMove : std::uint8_t
{
    Keep,   // as they are: led by the area, or under the order
    Order,  // stuck: the order takes over
    Release // under the order and inside the ring: let go to the area
};

[[nodiscard]] const char *ToString(HybridMove move) noexcept;

struct HybridRun
{
    float bestDistance{0.0f}; // the closest they have been since the last switch
    double progressAt{0.0};   // when they last came closer by kHybridProgress
    int orders{0};            // orders given this run, the one at the start too
    bool ringExit{false};     // the order standing is let go at the ring
    bool released{false};     // let go at the ring once this run
};

// A run begun `distance` from the fallen. `ordered`: under an order already,
// left standing from the rest after a run given up; it is let go at the
// ring, as the run's first.
[[nodiscard]] HybridRun BeginHybrid(double now, float distance, bool ordered) noexcept;

// An order given at the start of the run, before the area has had its
// moment: there was no area to lead them, or they had no fight of their own
// for it to lead them in. Counted as the run's first; let go at the ring.
void NoteHybridOrderAtStart(HybridRun &run, double now, float distance, float ring) noexcept;

// What one look sees.
struct HybridSeen
{
    bool ordered{false}; // under the order now
    float distance{0.0f};
    float ring{kHybridRingDefault};
    double stuckSeconds{1.5};
};

// The move from what is seen; keeps the run's account.
[[nodiscard]] HybridMove StepHybrid(HybridRun &run, const HybridSeen &seen, double now) noexcept;

} // namespace fhu

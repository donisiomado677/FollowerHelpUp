// Our own code, first written in our fork of Follower Tactics (branch helpup-prompt).
#pragma once
// A follower running through the fight to one of the party who is down
// (core/HelpUp.h). The game draws them there -- a combat area of the engine's
// own kind, centred on the fallen, so the combat AI takes them over without
// leaving the fight (game/CombatArea.h) -- and each tick asks this what comes
// next: there, keep going, or let go. Written first for a follower walking
// over to hand a potion, which is why the one walking is "the giver" here.
// No Skyrim.

#include <cstdint>

namespace fhu
{

// How long a follower is drawn before it is given up, by how far they have to
// go. Measured in the game: a follower crosses a fight at 230-270 units a
// second running, and nearer 110 while blocking or drinking on the way; the
// allowance is the slow pace plus a moment to turn, within a floor and a
// ceiling, so a long walk is not cut off halfway and one that cannot get
// there (a ledge, water, a door) is back to their own fight soon. The
// ceiling is 20 s here (12 s in the fork): the furthest a follower may be
// asked to run is 3072 units, and at 12 s they would not have made it.
//
// The floor and the moment to turn were 4 s and 2 s until 2026-12-12: a
// follower 360 units off, in the middle of an exchange, was still on her way
// when 4.4 s ran out. Breaking off a fight takes longer than turning round.
inline constexpr double kApproachBaseSeconds = 4.0;
inline constexpr double kApproachUnitsPerSecond = 150.0;
inline constexpr double kApproachMinSeconds = 8.0;
inline constexpr double kApproachMaxSeconds = 20.0;

// While the giver is knocked about -- staggered, knocked down, ragdolled --
// the walk's clocks stand still, up to this much in all, so a follower
// thrown by a mammoth is not given up for lying in the grass, and one that
// never stands up again still lets go.
inline constexpr double kMaxPausedSeconds = 6.0;

// The engine says "out of combat" for a moment and back again -- after a
// menu closes, between targets: the walk outlasts a blink of it.
inline constexpr double kCombatGraceSeconds = 1.5;

// A walk that has not come closer by this much in this long is stuck, not
// slow: given up before its deadline.
inline constexpr double kStallSeconds = 3.0;
inline constexpr float kStallProgress = 32.0f;

[[nodiscard]] double ApproachSecondsFor(float distance, double maxSeconds = kApproachMaxSeconds) noexcept;

enum class ApproachEnd : std::uint8_t
{
    None,       // still walking
    Arrived,    // within reach
    Timeout,    // not there in time
    Stalled,    // not getting any closer
    TargetGone, // the one it was for is dead or unloaded
    GiverDown,  // the giver is bleeding out, dead or unloaded
    CombatOver, // the fight ended; the area is a fight's
    Abandoned   // the save or a load ended it
};

[[nodiscard]] const char *ToString(ApproachEnd end) noexcept;

// Whether the giver should rest from walking after this end (above).
[[nodiscard]] bool RestsAfter(ApproachEnd end) noexcept;

// What was asked, and what the walk has come to so far.
struct ApproachState
{
    double startedAt{0.0};
    double deadline{0.0};
    float bestDistance{0.0f};      // the closest they have been
    double progressAt{0.0};        // when they last came closer by kStallProgress
    double outOfCombatSince{-1.0}; // when the giver was first seen out of the fight; -1 while in it
    double lastAt{0.0};            // the last step, for the time the giver was knocked about
    double pausedFor{0.0};         // how long the clocks have stood still in all
    // How long without coming closer is a stall: kStallSeconds, or longer
    // where something else should act first (core/HybridRun.h).
    double stallSeconds{kStallSeconds};
};

[[nodiscard]] ApproachState BeginApproach(double now, float distance, double maxSeconds = kApproachMaxSeconds) noexcept;

// What the game reads each tick while the walk lasts.
struct ApproachSeen
{
    bool targetPresent{true}; // alive, loaded
    float distance{0.0f};     // giver to target, centre to centre
    bool giverAble{true};     // alive, loaded, not bleeding out
    bool giverInCombat{true};
    bool giverKnocked{false};   // staggered, knocked down or ragdolled: not walking, through no fault of the walk
};

// The way over changed (an order given or let go, core/HybridRun.h): the
// stall is counted afresh from here, as if they had just come closer.
void RestartStall(ApproachState &state, double now, float distance) noexcept;

// The step from what is seen; keeps the state's account of the walk.
// Arrival is asked before the clock, so one who reaches them on the
// deadline's own tick is still there; everything that makes the walk
// impossible is asked before arrival.
[[nodiscard]] ApproachEnd AdvanceApproach(ApproachState &state, const ApproachSeen &seen, double now,
                                          float reach) noexcept;

} // namespace fhu

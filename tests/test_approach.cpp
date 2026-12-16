// Our own code, first written in our fork of Follower Tactics (branch helpup-prompt).
// A follower walking to the one a potion is for (core/Approach.h). No Skyrim.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "core/Approach.h"

#include <string>

using namespace fhu;

namespace
{

constexpr float kReach = 256.0f;

ApproachSeen Walking(float distance = 800.0f)
{
    ApproachSeen seen;
    seen.distance = distance;
    return seen;
}

} // namespace

TEST_CASE("a walk keeps going until the giver is within reach", "[approach]")
{
    ApproachState state = BeginApproach(100.0, 800.0f);
    REQUIRE(state.startedAt == 100.0);
    REQUIRE(state.deadline == 100.0 + ApproachSecondsFor(800.0f));

    REQUIRE(AdvanceApproach(state, Walking(800.0f), 100.5, kReach) == ApproachEnd::None);
    REQUIRE(AdvanceApproach(state, Walking(300.0f), 102.0, kReach) == ApproachEnd::None);
    REQUIRE(AdvanceApproach(state, Walking(256.0f), 102.5, kReach) == ApproachEnd::Arrived);
    REQUIRE(AdvanceApproach(state, Walking(40.0f), 103.0, kReach) == ApproachEnd::Arrived);
}

TEST_CASE("the time allowed grows with the distance, within bounds", "[approach]")
{
    REQUIRE(ApproachSecondsFor(0.0f) == kApproachMinSeconds);
    REQUIRE(ApproachSecondsFor(300.0f) == kApproachMinSeconds);
    REQUIRE(ApproachSecondsFor(900.0f) == 4.0 + 900.0 / 150.0);
    REQUIRE(ApproachSecondsFor(1500.0f) == 4.0 + 1500.0 / 150.0);
    // The furthest a slider goes: 4 + 3072 / 150 = 24.5, held to the ceiling.
    REQUIRE(kApproachMaxSeconds == 20.0);
    REQUIRE(ApproachSecondsFor(1536.0f) == Catch::Approx(14.24));
    REQUIRE(ApproachSecondsFor(3072.0f) == kApproachMaxSeconds);
    REQUIRE(ApproachSecondsFor(5000.0f) == kApproachMaxSeconds);
    // Measured in the game: 1529 units took longer than the old six seconds.
    REQUIRE(ApproachSecondsFor(1529.0f) > 6.0);
}

TEST_CASE("a short run is given the time it takes to break off a fight", "[approach]")
{
    // Seen in play 2026-12-12: 360 units from the fallen and in the middle
    // of an exchange, a follower had 4.4 s, was still on her way when they
    // ran out, and rested five more with the fallen lying there.
    REQUIRE(kApproachMinSeconds == 8.0);
    REQUIRE(ApproachSecondsFor(360.0f) == 8.0);
    REQUIRE(ApproachSecondsFor(880.0f) == Catch::Approx(4.0 + 880.0 / 150.0));
}

TEST_CASE("a walk that does not get there in time is given up", "[approach]")
{
    ApproachState state = BeginApproach(0.0, 900.0f); // 10 s allowed
    // Closing steadily, but not fast enough.
    float d = 900.0f;
    // Half-second steps to 9.5 s, counted whole so the clock does not drift.
    for (int step = 0; step < 20; ++step)
    {
        REQUIRE(AdvanceApproach(state, Walking(d), step * 0.5, kReach) == ApproachEnd::None);
        d -= 30.0f;
    }
    REQUIRE(AdvanceApproach(state, Walking(d), 10.0, kReach) == ApproachEnd::Timeout);
    REQUIRE(RestsAfter(ApproachEnd::Timeout));
}

TEST_CASE("arrival on the deadline's own tick still gives", "[approach]")
{
    ApproachState state = BeginApproach(0.0, 300.0f);
    REQUIRE(AdvanceApproach(state, Walking(100.0f), state.deadline, kReach) == ApproachEnd::Arrived);
}

TEST_CASE("a walk that gets no closer is given up before its deadline", "[approach]")
{
    ApproachState state = BeginApproach(0.0, 1200.0f);
    REQUIRE(AdvanceApproach(state, Walking(1200.0f), 1.0, kReach) == ApproachEnd::None);
    REQUIRE(AdvanceApproach(state, Walking(1190.0f), 2.0, kReach) == ApproachEnd::None);
    REQUIRE(AdvanceApproach(state, Walking(1210.0f), 2.9, kReach) == ApproachEnd::None);
    REQUIRE(AdvanceApproach(state, Walking(1195.0f), 3.0, kReach) == ApproachEnd::Stalled);
    REQUIRE(RestsAfter(ApproachEnd::Stalled));
}

TEST_CASE("coming closer keeps a walk from stalling", "[approach]")
{
    ApproachState state = BeginApproach(0.0, 1200.0f);
    // Blocking for a while, then on again: progress resets the stall clock.
    REQUIRE(AdvanceApproach(state, Walking(1200.0f), 2.5, kReach) == ApproachEnd::None);
    REQUIRE(AdvanceApproach(state, Walking(1100.0f), 2.9, kReach) == ApproachEnd::None);
    REQUIRE(AdvanceApproach(state, Walking(1100.0f), 5.5, kReach) == ApproachEnd::None);
    REQUIRE(AdvanceApproach(state, Walking(1000.0f), 5.8, kReach) == ApproachEnd::None);
    REQUIRE(state.bestDistance == 1000.0f);
}

TEST_CASE("a walk's stall can be set later and is counted afresh when the way over changes", "[approach]")
{
    // The hybrid run (core/HybridRun.h) wants its own moment to come first.
    ApproachState state = BeginApproach(0.0, 1200.0f);
    REQUIRE(state.stallSeconds == kStallSeconds);
    state.stallSeconds = 4.5;
    REQUIRE(AdvanceApproach(state, Walking(1200.0f), 3.5, kReach) == ApproachEnd::None);
    REQUIRE(AdvanceApproach(state, Walking(1200.0f), 4.4, kReach) == ApproachEnd::None);
    // An order given: 3 s again, from now, from where they stand.
    RestartStall(state, 4.4, 1210.0f);
    state.stallSeconds = kStallSeconds;
    REQUIRE(state.bestDistance == 1210.0f);
    REQUIRE(AdvanceApproach(state, Walking(1200.0f), 7.3, kReach) == ApproachEnd::None);
    REQUIRE(AdvanceApproach(state, Walking(1200.0f), 7.4, kReach) == ApproachEnd::Stalled);
}

TEST_CASE("a walk with nothing left to do ends before it arrives", "[approach]")
{
    ApproachState state = BeginApproach(0.0, 800.0f);

    ApproachSeen gone = Walking(50.0f);
    gone.targetPresent = false;
    REQUIRE(AdvanceApproach(state, gone, 1.0, kReach) == ApproachEnd::TargetGone);

    ApproachSeen down = Walking(50.0f);
    down.giverAble = false;
    REQUIRE(AdvanceApproach(state, down, 1.0, kReach) == ApproachEnd::GiverDown);

    for (const auto end :
         {ApproachEnd::Arrived, ApproachEnd::TargetGone, ApproachEnd::GiverDown, ApproachEnd::CombatOver})
        REQUIRE_FALSE(RestsAfter(end));
}

TEST_CASE("a blink out of the fight does not end the walk", "[approach]")
{
    ApproachState state = BeginApproach(0.0, 1000.0f);
    ApproachSeen out = Walking(900.0f);
    out.giverInCombat = false;
    REQUIRE(AdvanceApproach(state, out, 1.0, kReach) == ApproachEnd::None);
    out.distance = 850.0f;
    REQUIRE(AdvanceApproach(state, out, 2.0, kReach) == ApproachEnd::None);
    // Back in the fight: the blink is forgotten.
    REQUIRE(AdvanceApproach(state, Walking(800.0f), 2.4, kReach) == ApproachEnd::None);
    REQUIRE(state.outOfCombatSince < 0.0);
    out.distance = 750.0f;
    REQUIRE(AdvanceApproach(state, out, 3.0, kReach) == ApproachEnd::None);
    out.distance = 700.0f;
    REQUIRE(AdvanceApproach(state, out, 4.0, kReach) == ApproachEnd::None);
}

TEST_CASE("the fight ending lets go of the walk, unless they are there", "[approach]")
{
    ApproachState state = BeginApproach(0.0, 1000.0f);
    ApproachSeen over = Walking(800.0f);
    over.giverInCombat = false;
    REQUIRE(AdvanceApproach(state, over, 1.0, kReach) == ApproachEnd::None);
    over.distance = 750.0f;
    REQUIRE(AdvanceApproach(state, over, 1.0 + kCombatGraceSeconds, kReach) == ApproachEnd::CombatOver);
    over.distance = 100.0f;
    REQUIRE(AdvanceApproach(state, over, 4.0, kReach) == ApproachEnd::Arrived);
}

TEST_CASE("every end of a walk says what it was", "[approach]")
{
    for (const auto end :
         {ApproachEnd::None, ApproachEnd::Arrived, ApproachEnd::Timeout, ApproachEnd::Stalled, ApproachEnd::TargetGone,
          ApproachEnd::GiverDown, ApproachEnd::CombatOver, ApproachEnd::Abandoned})
        REQUIRE(std::string(ToString(end)) != "?");
}

TEST_CASE("the clocks stand still while the giver is knocked about, within an allowance", "[approach]")
{
    ApproachState state = BeginApproach(0.0, 1200.0f, 12.0);
    const double deadline = state.deadline;
    ApproachSeen knocked = Walking(1200.0f);
    knocked.giverKnocked = true;
    // Down for 4 s: not stalled, and the deadline moves on by as long.
    for (int step = 1; step <= 8; ++step)
        REQUIRE(AdvanceApproach(state, knocked, step * 0.5, kReach) == ApproachEnd::None);
    REQUIRE(state.deadline == deadline + 4.0);
    REQUIRE(state.pausedFor == 4.0);
    // Up again and walking.
    REQUIRE(AdvanceApproach(state, Walking(1100.0f), 4.5, kReach) == ApproachEnd::None);

    // Never getting up: the allowance runs out, and the walk is let go.
    ApproachState stuck = BeginApproach(0.0, 1200.0f, 12.0);
    ApproachEnd end = ApproachEnd::None;
    int step = 1;
    for (; step < 60 && end == ApproachEnd::None; ++step)
        end = AdvanceApproach(stuck, knocked, step * 0.5, kReach);
    REQUIRE(end == ApproachEnd::Stalled);
    REQUIRE(stuck.pausedFor == kMaxPausedSeconds);
    REQUIRE(step * 0.5 < 12.0);
}


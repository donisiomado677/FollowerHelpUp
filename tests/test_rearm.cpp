// [Probe] AreaRearm (core/Rearm.h): when a combat area the engine gave up is
// switched back on.

#include "core/Rearm.h"

#include <catch2/catch_test_macros.hpp>

using fhu::RearmSeen;
using fhu::RearmState;
using fhu::StepRearm;

namespace
{
RearmSeen Look(double now, bool valid, float distance, bool runStart = false)
{
    return RearmSeen{runStart, valid, now, distance};
}
} // namespace

TEST_CASE("rearm: an area off at the start of a run is put back at once")
{
    RearmState state;
    const auto step = StepRearm(state, Look(0.0, false, 900.0f, true));
    REQUIRE(step.rearm);
    REQUIRE_FALSE(step.dropped);
}

TEST_CASE("rearm: an area on at the start of a run is left alone")
{
    RearmState state;
    REQUIRE_FALSE(StepRearm(state, Look(0.0, true, 900.0f, true)).rearm);
    REQUIRE_FALSE(StepRearm(state, Look(0.5, true, 850.0f)).rearm);
}

TEST_CASE("rearm: after a drop it waits 1 s, then 2 s, then 4 s, and then leaves it off")
{
    RearmState state;
    float distance = 1000.0f;
    REQUIRE_FALSE(StepRearm(state, Look(0.0, true, distance, true)).rearm);
    double now = 0.0;
    for (const double delay : fhu::kRearmDelays)
    {
        now += 0.5;
        distance -= 100.0f; // getting nearer every time: not a wall
        const auto drop = StepRearm(state, Look(now, false, distance));
        REQUIRE(drop.dropped);
        REQUIRE_FALSE(drop.rearm);
        REQUIRE_FALSE(StepRearm(state, Look(now + delay - 0.1, false, distance)).rearm);
        now += delay;
        REQUIRE(StepRearm(state, Look(now, false, distance)).rearm);
        now += 0.5;
        distance -= 100.0f;
        REQUIRE_FALSE(StepRearm(state, Look(now, true, distance)).rearm);
    }
    const auto fourth = StepRearm(state, Look(now + 0.5, false, distance - 100.0f));
    REQUIRE(fourth.dropped);
    REQUIRE(fourth.gaveUp);
    REQUIRE_FALSE(StepRearm(state, Look(now + 10.0, false, distance - 100.0f)).rearm);
}

TEST_CASE("rearm: two drops with the helper no nearer than when it was put back -- left off")
{
    RearmState state;
    REQUIRE(StepRearm(state, Look(0.0, false, 500.0f, true)).rearm); // put back at 500
    const auto first = StepRearm(state, Look(0.5, false, 495.0f));    // dropped, 5 nearer
    REQUIRE(first.dropped);
    REQUIRE_FALSE(first.gaveUp);
    REQUIRE(StepRearm(state, Look(1.5, false, 495.0f)).rearm); // put back at 495
    const auto second = StepRearm(state, Look(2.0, false, 490.0f));
    REQUIRE(second.dropped);
    REQUIRE(second.gaveUp);
    REQUIRE_FALSE(StepRearm(state, Look(9.0, false, 490.0f)).rearm);
}

TEST_CASE("rearm: a new run starts over, whatever the last one gave up")
{
    RearmState state;
    state.givenUp = true;
    state.timedRearms = 3;
    REQUIRE(StepRearm(state, Look(20.0, false, 800.0f, true)).rearm);
    REQUIRE_FALSE(state.givenUp);
    REQUIRE(state.timedRearms == 0);
}

TEST_CASE("rearm: an area that stays on is never touched")
{
    RearmState state;
    (void)StepRearm(state, Look(0.0, true, 900.0f, true));
    for (int i = 1; i < 40; ++i)
    {
        const auto step = StepRearm(state, Look(i * 0.5, true, 900.0f - i * 10.0f));
        REQUIRE_FALSE(step.rearm);
        REQUIRE_FALSE(step.dropped);
    }
}

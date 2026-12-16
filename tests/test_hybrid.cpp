// The hybrid run to the fallen player (core/HybridRun.h): led by the area,
// ordered over when stuck, let go at the ring. No Skyrim.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "core/Approach.h"
#include "core/HybridRun.h"

#include <string_view>

using namespace fhu;

namespace
{

constexpr float kRing = 400.0f;

HybridSeen Led(float distance, double stuckSeconds = 1.5)
{
    HybridSeen seen;
    seen.ordered = false;
    seen.distance = distance;
    seen.ring = kRing;
    seen.stuckSeconds = stuckSeconds;
    return seen;
}

HybridSeen Ordered(float distance, double stuckSeconds = 1.5)
{
    HybridSeen seen = Led(distance, stuckSeconds);
    seen.ordered = true;
    return seen;
}

} // namespace

TEST_CASE("hybrid: the moment stuck grows with the player's wait -- 1.5 s at 20 and 3.5 s at 60", "[hybrid]")
{
    REQUIRE(HybridStuckSeconds(20.0) == Catch::Approx(1.5));
    REQUIRE(HybridStuckSeconds(60.0) == Catch::Approx(3.5));
    REQUIRE(HybridStuckSeconds(30.0) == Catch::Approx(2.0));
    REQUIRE(HybridStuckSeconds(5.0) == Catch::Approx(kHybridStuckMinSeconds));
    REQUIRE(HybridStuckSeconds(90.0) == Catch::Approx(kHybridStuckMaxSeconds));
}

TEST_CASE("hybrid: the walk's own stall waits for the order while the area leads", "[hybrid]")
{
    REQUIRE(HybridWalkStallSeconds(true, 3.5) == kStallSeconds);
    REQUIRE(HybridWalkStallSeconds(false, 1.5) == kStallSeconds);
    REQUIRE(HybridWalkStallSeconds(false, 3.5) == Catch::Approx(4.5));
    // Always later than the moment itself.
    for (double wait = 5.0; wait <= 60.0; wait += 5.0)
        REQUIRE(HybridWalkStallSeconds(false, HybridStuckSeconds(wait)) > HybridStuckSeconds(wait));
}

TEST_CASE("hybrid: led by the area while they come closer and ordered once stuck for the moment", "[hybrid]")
{
    HybridRun run = BeginHybrid(10.0, 1200.0f, false);
    REQUIRE(run.orders == 0);
    REQUIRE(StepHybrid(run, Led(1150.0f), 10.5) == HybridMove::Keep); // 50 closer: on their way
    REQUIRE(run.progressAt == 10.5);
    REQUIRE(StepHybrid(run, Led(1140.0f), 11.0) == HybridMove::Keep); // 10 is not closer
    REQUIRE(StepHybrid(run, Led(1160.0f), 11.5) == HybridMove::Keep);
    REQUIRE(StepHybrid(run, Led(1145.0f), 12.0) == HybridMove::Order); // 1.5 s since 10.5
    REQUIRE(run.orders == 1);
    REQUIRE(run.ringExit);
    REQUIRE(run.progressAt == 12.0);
    REQUIRE(run.bestDistance == 1145.0f);
}

TEST_CASE("hybrid: at a wait of 60 s the area has 3.5 s before the order", "[hybrid]")
{
    const double stuck = HybridStuckSeconds(60.0);
    HybridRun run = BeginHybrid(0.0, 900.0f, false);
    REQUIRE(StepHybrid(run, Led(900.0f, stuck), 3.0) == HybridMove::Keep);
    REQUIRE(StepHybrid(run, Led(900.0f, stuck), 3.4) == HybridMove::Keep);
    REQUIRE(StepHybrid(run, Led(900.0f, stuck), 3.5) == HybridMove::Order);
}

TEST_CASE("hybrid: an order given outside the ring is let go on crossing it", "[hybrid]")
{
    HybridRun run = BeginHybrid(0.0, 1000.0f, false);
    REQUIRE(StepHybrid(run, Led(1000.0f), 1.5) == HybridMove::Order);
    REQUIRE(StepHybrid(run, Ordered(800.0f), 2.0) == HybridMove::Keep);
    REQUIRE(StepHybrid(run, Ordered(500.0f), 2.5) == HybridMove::Keep);
    REQUIRE(StepHybrid(run, Ordered(400.0f), 3.0) == HybridMove::Release);
    REQUIRE(run.released);
    REQUIRE(!run.ringExit);
    REQUIRE(run.progressAt == 3.0);
    // The area leads them on; coming closer, nothing changes.
    REQUIRE(StepHybrid(run, Led(330.0f), 3.5) == HybridMove::Keep);
    REQUIRE(StepHybrid(run, Led(290.0f), 4.0) == HybridMove::Keep);
}

TEST_CASE("hybrid: an order given inside the ring runs them all the way", "[hybrid]")
{
    HybridRun run = BeginHybrid(0.0, 380.0f, false);
    REQUIRE(StepHybrid(run, Led(380.0f), 1.5) == HybridMove::Order);
    REQUIRE(!run.ringExit);
    REQUIRE(StepHybrid(run, Ordered(300.0f), 2.0) == HybridMove::Keep);
    REQUIRE(StepHybrid(run, Ordered(250.0f), 2.5) == HybridMove::Keep);
}

TEST_CASE("hybrid: stuck again after the ring a second order runs all the way and there is no third", "[hybrid]")
{
    HybridRun run = BeginHybrid(0.0, 1000.0f, false);
    REQUIRE(StepHybrid(run, Led(1000.0f), 1.5) == HybridMove::Order);
    REQUIRE(StepHybrid(run, Ordered(390.0f), 3.0) == HybridMove::Release);
    REQUIRE(StepHybrid(run, Led(390.0f), 4.0) == HybridMove::Keep);
    REQUIRE(StepHybrid(run, Led(395.0f), 4.5) == HybridMove::Order);
    REQUIRE(run.orders == 2);
    REQUIRE(!run.ringExit);
    // Pushed back out past the ring and in again: no second let-go.
    REQUIRE(StepHybrid(run, Ordered(450.0f), 5.0) == HybridMove::Keep);
    REQUIRE(StepHybrid(run, Ordered(350.0f), 5.5) == HybridMove::Keep);
    // That order ended elsewhere (too hurt, a quest) and stuck once more: no
    // third order; the walk's own stall gives the run up.
    REQUIRE(StepHybrid(run, Led(350.0f), 6.0) == HybridMove::Keep);
    REQUIRE(StepHybrid(run, Led(350.0f), 9.0) == HybridMove::Keep);
    REQUIRE(run.orders == kHybridMaxOrders);
}

TEST_CASE("hybrid: an order left standing from the rest is the run's first and is let go at the ring", "[hybrid]")
{
    HybridRun run = BeginHybrid(0.0, 390.0f, true);
    REQUIRE(run.orders == 1);
    REQUIRE(StepHybrid(run, Ordered(390.0f), 0.5) == HybridMove::Release);
    // One more order is left for this run.
    REQUIRE(StepHybrid(run, Led(390.0f), 2.0) == HybridMove::Order);
    REQUIRE(!run.ringExit);

    HybridRun far = BeginHybrid(0.0, 900.0f, true);
    REQUIRE(StepHybrid(far, Ordered(700.0f), 0.5) == HybridMove::Keep);
    REQUIRE(StepHybrid(far, Ordered(399.0f), 1.0) == HybridMove::Release);
}

TEST_CASE("hybrid: an order at the start counts as the first and is let go at the ring from outside it", "[hybrid]")
{
    HybridRun run = BeginHybrid(0.0, 1000.0f, false);
    NoteHybridOrderAtStart(run, 0.0, 1000.0f, kRing);
    REQUIRE(run.orders == 1);
    REQUIRE(run.ringExit);
    REQUIRE(StepHybrid(run, Ordered(400.0f), 2.0) == HybridMove::Release);

    HybridRun near = BeginHybrid(0.0, 300.0f, false);
    NoteHybridOrderAtStart(near, 0.0, 300.0f, kRing);
    REQUIRE(!near.ringExit);
    REQUIRE(StepHybrid(near, Ordered(250.0f), 0.5) == HybridMove::Keep);
}

TEST_CASE("hybrid: a ring at the reach never lets go before arrival", "[hybrid]")
{
    HybridRun run = BeginHybrid(0.0, 1000.0f, false);
    HybridSeen seen = Led(1000.0f);
    seen.ring = kHybridRingMin;
    REQUIRE(StepHybrid(run, seen, 1.5) == HybridMove::Order);
    REQUIRE(run.ringExit);
    seen.ordered = true;
    seen.distance = 201.0f;
    REQUIRE(StepHybrid(run, seen, 3.0) == HybridMove::Keep);
    // At 200 the walk has arrived: the game ends the order there itself.
}

TEST_CASE("hybrid: every move says what it is", "[hybrid]")
{
    REQUIRE(std::string_view{ToString(HybridMove::Keep)} == "keep");
    REQUIRE(std::string_view{ToString(HybridMove::Order)} == "order");
    REQUIRE(std::string_view{ToString(HybridMove::Release)} == "release");
}

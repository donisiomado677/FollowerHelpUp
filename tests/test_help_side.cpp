// The three sides a helper pulls the fallen up from (core/HelpSide.h). No Skyrim.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "core/HelpSide.h"

#include <cmath>
#include <numbers>

using namespace fhu;
using Catch::Approx;

namespace
{
constexpr float kPi = std::numbers::pi_v<float>;
constexpr int kFront = 0;
constexpr int kRight = 1;
constexpr int kLeft = 2;
constexpr float kLevel[kHelpSideCount] = {0.0f, 0.0f, 0.0f};

int Choose(Flat helper, const float (&rises)[kHelpSideCount] = kLevel, unsigned tried = 0, float heading = 0.0f)
{
    return ChooseHelpSide({0.0f, 0.0f}, heading, helper, rises, tried, 6.0f, 25.0f);
}
} // namespace

TEST_CASE("the marks: ahead, at the right hand and at the left", "[helpside]")
{
    // Facing +Y, the right hand is +X.
    const Flat front = SideMark({10.0f, 20.0f}, 0.0f, kHelpSides[kFront]);
    REQUIRE(front.x == Approx(10.0f).margin(0.01));
    REQUIRE(front.y == Approx(117.0f).margin(0.01));
    const Flat right = SideMark({10.0f, 20.0f}, 0.0f, kHelpSides[kRight]);
    REQUIRE(right.x == Approx(65.0f).margin(0.01));
    REQUIRE(right.y == Approx(20.0f).margin(0.01));
    const Flat left = SideMark({10.0f, 20.0f}, 0.0f, kHelpSides[kLeft]);
    REQUIRE(left.x == Approx(-45.0f).margin(0.01));
    REQUIRE(left.y == Approx(20.0f).margin(0.01));
    // Facing +X, the right hand is -Y.
    const Flat turned = SideMark({0.0f, 0.0f}, kPi / 2.0f, kHelpSides[kRight]);
    REQUIRE(turned.x == Approx(0.0f).margin(0.01));
    REQUIRE(turned.y == Approx(-55.0f).margin(0.01));
}

TEST_CASE("the bearing has a sign: right is positive, left negative", "[helpside]")
{
    REQUIRE(BearingOf({0.0f, 0.0f}, 0.0f, {50.0f, 0.0f}) == Approx(90.0f).margin(0.01));
    REQUIRE(BearingOf({0.0f, 0.0f}, 0.0f, {-50.0f, 0.0f}) == Approx(-90.0f).margin(0.01));
    REQUIRE(BearingOf({0.0f, 0.0f}, kPi / 2.0f, {50.0f, 0.0f}) == Approx(0.0f).margin(0.01));
    // Each mark lies at its own bearing, whatever the heading.
    for (const HelpSide &side : kHelpSides)
        for (const float heading : {0.0f, 1.0f, 3.0f, 6.0f})
        {
            const Flat at{300.0f, -70.0f};
            REQUIRE(BearingOf(at, heading, SideMark(at, heading, side)) == Approx(side.bearing).margin(0.05));
        }
}

TEST_CASE("the clip is picked by where the helper really stands", "[helpside]")
{
    REQUIRE(SideByBearing({0.0f, 0.0f}, 0.0f, {10.0f, 80.0f}) == kFront);
    REQUIRE(SideByBearing({0.0f, 0.0f}, 0.0f, {50.0f, 12.0f}) == kRight);
    REQUIRE(SideByBearing({0.0f, 0.0f}, 0.0f, {-50.0f, -12.0f}) == kLeft);
    // Behind: whichever hand is nearer.
    REQUIRE(SideByBearing({0.0f, 0.0f}, 0.0f, {20.0f, -80.0f}) == kRight);
    REQUIRE(SideByBearing({0.0f, 0.0f}, 0.0f, {-20.0f, -80.0f}) == kLeft);
}

TEST_CASE("how far off the mark a helper stands", "[helpside]")
{
    const SideMiss on = MissOf({0.0f, 0.0f}, 0.0f, {-55.0f, 0.0f}, kHelpSides[kLeft]);
    REQUIRE(on.bearing == Approx(0.0f).margin(0.01));
    REQUIRE(on.distance == Approx(0.0f).margin(0.01));
    // 16 short of the right-hand mark, coming from behind: turned round by about 16 degrees.
    const SideMiss behind = MissOf({0.0f, 0.0f}, 0.0f, {55.0f, -16.0f}, kHelpSides[kRight]);
    REQUIRE(behind.bearing == Approx(16.2f).margin(0.1));
    REQUIRE(behind.distance == Approx(2.3f).margin(0.1));
}

TEST_CASE("in reach: the bearing closely, the distance loosely", "[helpside]")
{
    REQUIRE(InReach({0.0f, 0.0f}, 25.0f, 40.0f));
    REQUIRE(InReach({-24.0f, 39.0f}, 25.0f, 40.0f));
    REQUIRE_FALSE(InReach({26.0f, 0.0f}, 25.0f, 40.0f));
    REQUIRE_FALSE(InReach({-26.0f, 0.0f}, 25.0f, 40.0f));
    REQUIRE_FALSE(InReach({0.0f, 41.0f}, 25.0f, 40.0f));
    // Nearer than the mark: half as much is allowed.
    REQUIRE(InReach({0.0f, -19.0f}, 25.0f, 40.0f));
    REQUIRE_FALSE(InReach({0.0f, -21.0f}, 25.0f, 40.0f));
}

TEST_CASE("the side to walk to is the shortest walk", "[helpside]")
{
    REQUIRE(Choose({0.0f, 400.0f}) == kFront);
    REQUIRE(Choose({400.0f, 0.0f}) == kRight);
    REQUIRE(Choose({-400.0f, 0.0f}) == kLeft);
    // From behind: a hand, never round to the face.
    REQUIRE(Choose({30.0f, -400.0f}) == kRight);
    REQUIRE(Choose({-30.0f, -400.0f}) == kLeft);
    // The fallen's heading counts, not the compass.
    REQUIRE(Choose({400.0f, 0.0f}, kLevel, 0, kPi / 2.0f) == kFront);
    REQUIRE(Choose({0.0f, -400.0f}, kLevel, 0, kPi / 2.0f) == kRight);
}

TEST_CASE("a side uphill is passed over", "[helpside]")
{
    const float uphill[kHelpSideCount] = {12.0f, 0.0f, 0.0f};
    REQUIRE(Choose({10.0f, 400.0f}, uphill) == kRight);
    // All uphill: the least.
    const float all[kHelpSideCount] = {20.0f, 15.0f, 9.0f};
    REQUIRE(Choose({10.0f, 400.0f}, all) == kLeft);
}

TEST_CASE("a side already tried is not taken again", "[helpside]")
{
    REQUIRE(Choose({10.0f, 400.0f}, kLevel, 1u << kFront) == kRight);
    REQUIRE(Choose({10.0f, 400.0f}, kLevel, (1u << kFront) | (1u << kRight)) == kLeft);
    REQUIRE(Choose({10.0f, 400.0f}, kLevel, 7u) == -1);
}

TEST_CASE("kept apart, a helper stands on the side's line and further out", "[helpside]")
{
    const Flat at{10.0f, 20.0f};
    for (const HelpSide &side : kHelpSides)
    {
        const SideMiss miss = MissOf(at, 1.0f, SideStand(at, 1.0f, side, 68.0f), side);
        REQUIRE(miss.bearing == Approx(0.0f).margin(0.05));
        // The front mark is far enough as it is; the two at the hands are not.
        REQUIRE(miss.distance == Approx(side.distance < 68.0f ? 68.0f - side.distance : 0.0f).margin(0.01));
    }
}

TEST_CASE("moved to another side, a helper goes round the fallen, not through them", "[helpside]")
{
    const Flat at{10.0f, 20.0f};
    const Flat right = SideStand(at, 1.0f, kHelpSides[kRight], 68.0f);
    for (const int to : {kFront, kLeft})
    {
        const Flat place = SideStand(at, 1.0f, kHelpSides[to], 68.0f);
        const Flat begins = RoundThem(at, right, place, 0.0f);
        const Flat ends = RoundThem(at, right, place, 1.0f);
        REQUIRE(begins.x == Approx(right.x).margin(0.05));
        REQUIRE(begins.y == Approx(right.y).margin(0.05));
        REQUIRE(ends.x == Approx(place.x).margin(0.05));
        REQUIRE(ends.y == Approx(place.y).margin(0.05));
        for (const float t : {0.25f, 0.5f, 0.75f})
        {
            const Flat on = RoundThem(at, right, place, t);
            REQUIRE(std::hypot(on.x - at.x, on.y - at.y) >= 67.9f);
        }
    }
}

TEST_CASE("a long clip three times in four out of a fight, a short one in a fight", "[helpside]")
{
    constexpr int kRolls = 10000;
    struct Side
    {
        int count;
        unsigned longs;
    };
    // Front: short, long. Right: long and two short. Left: long, short.
    for (const Side side : {Side{2, 0b10u}, Side{3, 0b001u}, Side{2, 0b01u}})
        for (const bool fight : {false, true})
        {
            int played[3] = {};
            for (int i = 0; i < kRolls; ++i)
            {
                const int pick = PickClip(side.count, side.longs, fight, (i + 0.5f) / kRolls);
                REQUIRE(pick >= 0);
                REQUIRE(pick < side.count);
                ++played[pick];
            }
            for (int i = 0; i < side.count; ++i)
            {
                const bool isLong = (side.longs & (1u << i)) != 0;
                const float part = isLong != fight ? 0.75f : 0.25f;
                const float sharing = isLong ? 1.0f : static_cast<float>(side.count - 1);
                REQUIRE(static_cast<float>(played[i]) / kRolls == Approx(part / sharing).margin(0.001));
            }
        }
}

TEST_CASE("a side with one kind of clip plays those, fight or not", "[helpside]")
{
    for (const bool fight : {false, true})
        for (const unsigned longs : {0b00u, 0b11u})
        {
            REQUIRE(PickClip(2, longs, fight, 0.0f) == 0);
            REQUIRE(PickClip(2, longs, fight, 0.49f) == 0);
            REQUIRE(PickClip(2, longs, fight, 0.51f) == 1);
            REQUIRE(PickClip(2, longs, fight, 1.0f) == 1);
        }
}

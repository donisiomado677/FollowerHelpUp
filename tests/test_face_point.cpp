// Places and headings round the fallen (core/FacePoint.h). No Skyrim.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "core/FacePoint.h"

#include <cmath>
#include <numbers>

using namespace fhu;
using Catch::Approx;

namespace
{
constexpr float kPi = std::numbers::pi_v<float>;
}

TEST_CASE("heading 0 faces +Y: the point is straight up the Y axis", "[facepoint]")
{
    const Flat p = FrontPoint({100.0f, 200.0f}, 0.0f, 97.0f);
    REQUIRE(p.x == Approx(100.0f).margin(0.01));
    REQUIRE(p.y == Approx(297.0f).margin(0.01));
}

TEST_CASE("heading turns clockwise: a quarter turn faces +X", "[facepoint]")
{
    const Flat p = FrontPoint({0.0f, 0.0f}, kPi / 2.0f, 97.0f);
    REQUIRE(p.x == Approx(97.0f).margin(0.01));
    REQUIRE(p.y == Approx(0.0f).margin(0.01));
}

TEST_CASE("the heading that looks from one place to another", "[facepoint]")
{
    REQUIRE(HeadingTo({0.0f, 0.0f}, {0.0f, 10.0f}) == Approx(0.0f).margin(0.001));
    REQUIRE(HeadingTo({0.0f, 0.0f}, {10.0f, 0.0f}) == Approx(kPi / 2.0f).margin(0.001));
    // A helper at the front point looks back at the fallen: half a turn from the fallen's heading.
    const Flat p = FrontPoint({0.0f, 0.0f}, 0.3f, 97.0f);
    REQUIRE(std::abs(TurnDegrees(0.3f, HeadingTo(p, {0.0f, 0.0f}))) == Approx(180.0f).margin(0.1));
}

TEST_CASE("the turn between two headings goes the short way round", "[facepoint]")
{
    const float d = kPi / 180.0f;
    REQUIRE(TurnDegrees(0.0f, 30.0f * d) == Approx(30.0f).margin(0.01));
    REQUIRE(TurnDegrees(30.0f * d, 0.0f) == Approx(-30.0f).margin(0.01));
    // Across the 0/360 seam: from 350 to 10 is 20 clockwise, not 340 back.
    REQUIRE(TurnDegrees(350.0f * d, 10.0f * d) == Approx(20.0f).margin(0.01));
    REQUIRE(TurnDegrees(10.0f * d, 350.0f * d) == Approx(-20.0f).margin(0.01));
    // Headings a whole turn apart are the same heading.
    REQUIRE(TurnDegrees(0.0f, 2.0f * kPi) == Approx(0.0f).margin(0.01));
}

TEST_CASE("the ground's rise where the pair puts the helper, from where they stand now", "[facepoint]")
{
    // Seen in play: 12.6 higher at 73.6 away is 16.6 at the mark 97 away (refused);
    // 9.7 higher at 143.3 away is 6.6 there (went ahead).
    REQUIRE(RiseAtMark(12.6f, 73.6f, 97.0f) == Approx(16.6f).margin(0.05));
    REQUIRE(RiseAtMark(9.7f, 143.3f, 97.0f) == Approx(6.57f).margin(0.05));
    // Lower than the fallen: below zero.
    REQUIRE(RiseAtMark(-19.3f, 113.6f, 97.0f) == Approx(-16.5f).margin(0.05));
    // Standing on top of them says nothing about the slope.
    REQUIRE(RiseAtMark(5.0f, 0.0f, 97.0f) == Approx(0.0f));
}

TEST_CASE("the place to stand: the best liked whose ground fits", "[facepoint]")
{
    const float fits[] = {2.0f, -3.0f, 12.0f};
    REQUIRE(PickStand(fits, 3, 6.0f, 25.0f) == 0);
    // The best liked is too high: the next that fits.
    const float uphill[] = {11.0f, 9.0f, -4.0f, 1.0f};
    REQUIRE(PickStand(uphill, 4, 6.0f, 25.0f) == 2);
    // Too far down is no good either.
    const float ledge[] = {-60.0f, 3.0f};
    REQUIRE(PickStand(ledge, 2, 6.0f, 25.0f) == 1);
    // The edges count as fitting.
    const float edges[] = {6.0f};
    REQUIRE(PickStand(edges, 1, 6.0f, 25.0f) == 0);
}

TEST_CASE("the place to stand: with nothing fitting, the least bad", "[facepoint]")
{
    // 3 too high beats 9 too high and 15 too low.
    const float none[] = {15.0f, 9.0f, -40.0f};
    REQUIRE(PickStand(none, 3, 6.0f, 25.0f) == 1);
    REQUIRE(PickStand(nullptr, 0, 6.0f, 25.0f) == -1);
}

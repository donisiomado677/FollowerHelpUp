// When the paired animation is left alone for the session (core/PairRefusals.h).
#include "core/PairRefusals.h"

#include <catch2/catch_test_macros.hpp>

using namespace fhu;

TEST_CASE("three refused and none played: the animation is left alone, said once", "[pair]")
{
    PairRefusals seen;
    REQUIRE_FALSE(seen.Refused());
    REQUIRE_FALSE(seen.Refused());
    REQUIRE_FALSE(seen.GivenUp());
    REQUIRE(seen.Refused());
    REQUIRE(seen.GivenUp());
    REQUIRE_FALSE(seen.Refused());
    REQUIRE(seen.GivenUp());
}

TEST_CASE("one played, and no number of refusals switches it off", "[pair]")
{
    PairRefusals seen;
    REQUIRE_FALSE(seen.Refused());
    REQUIRE_FALSE(seen.Refused());
    seen.Played();
    for (int i = 0; i < 10; ++i)
        REQUIRE_FALSE(seen.Refused());
    REQUIRE_FALSE(seen.GivenUp());
}

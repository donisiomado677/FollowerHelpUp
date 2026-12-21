// When a finished pair is let go by us (core/PairEnd.h).
#include "core/PairEnd.h"

#include <catch2/catch_test_macros.hpp>

using namespace fhu;

TEST_CASE("the event that ends a pair is named after the one that began it", "[pair]")
{
    REQUIRE(PairExitEvent("FHUP_HelpUpFront") == "AI_FollowerHelpUp_FHUP_PairFront_Exit");
    REQUIRE(PairExitEvent("FHUP_HelpUpRightCombat2") == "AI_FollowerHelpUp_FHUP_PairRightCombat2_Exit");
    REQUIRE(PairExitEvent("somethingElse").empty());
}

TEST_CASE("where Animation Injector ends its pairs, ours comes only well after its own", "[pair]")
{
    // 1.6.1170: the pair is over 0.41 to 0.50 s after the exit (81 of 81).
    const float exit = 2.117f;
    REQUIRE_FALSE(LetPairGo(exit, exit, true));
    REQUIRE_FALSE(LetPairGo(exit + 0.5f, exit, true));
    REQUIRE(LetPairGo(exit + kPairOverdue, exit, true));
}

TEST_CASE("where it does not, ours comes on the exit's own time", "[pair]")
{
    const float exit = 2.117f;
    REQUIRE_FALSE(LetPairGo(exit - 0.02f, exit, false));
    REQUIRE(LetPairGo(exit, exit, false));
}

// When a helper and the one they help up glow (core/Glow.h). No Skyrim.

#include "core/Glow.h"

#include <catch2/catch_test_macros.hpp>

using namespace fhu;

TEST_CASE("the pair glows gold while the helper is by the fallen, knocked or not, and not on the way or away", "[glow]")
{
    HelpUpStyle style;
    // Begun by them: glowing from the start.
    HelpUpState by = BeginHelpUp(0.0, style, 50.0f, /*run*/ true);
    REQUIRE(HoldGlows(by));

    // Running over: not yet.
    HelpUpState running = BeginHelpUp(0.0, style, 2000.0f, /*run*/ true);
    REQUIRE_FALSE(HoldGlows(running));

    // Knocked by them: the ring shows that, the glow holds on.
    HelpUpSeen knocked;
    knocked.distance = 50.0f;
    knocked.helperKnocked = true;
    REQUIRE(AdvanceHelpUp(by, knocked, 0.5, style) == HelpUpEnd::None);
    REQUIRE(HoldGlows(by));
    HelpUpSeen clear;
    clear.distance = 50.0f;
    REQUIRE(AdvanceHelpUp(by, clear, 1.0, style) == HelpUpEnd::None);
    REQUIRE(HoldGlows(by));

    // A step out of reach lets go, knocked there or not; back within reach, back on.
    HelpUpSeen away;
    away.distance = style.reach + 50.0f;
    REQUIRE(AdvanceHelpUp(by, away, 1.5, style) == HelpUpEnd::None);
    REQUIRE_FALSE(HoldGlows(by));
    away.helperKnocked = true;
    REQUIRE(AdvanceHelpUp(by, away, 2.0, style) == HelpUpEnd::None);
    REQUIRE_FALSE(HoldGlows(by));
    REQUIRE(AdvanceHelpUp(by, knocked, 2.5, style) == HelpUpEnd::None);
    REQUIRE(HoldGlows(by));
}

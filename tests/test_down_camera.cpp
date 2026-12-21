// The camera while the player is down, turned by the mouse or the stick
// (core/DownCamera.h).
#include "core/DownCamera.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace fhu;
using Catch::Matchers::WithinAbs;

TEST_CASE("down camera: no input leaves the view as it is", "[down-camera]")
{
    const ViewAngles view = TurnDownView({1.0f, 0.5f}, {}, 0.016f);
    REQUIRE_THAT(view.heading, WithinAbs(1.0, 1e-6));
    REQUIRE_THAT(view.pitch, WithinAbs(0.5, 1e-6));
}

TEST_CASE("down camera: the mouse turns it by its counts", "[down-camera]")
{
    LookInput in;
    in.mouseX = 100;
    in.mouseY = -40; // moved away from the player: up
    const ViewAngles view = TurnDownView({1.0f, 0.5f}, in, 0.016f);
    REQUIRE_THAT(view.heading, WithinAbs(1.0 + 100 * kDownCameraMouseRadians, 1e-5));
    REQUIRE_THAT(view.pitch, WithinAbs(0.5 - 40 * kDownCameraMouseRadians, 1e-5));
}

TEST_CASE("down camera: the stick turns it by its deflection and the time", "[down-camera]")
{
    LookInput in;
    in.stickX = -1.0f;
    in.stickY = 0.5f; // pushed up: look up
    const ViewAngles view = TurnDownView({1.0f, 0.5f}, in, 0.1f);
    REQUIRE_THAT(view.heading, WithinAbs(1.0 - kDownCameraStickRadiansPerSecond * 0.1, 1e-5));
    REQUIRE_THAT(view.pitch, WithinAbs(0.5 - 0.5 * kDownCameraStickRadiansPerSecond * 0.1, 1e-5));
}

TEST_CASE("down camera: the pitch stays between its limits", "[down-camera]")
{
    LookInput up;
    up.mouseY = -100000;
    REQUIRE_THAT(TurnDownView({0.0f, 0.5f}, up, 0.016f).pitch, WithinAbs(kDownCameraPitchMin, 1e-6));
    LookInput down;
    down.mouseY = 100000;
    REQUIRE_THAT(TurnDownView({0.0f, 0.5f}, down, 0.016f).pitch, WithinAbs(kDownCameraPitchMax, 1e-6));
}

TEST_CASE("down camera: the heading wraps round a full turn", "[down-camera]")
{
    LookInput in;
    in.stickX = 1.0f;
    const ViewAngles view = TurnDownView({6.2f, 0.5f}, in, 1.0f);
    REQUIRE(view.heading >= 0.0f);
    REQUIRE(view.heading < kTwoPi);
    REQUIRE_THAT(view.heading, WithinAbs(6.2 + kDownCameraStickRadiansPerSecond - kTwoPi, 1e-4));
}

TEST_CASE("down camera: a stick barely off centre does nothing", "[down-camera]")
{
    LookInput in;
    in.stickX = 0.1f;
    in.stickY = -0.1f;
    const ViewAngles view = TurnDownView({1.0f, 0.5f}, in, 0.1f);
    REQUIRE_THAT(view.heading, WithinAbs(1.0, 1e-6));
    REQUIRE_THAT(view.pitch, WithinAbs(0.5, 1e-6));
}

TEST_CASE("down camera: any input at all is told", "[down-camera]")
{
    REQUIRE_FALSE(LookInput{}.Any());
    LookInput mouse;
    mouse.mouseX = 1;
    REQUIRE(mouse.Any());
    LookInput stick;
    stick.stickY = 0.5f;
    REQUIRE(stick.Any());
    LookInput dead;
    dead.stickX = 0.1f;
    REQUIRE_FALSE(dead.Any());
}

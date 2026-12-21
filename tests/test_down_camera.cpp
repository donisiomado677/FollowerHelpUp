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

TEST_CASE("down camera: the wheel brings it closer up and sends it off down, within limits", "[down-camera]")
{
    REQUIRE_THAT(ZoomByWheel(200.0f, 1), WithinAbs(200.0 - kDownCameraZoomStep, 1e-5));
    REQUIRE_THAT(ZoomByWheel(200.0f, -2), WithinAbs(200.0 + 2 * kDownCameraZoomStep, 1e-5));
    REQUIRE_THAT(ZoomByWheel(200.0f, 1000), WithinAbs(kDownCameraZoomMin, 1e-5));
    REQUIRE_THAT(ZoomByWheel(200.0f, -1000), WithinAbs(kDownCameraZoomMax, 1e-5));
    REQUIRE_THAT(ZoomByWheel(200.0f, 0), WithinAbs(200.0, 1e-5));
}

TEST_CASE("down camera: it looks along its heading, down by its pitch", "[down-camera]")
{
    const ViewDirection north = DownViewDirection({0.0f, 0.0f});
    REQUIRE_THAT(north.x, WithinAbs(0.0, 1e-5));
    REQUIRE_THAT(north.y, WithinAbs(1.0, 1e-5));
    REQUIRE_THAT(north.z, WithinAbs(0.0, 1e-5));
    const ViewDirection eastDown = DownViewDirection({kTwoPi / 4.0f, kTwoPi / 12.0f}); // 90, 30 down
    REQUIRE_THAT(eastDown.x, WithinAbs(0.8660254, 1e-5));
    REQUIRE_THAT(eastDown.y, WithinAbs(0.0, 1e-5));
    REQUIRE_THAT(eastDown.z, WithinAbs(-0.5, 1e-5));
}

TEST_CASE("down camera: by a wall it comes closer instead of turning away", "[down-camera]")
{
    // Clear from 150 in: the first clear distance going in is taken.
    const auto wall = [](float zoom) { return zoom > 150.0f; };
    const float zoom = ClearZoom(400.0f, wall);
    REQUIRE(zoom <= 150.0f);
    REQUIRE(zoom > 150.0f * kDownCameraPullInStep - 1e-3f);
    // Clear at once: as wanted.
    REQUIRE_THAT(ClearZoom(400.0f, [](float) { return false; }), WithinAbs(400.0, 1e-5));
    // Never clear: the nearest it goes, for the game to try its own way.
    REQUIRE_THAT(ClearZoom(400.0f, [](float) { return true; }), WithinAbs(kDownCameraPullInMin, 1e-5));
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

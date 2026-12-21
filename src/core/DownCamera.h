#pragma once
// The camera while the player lies down by the own fall: the game's own
// bleedout camera (it circles the player at a fixed distance and height, on a
// heading it picks at random, and reads no look input), turned by the mouse or
// the right stick. Here only the angles; game/DownCamera.h puts them into the
// game's camera. No Skyrim, no lock.

#include <cstdint>

namespace fhu
{

inline constexpr float kTwoPi = 6.28318531f;

// Radians a mouse count turns the view.
inline constexpr float kDownCameraMouseRadians = 0.0025f;
// Radians a second the stick turns it, pushed all the way.
inline constexpr float kDownCameraStickRadiansPerSecond = 2.5f;
// Less off centre than this, the stick is taken as resting.
inline constexpr float kDownCameraStickDead = 0.15f;
// How far it looks up and down: the game's own is 30 degrees down (0.52).
inline constexpr float kDownCameraPitchMin = 0.0f;   // level: lower, it is under the ground by one lying
inline constexpr float kDownCameraPitchMax = 1.40f;  // 80 degrees down

// How far from the player: the game's own is 200. A notch of the wheel moves
// it by a step; up brings it closer.
inline constexpr float kDownCameraZoomMin = 100.0f;
inline constexpr float kDownCameraZoomMax = 600.0f;
inline constexpr float kDownCameraZoomStep = 25.0f;
// By a wall: brought in by this share at a time, to no nearer than the least.
inline constexpr float kDownCameraPullInStep = 0.85f;
inline constexpr float kDownCameraPullInMin = 40.0f;

// The game's angles: heading round the player, pitch down from level.
struct ViewAngles
{
    float heading{0.0f};
    float pitch{0.0f};
};

// What moved since the last frame. Mouse counts as the game gives them
// (y grows towards the player: down); the stick as it stands now (y up).
struct LookInput
{
    std::int32_t mouseX{0};
    std::int32_t mouseY{0};
    float stickX{0.0f};
    float stickY{0.0f};
    [[nodiscard]] bool Any() const noexcept;
};

// The view after one frame of `seconds` with that input. Mouse and stick to
// the right turn the heading up, up looks up (the pitch down).
[[nodiscard]] ViewAngles TurnDownView(ViewAngles view, const LookInput &in, float seconds) noexcept;

// The distance after `notches` of the wheel (up positive), within the limits.
[[nodiscard]] float ZoomByWheel(float zoom, int notches) noexcept;

// Where the camera looks, from itself to the player: heading 0 is north (+y),
// turning east (+x); pitch down from level. The camera stands at the player
// less the distance along it (the game's own Update, AE 50716).
struct ViewDirection
{
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};
};
[[nodiscard]] ViewDirection DownViewDirection(ViewAngles view) noexcept;

// The distance to stand at: the one wanted if nothing is in the way, or the
// first going in that is clear; the least if none is (the game then turns the
// camera its own way). `blocked(zoom)` asks the game.
template <class Blocked>
[[nodiscard]] float ClearZoom(float wanted, Blocked &&blocked)
{
    float zoom = wanted;
    while (zoom > kDownCameraPullInMin)
    {
        if (!blocked(zoom))
            return zoom;
        zoom *= kDownCameraPullInStep;
    }
    return kDownCameraPullInMin;
}

} // namespace fhu

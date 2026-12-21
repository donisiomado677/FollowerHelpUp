#include "core/DownCamera.h"

#include <algorithm>
#include <cmath>

namespace fhu
{
namespace
{

float Stick(float value) noexcept
{
    return std::fabs(value) < kDownCameraStickDead ? 0.0f : value;
}

} // namespace

bool LookInput::Any() const noexcept
{
    return mouseX != 0 || mouseY != 0 || Stick(stickX) != 0.0f || Stick(stickY) != 0.0f;
}

LookFeel FeelFromGame(float mouseSensitivity, float stickSensitivity, bool invertY) noexcept
{
    const auto share = [](float value, float tuned) {
        const float times = value / tuned;
        return times > 0.05f && times < 20.0f ? times : 1.0f;
    };
    return {share(mouseSensitivity, kGameMouseSensitivity), share(stickSensitivity, kGameStickSensitivity), invertY};
}

ViewAngles TurnDownView(ViewAngles view, const LookInput &in, float seconds, const LookFeel &feel) noexcept
{
    const float mouseTurn = kDownCameraMouseRadians * feel.mouse;
    const float stickTurn = kDownCameraStickRadiansPerSecond * feel.stick * (std::max)(seconds, 0.0f);
    const float up = feel.invertY ? -1.0f : 1.0f;
    view.heading += static_cast<float>(in.mouseX) * mouseTurn + Stick(in.stickX) * stickTurn;
    view.pitch += up * (static_cast<float>(in.mouseY) * mouseTurn - Stick(in.stickY) * stickTurn);
    view.heading = std::fmod(view.heading, kTwoPi);
    if (view.heading < 0.0f)
        view.heading += kTwoPi;
    view.pitch = std::clamp(view.pitch, kDownCameraPitchMin, kDownCameraPitchMax);
    return view;
}

float ZoomByWheel(float zoom, int notches) noexcept
{
    return std::clamp(zoom - static_cast<float>(notches) * kDownCameraZoomStep, kDownCameraZoomMin,
                      kDownCameraZoomMax);
}

float EaseZoom(float shown, float target, float seconds) noexcept
{
    if (target <= shown)
        return target;
    const float share = 1.0f - std::exp(-kDownCameraEaseOutRate * (std::max)(seconds, 0.0f));
    return shown + (target - shown) * share;
}

ViewDirection DownViewDirection(ViewAngles view) noexcept
{
    const float level = std::cos(view.pitch);
    return {std::sin(view.heading) * level, std::cos(view.heading) * level, -std::sin(view.pitch)};
}

} // namespace fhu

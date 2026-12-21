#include "game/DownCamera.h"

#include "core/DownCamera.h"
#include "game/Log.h"
#include "game/OwnFall.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <numbers>

namespace fhu::game
{
namespace
{

// The game's bleedout camera, read in its Update (AE 50716, 2026-12-21): it
// builds its view only while the rotation it keeps is still the identity --
// on its first frame, or when the camera hits something -- from the heading
// at +0x118 and the pitch at +0x110, and follows the player's pelvis every
// frame. So a new heading or pitch takes once that rotation is the identity
// again. +0xDE is set while its first frame is still to come.
constexpr std::size_t kFirstFrameOffset = 0xDE;

// Input of the frames since the camera last looked: the mouse added up, the
// stick as it stands. Game thread (the input events and the camera both).
std::atomic<std::int32_t> g_mouseX{0};
std::atomic<std::int32_t> g_mouseY{0};
std::atomic<float> g_stickX{0.0f};
std::atomic<float> g_stickY{0.0f};

bool g_turned = false; // this fall's camera was turned: said once
bool g_said = false;   // this fall's camera was said to turn
// The game's own pitch, as the camera was made with it: its Begin (AE 50714)
// does not set it again, so a pitch the player turned to is put back at the
// next camera's first frame -- a death, a knockdown, another's bleedout keep
// the game's view.
float g_gamePitch = 0.5235988f;
std::chrono::steady_clock::time_point g_lastSaid{};

bool BleedoutCameraUp()
{
    const auto *camera = RE::PlayerCamera::GetSingleton();
    return camera && camera->currentState && camera->currentState->id == RE::CameraState::kBleedout;
}

class LookSink final : public RE::BSTEventSink<RE::InputEvent *>
{
  public:
    RE::BSEventNotifyControl ProcessEvent(RE::InputEvent *const *events, RE::BSTEventSource<RE::InputEvent *> *) override
    {
        if (!events || !OwnFallLying() || !BleedoutCameraUp())
            return RE::BSEventNotifyControl::kContinue;
        if (auto *ui = RE::UI::GetSingleton(); ui && ui->GameIsPaused())
            return RE::BSEventNotifyControl::kContinue;
        for (auto *event = *events; event; event = event->next)
            if (const auto *mouse = event->AsMouseMoveEvent())
            {
                g_mouseX += mouse->mouseInputX;
                g_mouseY += mouse->mouseInputY;
            }
            else if (const auto *stick = event->AsThumbstickEvent(); stick && stick->IsRight())
            {
                g_stickX = stick->xValue;
                g_stickY = stick->yValue;
            }
        return RE::BSEventNotifyControl::kContinue;
    }
};
LookSink g_sink;

float Degrees(float radians)
{
    return radians * 180.0f / std::numbers::pi_v<float>;
}

// The camera's own update (slot 3 of its vtable on SE and AE): the input
// put into its heading and pitch first, then the game's own.
struct CameraUpdate
{
    static void Thunk(RE::BleedoutCameraState *state, RE::BSTSmartPointer<RE::TESCameraState> &next)
    {
        if (state)
        {
            auto *firstFrame = reinterpret_cast<std::uint8_t *>(state) + kFirstFrameOffset;
            const bool lying = OwnFallLying();
            if (*firstFrame != 0)
            {
                state->pitch = g_gamePitch;
                g_turned = false;
                g_said = false;
                g_mouseX = 0;
                g_mouseY = 0;
                g_stickX = 0.0f;
                g_stickY = 0.0f;
            }
            if (lying && !g_said)
            {
                g_said = true;
                log::info("camera: the player is down -- the mouse and the right stick turn the camera (heading {:.0f}, "
                          "pitch {:.0f})",
                          Degrees(state->randHeading), Degrees(state->pitch));
            }
            LookInput in;
            in.mouseX = g_mouseX.exchange(0);
            in.mouseY = g_mouseY.exchange(0);
            // Taken once: a stick back at the centre may send nothing more.
            in.stickX = g_stickX.exchange(0.0f);
            in.stickY = g_stickY.exchange(0.0f);
            if (lying && in.Any())
            {
                const ViewAngles view =
                    TurnDownView({state->randHeading, state->pitch}, in, RE::GetSecondsSinceLastFrame());
                state->randHeading = view.heading;
                state->pitch = view.pitch;
                state->rotationMtx = RE::NiMatrix3{}; // the identity: built anew this frame
                const auto now = std::chrono::steady_clock::now();
                if (!g_turned || now - g_lastSaid >= std::chrono::seconds(2))
                {
                    log::info("camera: {} by the player (heading {:.0f}, pitch {:.0f})",
                              g_turned ? "turning" : "turned", Degrees(view.heading), Degrees(view.pitch));
                    g_turned = true;
                    g_lastSaid = now;
                }
            }
        }
        original(state, next);
    }
    static inline REL::Relocation<decltype(Thunk)> original;
};

} // namespace

void InstallDownCamera()
{
    static std::atomic_flag installed;
    if (installed.test_and_set())
        return;
    if (REL::Module::IsVR())
    {
        log::info("camera: left as the game has it on VR");
        return;
    }
    if (auto *camera = RE::PlayerCamera::GetSingleton())
        if (auto *state = camera->cameraStates[RE::CameraState::kBleedout].get())
            g_gamePitch = static_cast<RE::BleedoutCameraState *>(state)->pitch;
    REL::Relocation<std::uintptr_t> table{RE::VTABLE_BleedoutCameraState[0]};
    CameraUpdate::original = table.write_vfunc(0x3, CameraUpdate::Thunk);
    if (auto *input = RE::BSInputDeviceManager::GetSingleton())
        input->AddEventSink(&g_sink);
    log::info("camera: while the own fall holds the player down, the mouse and the right stick turn the game's camera");
}

} // namespace fhu::game

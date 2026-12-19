// Our own code, first written in our fork of Follower Tactics (branch overhead-probe, commit 3c461da).
#include "game/HelpUpRing.h"

#include "game/Log.h"

#include <SKSEMenuFramework.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <mutex>
#include <numbers>
#include <string>

namespace fhu::game
{
namespace
{

namespace Im = ImGuiMCP;
namespace Draw = ImGuiMCP::ImDrawListManager;

// One ring: over whom, and how full. There is one for a fallen however many
// are helping them: the time stood by them is the fallen's (game/HelpUp.cpp),
// and until 2026-12-13 each helper had a ring of their own, so two going to
// the player drew two. `at` is a point in the
// world over where the fallen is, and `x`, `y` where that point is on the
// screen, both set on the game thread: the camera and the point are read in
// the player's own update, each frame, as one consistent pair, and the
// callback, which may run on another thread, only draws at `x`, `y`. Until
// 2026-12-07 the callback projected the point itself from a camera read
// outside the game's frame, and the ring blinked whenever anything moved.
// It is anchored to the ground under them, not to a bone: the head
// of one bleeding out sways with the animation, and a ring that followed it
// from tick to tick jumped and flickered (seen in play 2026-12-07).
struct Ring
{
    std::uint32_t targetId{0};
    RE::ActorHandle target;
    RE::NiPoint3 at;
    // Where `at` is on the screen, 0 to 1 from the top left, and whether it
    // is on it at all; the game thread's, each frame (ProjectRings).
    float x{0.0f};
    float y{0.0f};
    bool onScreen{false};
    // What the tick told last: the fill, how fast it grows by itself until
    // the next telling, and how long ago that was (the callback's count).
    float progress{0.0f};
    float rate{0.0f};
    float since{0.0f};
    // The callback's own: the fill as drawn, and how long shown.
    float drawn{0.0f};
    float age{0.0f};
    // The fallen stood: the ring closes, stays whole for a moment and goes,
    // counted in `leaving`. Until 2026-12-11 it was taken away the instant
    // they stood, while still drawn at the three quarters it was told half a
    // second before, and a raise looked like one that had not finished.
    bool finishing{false};
    float leaving{0.0f};
    // The key in its middle, and how bright it is drawn now, 0 to 1.
    RingKey key{RingKey::None};
    std::string_view keyName;
    float keyLit{0.0f};
};

// A ring is told its fill twice a second and grows by itself in between, for
// no longer than this: a tick that comes late does not let it run ahead.
constexpr float kGrowsAlone = 0.6f;
// The ring of one who stood: whole for this long, then gone over this long.
constexpr float kStaysWhole = 0.45f;
constexpr float kFadesOut = 0.3f;

constexpr std::size_t kSlots = 8;
std::mutex g_lock;
std::array<Ring, kSlots> g_rings;
// Whether any ring is shown at all, so that the player's update and the
// callback, which run every frame of the whole game, do nothing but read
// this while nobody is being helped. Written with the lock held.
std::atomic<bool> g_any{false};

// Called with the lock held, after a ring was shown or taken away.
void NoteAny()
{
    bool any = false;
    for (const Ring &ring : g_rings)
        any = any || ring.targetId != 0;
    g_any.store(any);
}

// How high over the ground under the fallen the ring hangs, in game units:
// clear of the head of one kneeling in bleedout (about 75 to 85).
constexpr float kAbove = 115.0f;
// The fallen moved this far over the ground from where the ring hangs --
// pushed, or a ragdoll -- and it is hung over them again.
constexpr float kMoved = 48.0f;

RE::NiPoint3 PointOver(RE::Actor *actor)
{
    RE::NiPoint3 point = actor->GetPosition();
    point.z += kAbove;
    return point;
}

// Whether the fallen has left the place the ring hangs over.
bool Strayed(const RE::NiPoint3 &ring, RE::Actor *actor)
{
    const RE::NiPoint3 now = actor->GetPosition();
    const float dx = now.x - ring.x, dy = now.y - ring.y, dz = now.z + kAbove - ring.z;
    return dx * dx + dy * dy + dz * dz > kMoved * kMoved;
}

RE::NiCamera *CameraUnder(RE::NiAVObject *object)
{
    if (!object)
        return nullptr;
    if (auto *camera = netimmerse_cast<RE::NiCamera *>(object))
        return camera;
    if (auto *node = object->AsNode())
        for (const auto &child : node->GetChildren())
            if (auto *camera = CameraUnder(child.get()))
                return camera;
    return nullptr;
}

// Whether rings are drawn at all: the framework is there.
std::atomic<bool> g_drawing{false};

// Each ring's point put on the screen. On the game thread, from the
// player's update, so the camera's matrix and the point are of one frame.
void ProjectRings()
{
    if (!g_drawing.load() || !g_any.load())
        return;
    std::lock_guard lock(g_lock);
    auto *player = RE::PlayerCamera::GetSingleton();
    auto *camera = CameraUnder(player ? player->cameraRoot.get() : nullptr);
    for (Ring &ring : g_rings)
    {
        if (ring.targetId == 0)
            continue;
        ring.onScreen = false;
        if (!camera)
            continue;
        // Pushed away from the place, or a ragdoll: hung over them again.
        if (const auto target = ring.target.get(); target && Strayed(ring.at, target.get()))
            ring.at = PointOver(target.get());
        float x = 0.0f, y = 0.0f, z = 0.0f;
        if (RE::NiCamera::WorldPtToScreenPt3(camera->GetRuntimeData().worldToCam, camera->GetRuntimeData2().port,
                                             ring.at, x, y, z, 1e-5f) &&
            std::isfinite(x) && std::isfinite(y) && z > 0.0f && x > 0.02f && x < 0.98f && y > 0.03f && y < 0.97f)
        {
            ring.x = x;
            ring.y = 1.0f - y;
            ring.onScreen = true;
        }
    }
}

void __stdcall Render()
{
    if (!g_any.load())
        return;
    auto *ui = RE::UI::GetSingleton();
    if (!ui || ui->GameIsPaused() || SKSEMenuFramework::IsAnyBlockingWindowOpened())
        return;
    const Im::ImGuiIO *io = Im::GetIO();
    const Im::ImVec2 display = io->DisplaySize;
    const float dt = std::isfinite(io->DeltaTime) ? std::clamp(io->DeltaTime, 0.0f, 0.1f) : 0.0f;
    const float scale = std::clamp(display.y / 1080.0f, 0.65f, 2.5f);
    Im::ImDrawList *draw = Im::GetForegroundDrawList();

    std::lock_guard lock(g_lock);
    bool gone = false;
    for (Ring &ring : g_rings)
    {
        if (ring.targetId == 0)
            continue;
        ring.age += dt;
        float out = 1.0f;
        if (ring.finishing)
        {
            // Closed quickly, whole for a moment, then gone.
            ring.drawn += (1.0f - ring.drawn) * (std::min)(1.0f, dt * 20.0f);
            ring.leaving += dt;
            if (ring.leaving >= kStaysWhole + kFadesOut)
            {
                ring = Ring{};
                gone = true;
                continue;
            }
            out = 1.0f - std::clamp((ring.leaving - kStaysWhole) / kFadesOut, 0.0f, 1.0f);
        }
        else
        {
            // Growing by itself between two tellings; and never drawn going
            // back: a knock between them stops it where it is until what is
            // told catches up.
            ring.since += dt;
            const float told =
                std::clamp(ring.progress + ring.rate * (std::min)(ring.since, kGrowsAlone), 0.0f, 1.0f);
            if (told > ring.drawn)
                ring.drawn += (told - ring.drawn) * (std::min)(1.0f, dt * 12.0f);
        }
        if (!ring.onScreen)
            continue;
        // In over a fifth of a second, from a little smaller.
        const float in = std::clamp(ring.age / 0.2f, 0.0f, 1.0f);
        const float radius = 20.0f * scale * (0.7f + 0.3f * in);
        const float thick = 4.5f * scale;
        const Im::ImVec2 centre{ring.x * display.x, ring.y * display.y};
        const auto alpha = [in, out](float of) { return static_cast<int>(of * in * out); };
        Draw::AddCircle(draw, centre, radius, IM_COL32(0, 0, 0, alpha(120.0f)), 48, thick + 2.5f * scale);
        Draw::AddCircle(draw, centre, radius, IM_COL32(255, 255, 255, alpha(70.0f)), 48, thick);
        const float fill = std::clamp(ring.drawn, 0.0f, 1.0f);
        if (fill > 0.005f)
        {
            const float from = -std::numbers::pi_v<float> / 2.0f;
            Draw::PathArcTo(draw, centre, radius, from, from + 2.0f * std::numbers::pi_v<float> * fill, 48);
            Draw::PathStroke(draw, IM_COL32(240, 214, 150, alpha(235.0f)), 0, thick);
        }
        if (ring.key == RingKey::None || ring.finishing || ring.keyName.empty())
            continue;
        // The key: white on a dark disc when it will do, grey until then.
        ring.keyLit += ((ring.key == RingKey::Bright ? 1.0f : 0.0f) - ring.keyLit) * (std::min)(1.0f, dt * 12.0f);
        const float lit = ring.keyLit;
        Draw::AddCircleFilled(draw, centre, radius - thick * 0.5f, IM_COL32(0, 0, 0, alpha(70.0f + 90.0f * lit)), 48);
        const std::string text{ring.keyName};
        const float own = Im::GetFontSize();
        const Im::ImVec2 size = Im::CalcTextSize(text.c_str());
        if (own <= 0.0f || size.x <= 0.0f)
            continue;
        // As large as a letter sits well, a long name smaller; never too small to read.
        const float fit = (std::min)(24.0f * scale / own, 1.6f * radius / size.x);
        const float by = (std::max)(fit, 12.0f * scale / own);
        const Im::ImVec2 at{centre.x - size.x * by * 0.5f, centre.y - size.y * by * 0.5f};
        const int shade = static_cast<int>(170.0f + 85.0f * lit);
        Draw::AddText(draw, Im::GetFont(), own * by, at, IM_COL32(shade, shade, shade, alpha(110.0f + 145.0f * lit)),
                      text.c_str());
    }
    if (gone)
        NoteAny();
}

} // namespace

void InstallHelpUpRings()
{
    if (!SKSEMenuFramework::IsInstalled())
    {
        log::info("ring: SKSE Menu Framework is not installed -- no ring over the fallen; the rest works");
        return;
    }
    if (REL::Module::IsVR())
    {
        log::info("ring: not on VR -- no ring over the fallen; the rest works");
        return;
    }
    // Kept for the life of the process: the framework calls it each frame.
    static const auto *element = SKSEMenuFramework::AddHudElement(Render);
    g_drawing.store(true);
    log::info("ring: drawn over the fallen through SKSE Menu Framework{}", element ? "" : " (no element returned)");
}

bool HelpUpRingsDrawn()
{
    return g_drawing.load();
}

void KeyInHelpUpRing(std::uint32_t targetId, RingKey shown, std::string_view key)
{
    std::lock_guard lock(g_lock);
    for (Ring &ring : g_rings)
        if (ring.targetId == targetId && targetId != 0 && !ring.finishing)
        {
            ring.key = shown;
            ring.keyName = key;
        }
}

void ProjectHelpUpRings()
{
    ProjectRings();
}

void ShowHelpUpRing(RE::Actor *target)
{
    if (!target)
        return;
    std::lock_guard lock(g_lock);
    const std::uint32_t id = target->GetFormID();
    Ring *slot = nullptr;
    for (Ring &ring : g_rings)
        if (ring.targetId == id)
            slot = &ring;
    // One is over them already, for another helper or an earlier attempt:
    // it stays as it is, and what it shows is told by the next update.
    if (slot && !slot->finishing)
        return;
    if (!slot)
        for (Ring &ring : g_rings)
            if (ring.targetId == 0)
            {
                slot = &ring;
                break;
            }
    if (!slot)
        return;
    *slot = Ring{};
    slot->targetId = id;
    slot->target = target->GetHandle();
    slot->at = PointOver(target);
    NoteAny();
}

void UpdateHelpUpRing(std::uint32_t targetId, float progress, float perSecond)
{
    std::lock_guard lock(g_lock);
    for (Ring &ring : g_rings)
        if (ring.targetId == targetId && targetId != 0 && !ring.finishing)
        {
            ring.progress = std::clamp(progress, 0.0f, 1.0f);
            ring.rate = (std::max)(0.0f, perSecond);
            ring.since = 0.0f;
        }
}

void EmptyHelpUpRing(std::uint32_t targetId)
{
    std::lock_guard lock(g_lock);
    for (Ring &ring : g_rings)
        if (ring.targetId == targetId && targetId != 0 && !ring.finishing)
        {
            ring.progress = 0.0f;
            ring.rate = 0.0f;
            ring.since = 0.0f;
            ring.drawn = 0.0f;
        }
}

void FinishHelpUpRing(std::uint32_t targetId)
{
    std::lock_guard lock(g_lock);
    for (Ring &ring : g_rings)
        if (ring.targetId == targetId && targetId != 0 && !ring.finishing)
        {
            ring.finishing = true;
            ring.leaving = 0.0f;
        }
}

void HideHelpUpRing(std::uint32_t targetId)
{
    std::lock_guard lock(g_lock);
    // One that is closing goes by itself.
    for (Ring &ring : g_rings)
        if (ring.targetId == targetId && targetId != 0 && !ring.finishing)
            ring = Ring{};
    NoteAny();
}

void HideAllHelpUpRings()
{
    std::lock_guard lock(g_lock);
    for (Ring &ring : g_rings)
        ring = Ring{};
    NoteAny();
}

} // namespace fhu::game

#include "game/ShakeWatch.h"

#include "game/FallenHold.h"
#include "game/Log.h"
#include "game/Party.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <string>

namespace fhu::game
{
namespace
{

// One number over a second: how far it went, and how often it turned back --
// a drift turns seldom, a tremble nearly every frame.
struct Track
{
    float least{0.0f};
    float most{0.0f};
    float last{0.0f};
    float way{0.0f};  // all its steps added up
    int dir{0};
    int turns{0};
    bool any{false};

    void Add(float value)
    {
        if (!any)
        {
            least = most = last = value;
            any = true;
            return;
        }
        least = (std::min)(least, value);
        most = (std::max)(most, value);
        const float step = value - last;
        way += std::abs(step);
        if (std::abs(step) > 0.002f)
        {
            const int now = step > 0.0f ? 1 : -1;
            turns += dir != 0 && now != dir ? 1 : 0;
            dir = now;
        }
        last = value;
    }
    [[nodiscard]] std::string Say() const
    {
        return any ? fmt::format("{:.2f}/{:.1f}/{}", most - least, way, turns) : std::string{"-"};
    }
};

struct Point
{
    Track x, y, z;
    void Add(const RE::NiPoint3 &at)
    {
        x.Add(at.x);
        y.Add(at.y);
        z.Add(at.z);
    }
    [[nodiscard]] std::string Say() const { return fmt::format("{} {} {}", x.Say(), y.Say(), z.Say()); }
};

struct Second
{
    Hold hold{Hold::None};
    double since{0.0};
    int frames{0};
    Point place;      // the reference's
    Track heading;    // degrees
    Track pitch;
    Point root;       // the 3D's, in the world
    Track rootTurn;   // its own heading, degrees
    Point hips;       // in the world, against the root's place
    Point head;
    Point camera;     // against the root's place
    Track cameraTurn;
    Point speed;      // the controller's
    int awake{0};
};
Second g_second;

float Degrees(float radians) { return radians * 180.0f / std::numbers::pi_v<float>; }
float TurnOf(const RE::NiMatrix3 &rotate) { return Degrees(std::atan2(rotate.entry[0][1], rotate.entry[1][1])); }

void Tell(RE::PlayerCharacter *player, double now)
{
    float nearest = 100000.0f;
    std::string who = "nobody";
    if (auto *lists = RE::ProcessLists::GetSingleton())
        for (const RE::ActorHandle &handle : lists->highActorHandles)
            if (const auto actor = handle.get(); actor && !actor->IsPlayerRef() && actor->Is3DLoaded() && !actor->IsDead())
                if (const float away = actor->GetPosition().GetDistance(player->GetPosition()); away < nearest)
                {
                    nearest = away;
                    who = NameAndId(actor.get());
                }
    bool driven = false, synced = false, bleeding = false, staggering = false;
    player->GetGraphVariableBool("bAnimationDriven", driven);
    player->GetGraphVariableBool("bIsSynced", synced);
    player->GetGraphVariableBool("IsBleedingOut", bleeding);
    player->GetGraphVariableBool("IsStaggering", staggering);
    const auto *controller = player->GetCharController();
    const Second &s = g_second;
    log::info("shake: {} {:.2f} s {} frames | place {} | heading {} pitch {} | root {} turn {} | hips {} | head {} | "
              "camera {} turn {} | speed {} | AI on {}, driven {}, synced {}, bleeding {}, staggering {}, controller "
              "{:#x} | nearest {} {:.0f}",
              ToString(s.hold), now - s.since, s.frames, s.place.Say(), s.heading.Say(), s.pitch.Say(), s.root.Say(),
              s.rootTurn.Say(), s.hips.Say(), s.head.Say(), s.camera.Say(), s.cameraTurn.Say(), s.speed.Say(), s.awake,
              driven, synced, bleeding, staggering, controller ? controller->flags.underlying() : 0u, who, nearest);
}

} // namespace

void WatchShake()
{
    auto *player = RE::PlayerCharacter::GetSingleton();
    const Hold hold = HoldOf(player);
    const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (hold != g_second.hold || now - g_second.since >= 1.0)
    {
        if (g_second.hold != Hold::None && g_second.frames > 1)
            Tell(player, now);
        g_second = {};
        g_second.hold = hold;
        g_second.since = now;
    }
    if (hold == Hold::None || !player->Is3DLoaded())
        return;
    Second &s = g_second;
    ++s.frames;
    s.awake += player->IsAIEnabled() ? 1 : 0;
    s.place.Add(player->GetPosition());
    s.heading.Add(Degrees(player->GetAngleZ()));
    s.pitch.Add(Degrees(player->GetAngleX()));
    if (auto *root = player->Get3D(false))
    {
        const RE::NiPoint3 at = root->world.translate;
        s.root.Add(at);
        s.rootTurn.Add(TurnOf(root->world.rotate));
        static const RE::BSFixedString hips{"NPC Pelvis [Pelv]"};
        static const RE::BSFixedString head{"NPC Head [Head]"};
        if (const auto *node = root->GetObjectByName(hips))
            s.hips.Add(node->world.translate - at);
        if (const auto *node = root->GetObjectByName(head))
            s.head.Add(node->world.translate - at);
        if (const auto *camera = RE::PlayerCamera::GetSingleton(); camera && camera->cameraRoot)
        {
            s.camera.Add(camera->cameraRoot->world.translate - at);
            s.cameraTurn.Add(TurnOf(camera->cameraRoot->world.rotate));
        }
    }
    if (auto *controller = player->GetCharController())
    {
        RE::hkVector4 speed;
        controller->GetLinearVelocityImpl(speed);
        alignas(16) float v[4];
        _mm_store_ps(v, speed.quad);
        s.speed.Add({v[0], v[1], v[2]});
    }
}

} // namespace fhu::game

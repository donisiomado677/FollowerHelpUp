#include "game/Watch.h"

#include "game/Log.h"
#include "game/Party.h"

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <vector>

namespace fhu::game
{
namespace
{

// How long one who stood up is watched, and how often a line is written.
constexpr double kWatchSeconds = 10.0;
constexpr double kWatchEvery = 1.0;

// Graph variables that may tell an animation still in bleedout, or one that
// takes no orders. Not every graph has each of them: one it lacks reads "-".
constexpr const char *kBoolVariables[] = {"IsBleedingOut", "bIsBleedingOut", "IsAttacking",    "IsStaggering",
                                          "IsRecoiling",   "IsBlocking",     "bAnimationDriven", "bIsSynced",
                                          "bAllowRotation", "IsEquipping",   "IsUnequipping",  "bInJumpState"};
constexpr const char *kIntVariables[] = {"iState", "iGetUpType", "iSyncIdleLocomotion"};

struct Watched
{
    RE::ActorHandle actor;
    std::uint32_t id{0};
    std::string why;
    double since{0.0};
    double next{0.0};
};

std::mutex g_lock;
std::vector<Watched> g_watched;
std::atomic<bool> g_dumpAsked{false};

double SteadySeconds()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::string Variables(RE::Actor *actor)
{
    std::string said;
    for (const char *name : kBoolVariables)
    {
        bool value = false;
        const bool found = actor->GetGraphVariableBool(name, value);
        said += fmt::format(" {}={}", name, found ? (value ? "1" : "0") : "-");
    }
    for (const char *name : kIntVariables)
    {
        std::int32_t value = 0;
        const bool found = actor->GetGraphVariableInt(name, value);
        said += found ? fmt::format(" {}={}", name, value) : fmt::format(" {}=-", name);
    }
    return said;
}

// One line: everything of the game's own word on them that we can read.
void SayState(RE::Actor *actor, const std::string &tag)
{
    if (!actor)
        return;
    const auto *state = actor->AsActorState();
    auto *values = actor->AsActorValueOwner();
    const auto &flags = actor->GetActorRuntimeData().boolFlags;
    const auto target = actor->GetActorRuntimeData().currentCombatTarget.get();
    log::info("watch: {} [{}] -- life state {}, bleeding out {}, health {:.0f} of {:.0f}, no-recovery {}, "
              "essential {}, in combat {} (target {}), weapon drawn {}, attack state {}, knock state {}, "
              "sit/sleep {}, AI on {}, 3D {};{}",
              NameAndId(actor), tag, state ? static_cast<int>(state->GetLifeState()) : -1,
              state && state->IsBleedingOut(), values ? values->GetActorValue(RE::ActorValue::kHealth) : 0.0f,
              values ? values->GetPermanentActorValue(RE::ActorValue::kHealth) : 0.0f,
              flags.all(RE::Actor::BOOL_FLAGS::kNoBleedoutRecovery), flags.all(RE::Actor::BOOL_FLAGS::kEssential),
              actor->IsInCombat(), target ? NameAndId(target.get()) : std::string{"none"},
              state && state->IsWeaponDrawn(), state ? static_cast<int>(state->GetAttackState()) : -1,
              state ? static_cast<int>(state->GetKnockState()) : -1,
              state ? static_cast<int>(state->GetSitSleepState()) : -1, actor->IsAIEnabled(), actor->Is3DLoaded(),
              Variables(actor));
}

} // namespace

void WatchAfterStand(RE::Actor *actor, const char *why)
{
    if (!actor)
        return;
    const double now = SteadySeconds();
    const std::uint32_t id = actor->GetFormID();
    std::scoped_lock guard{g_lock};
    std::erase_if(g_watched, [id](const Watched &w) { return w.id == id; });
    g_watched.push_back({actor->GetHandle(), id, why ? why : "", now, now});
}

void AskStateDump()
{
    g_dumpAsked = true;
}

void StepWatches()
{
    if (g_dumpAsked.exchange(false))
    {
        auto *player = RE::PlayerCharacter::GetSingleton();
        SayState(player, "asked from the menu");
        for (RE::Actor *follower : PartyNearby())
            SayState(follower, "asked from the menu");
    }
    const double now = SteadySeconds();
    std::vector<std::pair<RE::ActorHandle, std::string>> due;
    {
        std::scoped_lock guard{g_lock};
        if (g_watched.empty())
            return;
        for (Watched &w : g_watched)
            if (now >= w.next)
            {
                due.emplace_back(w.actor, fmt::format("{:.1f} s after standing up ({})", now - w.since, w.why));
                w.next = now + kWatchEvery;
            }
        std::erase_if(g_watched, [now](const Watched &w) { return now - w.since > kWatchSeconds; });
    }
    for (const auto &[handle, tag] : due)
        if (const auto actor = handle.get())
            SayState(actor.get(), tag);
}

void ForgetWatches()
{
    std::scoped_lock guard{g_lock};
    g_watched.clear();
    g_dumpAsked = false;
}

} // namespace fhu::game

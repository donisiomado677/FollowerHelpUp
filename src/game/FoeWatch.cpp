#include "game/FoeWatch.h"

#include "game/Log.h"
#include "game/Party.h"

#include <algorithm>
#include <string>
#include <string_view>

namespace fhu::game
{
namespace
{

constexpr double kWatchSeconds = 10.0;

std::vector<RE::ActorHandle> g_watched;
double g_upAt = 0.0;
// Those seen attacking at some frame since the last look.
std::vector<RE::ActorHandle> g_attacked;

void SampleAttacks(const std::vector<RE::ActorHandle> &foes)
{
    for (const RE::ActorHandle &handle : foes)
    {
        const auto foe = handle.get();
        if (foe && !foe->IsDead() && foe->Is3DLoaded() && foe->IsAttacking() &&
            std::ranges::find(g_attacked, handle) == g_attacked.end())
            g_attacked.push_back(handle);
    }
}

std::string_view WeaponOf(RE::Actor *foe)
{
    // Through AsActorState: the base sits elsewhere on 1.6.629 and later.
    const auto *state = foe->AsActorState();
    if (!state)
        return "?";
    switch (state->GetWeaponState())
    {
    case RE::WEAPON_STATE::kSheathed:
        return "sheathed";
    case RE::WEAPON_STATE::kWantToDraw:
        return "to draw";
    case RE::WEAPON_STATE::kDrawing:
        return "drawing";
    case RE::WEAPON_STATE::kDrawn:
        return "drawn";
    case RE::WEAPON_STATE::kWantToSheathe:
        return "to sheathe";
    case RE::WEAPON_STATE::kSheathing:
        return "sheathing";
    }
    return "?";
}

std::string Describe(const RE::ActorHandle &handle, RE::PlayerCharacter *player)
{
    const auto foePtr = handle.get();
    RE::Actor *foe = foePtr.get();
    if (!foe)
        return "gone";
    if (foe->IsDead())
        return NameAndId(foe) + " dead";
    if (!foe->Is3DLoaded())
        return NameAndId(foe) + " unloaded";
    const auto &data = foe->GetActorRuntimeData();
    const auto target = data.currentCombatTarget.get();
    std::string controller = "none";
    if (const auto *c = data.combatController)
    {
        const auto aim = c->targetHandle.get();
        controller = fmt::format("at {}, started {}, stopped {}, ignoring {}, inactive {}", NameAndId(aim.get()),
                                 c->startedCombat, c->stoppedCombat, c->ignoringCombat, c->inactive);
    }
    const auto *package = foe->GetCurrentPackage();
    return fmt::format("{} in combat {}, target {}, weapon {}, attacked {}, hostile {}, {:.0f} away, package {:08X}, "
                       "controller [{}]",
                       NameAndId(foe), foe->IsInCombat(), NameAndId(target.get()), WeaponOf(foe),
                       std::ranges::find(g_attacked, handle) != g_attacked.end(), foe->IsHostileToActor(player),
                       player->GetPosition().GetDistance(foe->GetPosition()), package ? package->GetFormID() : 0u,
                       controller);
}

} // namespace

void WatchFoesAfterFall(std::vector<RE::ActorHandle> foes, double now)
{
    g_watched = std::move(foes);
    g_upAt = now;
}

void SampleFoes(const std::vector<RE::ActorHandle> &foesOfFall)
{
    SampleAttacks(foesOfFall);
    SampleAttacks(g_watched);
}

void SayFoes(RE::PlayerCharacter *player, const std::vector<RE::ActorHandle> &foesOfFall, bool playerDown,
             bool inPair, double now)
{
    if (!player)
        return;
    if (playerDown || player->IsDead())
        g_watched.clear();
    const std::vector<RE::ActorHandle> &foes = playerDown ? foesOfFall : g_watched;
    if (foes.empty())
    {
        g_attacked.clear();
        return;
    }
    const auto *state = player->AsActorState();
    log::info("foes: {} -- the player in combat {}, life state {}, in the animation {}; {} of this fall",
              playerDown ? std::string{"the player down"} : fmt::format("the player up {:.1f} s", now - g_upAt),
              player->IsInCombat(), state ? static_cast<int>(state->GetLifeState()) : -1, inPair, foes.size());
    // At a glance: how many of them fight, and whom.
    int alive = 0, inCombat = 0, onPlayer = 0, onOthers = 0, drawn = 0, attacked = 0;
    for (const RE::ActorHandle &handle : foes)
    {
        const auto foe = handle.get();
        if (!foe || foe->IsDead() || !foe->Is3DLoaded())
            continue;
        ++alive;
        inCombat += foe->IsInCombat() ? 1 : 0;
        const auto target = foe->GetActorRuntimeData().currentCombatTarget.get();
        onPlayer += target && target->IsPlayerRef() ? 1 : 0;
        onOthers += target && !target->IsPlayerRef() ? 1 : 0;
        drawn += WeaponOf(foe.get()) == "drawn" ? 1 : 0;
        attacked += std::ranges::find(g_attacked, handle) != g_attacked.end() ? 1 : 0;
    }
    std::string party;
    for (RE::Actor *one : PartyNearby())
    {
        const auto *theirs = one->AsActorState();
        party += fmt::format("{}{} {}", party.empty() ? "" : ", ", NameOf(one),
                             theirs && theirs->IsBleedingOut() ? "DOWN"
                             : one->IsInCombat()               ? "in combat"
                                                               : "out of combat");
    }
    log::info("foes:   alive {}, in combat {}, on the player {}, on others {}, weapon drawn {}, attacked {}; party: {}",
              alive, inCombat, onPlayer, onOthers, drawn, attacked, party.empty() ? "nobody" : party);
    for (const RE::ActorHandle &foe : foes)
        log::info("foes:   {}", Describe(foe, player));
    g_attacked.clear();
    if (!playerDown && now - g_upAt >= kWatchSeconds)
        g_watched.clear();
}

bool WatchingFoes()
{
    return !g_watched.empty();
}

const std::vector<RE::ActorHandle> &WatchedFoes()
{
    return g_watched;
}

void ForgetFoeWatch()
{
    g_watched.clear();
    g_attacked.clear();
}

} // namespace fhu::game

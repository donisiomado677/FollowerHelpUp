#include "game/Party.h"

#include "core/FollowerKey.h"

namespace fhu::game
{

namespace
{

// Where a form is defined, as core's key wants it: nowhere, for one made
// while the game ran or one with no file behind it.
[[nodiscard]] FormOrigin OriginOf(const RE::TESForm *form)
{
    if (!form || form->IsDynamicForm())
        return {};
    const RE::TESFile *definedIn = form->GetFile(0);
    if (!definedIn)
        return {};
    return {definedIn->GetFilename(), form->GetLocalFormID()};
}

} // namespace

bool InParty(RE::Actor *actor)
{
    if (!actor || actor->IsDead() || !actor->IsPlayerTeammate())
        return false;
    // With the player by magic, not by choice.
    if (actor->IsSummoned() || actor->IsCommandedActor())
        return false;
    return actor->HasKeywordString("ActorTypeNPC");
}

std::vector<RE::Actor *> PartyNearby()
{
    std::vector<RE::Actor *> party;
    const auto *lists = RE::ProcessLists::GetSingleton();
    if (!lists)
        return party;
    for (const RE::ActorHandle &handle : lists->highActorHandles)
        if (const auto actor = handle.get(); InParty(actor.get()))
            party.push_back(actor.get());
    return party;
}

bool OnPlayersSide(RE::Actor *actor, bool evenDead)
{
    if (!actor || (!evenDead && actor->IsDead()))
        return false;
    if (actor->IsPlayerRef() || actor->IsPlayerTeammate())
        return true;
    if (!actor->IsCommandedActor())
        return false;
    const auto commander = actor->GetCommandingActor();
    return commander && (commander->IsPlayerRef() || InParty(commander.get()));
}

namespace
{
// Calls `each` with everyone fighting the party until it returns false.
template <class Each> void ForEachFoe(Each each)
{
    const auto *lists = RE::ProcessLists::GetSingleton();
    if (!lists)
        return;
    for (const RE::ActorHandle &handle : lists->highActorHandles)
    {
        const auto other = handle.get();
        RE::Actor *one = other.get();
        if (!one || one->IsDead() || !one->IsInCombat() || OnPlayersSide(one))
            continue;
        const auto target = one->GetActorRuntimeData().currentCombatTarget.get();
        if (target && OnPlayersSide(target.get(), true) && !each(one))
            return;
    }
}
} // namespace

bool FoesFightParty()
{
    bool any = false;
    ForEachFoe([&](RE::Actor *) {
        any = true;
        return false;
    });
    return any;
}

Foes FoesOfParty()
{
    Foes foes;
    ForEachFoe([&](RE::Actor *one) {
        if (!foes.first)
            foes.first = one;
        ++foes.count;
        foes.all.push_back(one);
        return true;
    });
    return foes;
}

int HostilesNear(RE::Actor *player, float within)
{
    const auto *lists = RE::ProcessLists::GetSingleton();
    if (!lists || !player)
        return 0;
    int found = 0;
    for (const RE::ActorHandle &handle : lists->highActorHandles)
    {
        const auto other = handle.get();
        RE::Actor *one = other.get();
        if (!one || one->IsDead() || !one->Is3DLoaded() || OnPlayersSide(one) || !one->IsHostileToActor(player))
            continue;
        if (player->GetPosition().GetDistance(one->GetPosition()) <= within)
            ++found;
    }
    return found;
}

std::string NameOf(RE::Actor *actor)
{
    const char *name = actor ? actor->GetDisplayFullName() : nullptr;
    return name && name[0] != '\0' ? std::string(name) : std::string("someone");
}

std::string NameAndId(RE::Actor *actor)
{
    if (!actor)
        return "nobody";
    return fmt::format("{} ({:08X})", NameOf(actor), actor->GetFormID());
}

Who WhoIs(RE::Actor *actor)
{
    Who who;
    who.name = NameOf(actor);
    if (actor)
        who.key = FollowerKeyOf(OriginOf(actor->GetActorBase()), OriginOf(actor), actor->GetFormID());
    return who;
}

} // namespace fhu::game

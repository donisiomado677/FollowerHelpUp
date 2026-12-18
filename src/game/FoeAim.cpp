// Our own code.
#include "game/FoeAim.h"

#include "game/Log.h"
#include "game/Party.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <string>
#include <vector>

namespace fhu::game
{
namespace
{

// The standard selector's own fields (AE 1.6.1170, read 2026-12-05 and
// again 2026-12-16; vtable 212096, its pick asked at slot 6, 47191).
constexpr std::ptrdiff_t kOwner = 0x10;    // its combat controller
constexpr std::ptrdiff_t kPick = 0x18;     // the handle it keeps
constexpr std::ptrdiff_t kFlags = 0x20;    // bit 0 on, bit 1 passed over
constexpr std::ptrdiff_t kPickedAt = 0x28; // the AI clock at the pick
constexpr std::ptrdiff_t kKeepFor = 0x2C;  // seconds the pick is kept
constexpr std::uint32_t kOn = 0x1u;
constexpr std::uint32_t kPassedOver = 0x2u;

// Kept a little longer than a look (0.5 s), so that it runs out of itself
// once the looks stop: on arrival, or when the order takes over.
constexpr float kKeepSeconds = 1.25f;

// The last pick is kept unless another stands this much nearer the fallen:
// two enemies about as near would otherwise trade places every look, and
// the helper would turn back and forth between them.
constexpr float kNearerBy = 100.0f;

struct Aimed
{
    std::uint32_t helperId{0};
    std::uint32_t foeId{0};
};
std::vector<Aimed> g_aimed;

template <class T>
T Read(const void *base, std::ptrdiff_t at)
{
    T value{};
    std::memcpy(&value, static_cast<const std::byte *>(base) + at, sizeof(T));
    return value;
}

template <class T>
void Write(void *base, std::ptrdiff_t at, T value)
{
    std::memcpy(static_cast<std::byte *>(base) + at, &value, sizeof(T));
}

// The selector the controller asks first, if it is the engine's standard
// one and its own; else null, with the reason.
void *AskedFirst(RE::CombatController *controller, const char *&why)
{
    static const std::uintptr_t standard =
        REL::Relocation<std::uintptr_t>{RE::VTABLE_CombatTargetSelectorStandard[0]}.address();
    for (auto *one : controller->GetRuntimeData().targetSelectors)
    {
        if (!one)
            continue;
        const auto flags = Read<std::uint32_t>(one, kFlags);
        if ((flags & kOn) == 0 || (flags & kPassedOver) != 0)
            continue;
        if (Read<std::uintptr_t>(one, 0) != standard)
        {
            why = "the first selector is not the engine's standard one";
            return nullptr;
        }
        if (Read<std::uintptr_t>(one, kOwner) != reinterpret_cast<std::uintptr_t>(controller))
        {
            why = "the first selector is not this controller's";
            return nullptr;
        }
        return one;
    }
    why = "no selector asked";
    return nullptr;
}

std::vector<RE::ActorHandle> TargetsOf(RE::CombatGroup *group)
{
    std::vector<RE::ActorHandle> handles;
    RE::BSReadLockGuard guard{group->lock};
    handles.reserve(group->targets.size());
    for (const RE::CombatTarget &target : group->targets)
        handles.push_back(target.targetHandle);
    return handles;
}

bool Fightable(RE::Actor *foe)
{
    if (!foe || foe->IsDead() || !foe->Is3DLoaded() || foe->IsDisabled() || foe->IsPlayerRef() ||
        foe->IsPlayerTeammate())
        return false;
    const auto *state = foe->AsActorState();
    return !(state && state->IsBleedingOut());
}

} // namespace

std::string AimAtFoeNearest(RE::Actor *helper, RE::Actor *fallen)
{
    if (!helper || !fallen)
        return "nobody to aim";
    if (!REL::Module::IsAE() || REL::Module::IsVR())
        return "not on this runtime";
    auto *controller = helper->GetActorRuntimeData().combatController;
    if (!controller)
        return "no fight of the engine's";
    auto *group = controller->combatGroup;
    if (!group)
        return "no combat group";
    const char *why = nullptr;
    void *selector = AskedFirst(controller, why);
    if (!selector)
        return why;

    const std::uint32_t id = helper->GetFormID();
    auto last = std::ranges::find(g_aimed, id, &Aimed::helperId);
    RE::Actor *best = nullptr;
    float bestAway = 0.0f;
    RE::Actor *kept = nullptr;
    float keptAway = 0.0f;
    int known = 0;
    const std::vector<RE::ActorHandle> targets = TargetsOf(group);
    for (const RE::ActorHandle &handle : targets)
    {
        const auto ptr = handle.get();
        RE::Actor *foe = ptr.get();
        if (!Fightable(foe))
            continue;
        ++known;
        const float away = foe->GetPosition().GetDistance(fallen->GetPosition());
        if (!best || away < bestAway)
        {
            best = foe;
            bestAway = away;
        }
        if (last != g_aimed.end() && foe->GetFormID() == last->foeId)
        {
            kept = foe;
            keptAway = away;
        }
    }
    if (!best)
    {
        if (last != g_aimed.end())
            g_aimed.erase(last);
        return fmt::format("none of the {} the group fights can be aimed at", targets.size());
    }
    RE::Actor *pick = kept && !(bestAway + kNearerBy < keptAway) ? kept : best;
    const float pickAway = pick == kept ? keptAway : bestAway;

    const auto before = Read<RE::ActorHandle>(selector, kPick);
    Write<float>(selector, kKeepFor, kKeepSeconds);
    Write<float>(selector, kPickedAt, RE::AITimer::QTimer());
    Write<std::uint32_t>(selector, kPick, pick->GetHandle().native_handle());

    const bool changed = last == g_aimed.end() || last->foeId != pick->GetFormID();
    if (last == g_aimed.end())
        g_aimed.push_back({id, pick->GetFormID()});
    else
        last->foeId = pick->GetFormID();

    const auto beforePtr = before.get();
    return fmt::format("{}{} ({:.0f} from the player, {:.0f} from them; {} of the group's {} fightable){}",
                       changed ? "NEW " : "", NameAndId(pick), pickAway,
                       pick->GetPosition().GetDistance(helper->GetPosition()), known, targets.size(),
                       beforePtr.get() != pick
                           ? fmt::format("; the selector kept {}", beforePtr ? NameAndId(beforePtr.get()) : "nobody")
                           : std::string{});
}

void ForgetFoeAim(std::uint32_t helperId)
{
    std::erase_if(g_aimed, [helperId](const Aimed &a) { return a.helperId == helperId; });
}

void ForgetFoeAims()
{
    g_aimed.clear();
}

} // namespace fhu::game

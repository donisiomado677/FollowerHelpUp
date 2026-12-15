#include "game/PlayerHeal.h"

#include "game/Log.h"
#include "game/OwnFall.h"
#include "game/Party.h"

#include <chrono>
#include <mutex>

namespace fhu::game
{
namespace
{

// A heal not taken within this long is forgotten: the player stood up some
// other way, or the tick was not looking.
constexpr double kHealKeptSeconds = 2.0;

std::mutex g_lock;
std::optional<HealOnPlayer> g_heal;
double g_healAt = 0.0;

double SteadySeconds()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::string FormName(const RE::TESForm *form, RE::FormID id)
{
    const char *name = form ? form->GetName() : nullptr;
    return fmt::format("{} ({:08X})", name && *name ? name : "?", id);
}

std::string RefName(RE::TESObjectREFR *ref)
{
    if (!ref)
        return "nobody";
    if (auto *actor = ref->As<RE::Actor>())
        return NameAndId(actor);
    return FormName(ref, ref->GetFormID());
}

// Restores health, and is meant as help: a value modifier (or its peak or
// dual kinds) on health, neither hostile nor detrimental.
bool Heals(const RE::EffectSetting *effect)
{
    if (!effect || effect->IsHostile() || effect->IsDetrimental())
        return false;
    using A = RE::EffectSetting::Archetype;
    switch (effect->GetArchetype())
    {
    case A::kValueModifier:
    case A::kPeakValueModifier:
        return effect->data.primaryAV == RE::ActorValue::kHealth;
    case A::kDualValueModifier:
        return effect->data.primaryAV == RE::ActorValue::kHealth ||
               effect->data.secondaryAV == RE::ActorValue::kHealth;
    default:
        return false;
    }
}

bool OnDownedPlayer(RE::TESObjectREFR *target)
{
    return target && target->IsPlayerRef() && PlayerDownByOwnFall();
}

class Sink final : public RE::BSTEventSink<RE::TESHitEvent>, public RE::BSTEventSink<RE::TESMagicEffectApplyEvent>
{
public:
    RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent *event,
                                          RE::BSTEventSource<RE::TESHitEvent> *) override
    {
        if (!event || !OnDownedPlayer(event->target.get()))
            return RE::BSEventNotifyControl::kContinue;
        log::info("player down: hit by {} with {}, projectile {}", RefName(event->cause.get()),
                  FormName(RE::TESForm::LookupByID(event->source), event->source),
                  FormName(RE::TESForm::LookupByID(event->projectile), event->projectile));
        return RE::BSEventNotifyControl::kContinue;
    }

    RE::BSEventNotifyControl ProcessEvent(const RE::TESMagicEffectApplyEvent *event,
                                          RE::BSTEventSource<RE::TESMagicEffectApplyEvent> *) override
    {
        if (!event || !OnDownedPlayer(event->target.get()))
            return RE::BSEventNotifyControl::kContinue;
        auto *effect = RE::TESForm::LookupByID<RE::EffectSetting>(event->magicEffect);
        auto *caster = event->caster.get();
        auto *casterActor = caster ? caster->As<RE::Actor>() : nullptr;
        const bool heals = Heals(effect);
        const bool byParty = casterActor && !casterActor->IsPlayerRef() && InParty(casterActor);
        log::info("player down: effect {} from {} -- archetype {}, value {}, hostile {}, detrimental {}{}",
                  FormName(effect, event->magicEffect), RefName(caster),
                  effect ? static_cast<int>(effect->GetArchetype()) : -1,
                  effect ? static_cast<int>(effect->data.primaryAV) : -1, effect && effect->IsHostile(),
                  effect && effect->IsDetrimental(),
                  heals ? (byParty ? " -- a follower's heal: stands them up" : " -- a heal, not a follower's") : "");
        if (heals && byParty)
        {
            std::scoped_lock guard{g_lock};
            g_heal = HealOnPlayer{casterActor->GetFormID(), FormName(effect, event->magicEffect)};
            g_healAt = SteadySeconds();
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};

Sink g_sink;

} // namespace

void InstallPlayerHeal()
{
    static std::atomic_flag installed;
    if (installed.test_and_set())
        return;
    if (auto *events = RE::ScriptEventSourceHolder::GetSingleton())
    {
        events->AddEventSink<RE::TESHitEvent>(&g_sink);
        events->AddEventSink<RE::TESMagicEffectApplyEvent>(&g_sink);
        log::info("own fall: a follower's healing spell stands the downed player up; hits and effects on them are "
                  "written to the log");
    }
    else
        log::warn("own fall: the game's events cannot be listened for -- a healing spell will not stand the player up");
}

std::optional<HealOnPlayer> TakeHealOnPlayer()
{
    std::scoped_lock guard{g_lock};
    std::optional<HealOnPlayer> heal;
    if (g_heal && SteadySeconds() - g_healAt <= kHealKeptSeconds)
        heal = g_heal;
    g_heal.reset();
    return heal;
}

void ForgetHealOnPlayer()
{
    std::scoped_lock guard{g_lock};
    g_heal.reset();
}

} // namespace fhu::game

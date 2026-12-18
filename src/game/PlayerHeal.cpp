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

// What a heal must give in all, as a share of the player's health, to
// stand them up: a spell meant to heal, not a perk's trickle (seen
// 2026-12-15: Paths of Empyrean's restoration perks laid 5-10 health on the
// downed player each few seconds, and stood them up at once).
constexpr float kHealShare = 0.10f;

// An effect whose amount could not be read counts when a hit of the same
// follower comes with it this close -- an aimed or touched spell.
constexpr double kHitPairSeconds = 1.0;

std::mutex g_lock;
std::optional<HealOnPlayer> g_heal;
double g_healAt = 0.0;
std::optional<HealOnPlayer> g_unread; // a heal whose amount was not found
double g_unreadAt = 0.0;
RE::FormID g_unreadEffect = 0;
std::uint32_t g_hitBy = 0;
double g_hitAt = 0.0;
RE::FormID g_hitSource = 0;

// A follower's concentration heal too small at once: it pours so much a
// second while the caster holds it, and is added up while it stays on the
// player (review of rc1: concentration heals never stood them up). How much
// it gives once on them is not known for a player held down (the engine does
// not heal them): the effect's own magnitude, a second at a time, is what is
// counted.
struct Pouring
{
    std::uint32_t casterId{0};
    const RE::EffectSetting *effect{nullptr};
    std::string name;
    float given{0.0f};
    double lastAt{0.0};
};
std::vector<Pouring> g_pouring;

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

// Restores health, and is meant as help: a value modifier (or its dual
// kind) on health, neither hostile nor detrimental. (A peak value modifier
// on health raises its most, it heals nothing.) Not one with Recover: that
// raises the value while it lasts and takes it back, a fortify.
bool Fortifies(const RE::EffectSetting *effect)
{
    return effect && effect->data.flags.any(RE::EffectSetting::EffectSettingData::Flag::kRecover);
}

bool Heals(const RE::EffectSetting *effect)
{
    if (!effect || effect->IsHostile() || effect->IsDetrimental() || Fortifies(effect))
        return false;
    using A = RE::EffectSetting::Archetype;
    switch (effect->GetArchetype())
    {
    case A::kValueModifier:
        return effect->data.primaryAV == RE::ActorValue::kHealth;
    case A::kDualValueModifier:
        return effect->data.primaryAV == RE::ActorValue::kHealth ||
               effect->data.secondaryAV == RE::ActorValue::kHealth;
    default:
        return false;
    }
}

// The effect as laid on the player: the newest of this kind from this
// caster. Null when it is not (or no longer) among their effects.
RE::ActiveEffect *Laid(RE::Actor *player, const RE::EffectSetting *effect, RE::Actor *caster)
{
    auto *target = player->AsMagicTarget();
    auto *list = target ? target->GetActiveEffectList() : nullptr;
    if (!list)
        return nullptr;
    RE::ActiveEffect *newest = nullptr;
    for (RE::ActiveEffect *active : *list)
    {
        if (!active || active->GetBaseObject() != effect || active->caster.get().get() != caster)
            continue;
        if (!newest || active->elapsedSeconds < newest->elapsedSeconds)
            newest = active;
    }
    return newest;
}

const char *CastingName(RE::MagicSystem::CastingType type)
{
    switch (type)
    {
    case RE::MagicSystem::CastingType::kConstantEffect:
        return "constant (ability, perk, aura)";
    case RE::MagicSystem::CastingType::kFireAndForget:
        return "fire and forget";
    case RE::MagicSystem::CastingType::kConcentration:
        return "concentration";
    case RE::MagicSystem::CastingType::kScroll:
        return "scroll";
    default:
        return "?";
    }
}

// The first of a cast's effects names it: a spell's own heal comes first and
// a perk's extra effect on the same cast after it (seen 2026-12-15: Heal
// Other stood the player up and was named "Mercy Restore Health - Level 2").
// A pending one still fresh is kept.
void Pend(std::optional<HealOnPlayer> &slot, double &at, std::uint32_t casterId, const std::string &effect)
{
    const double now = SteadySeconds();
    if (slot && now - at <= kHealKeptSeconds)
        return;
    slot = HealOnPlayer{casterId, effect};
    at = now;
}

// The hit came from a spell that carries this effect: an aimed or touched
// heal, not a blow or an arrow of the same follower's.
bool SpellCarries(RE::FormID source, RE::FormID effect)
{
    auto *form = source ? RE::TESForm::LookupByID<RE::TESForm>(source) : nullptr;
    auto *item = form ? skyrim_cast<RE::MagicItem *>(form) : nullptr;
    if (!item || !effect)
        return false;
    return std::ranges::any_of(item->effects, [effect](const RE::Effect *e) {
        return e && e->baseEffect && e->baseEffect->GetFormID() == effect;
    });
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
        if (auto *cause = event->cause.get())
        {
            const double now = SteadySeconds();
            std::scoped_lock guard{g_lock};
            g_hitBy = cause->GetFormID();
            g_hitAt = now;
            g_hitSource = event->source;
            if (g_unread && g_unread->casterId == g_hitBy && now - g_unreadAt <= kHitPairSeconds &&
                SpellCarries(g_hitSource, g_unreadEffect))
            {
                log::info("player down: {} came with a hit of theirs -- stands them up", g_unread->effect);
                Pend(g_heal, g_healAt, g_unread->casterId, g_unread->effect);
                g_unread.reset();
            }
            // What the engine puts there for a heal is not known (staff,
            // scroll, perk): said, so a heal that did nothing can be read.
            else if (g_unread && g_unread->casterId == g_hitBy && now - g_unreadAt <= kHitPairSeconds)
                log::info("player down: a hit of the healer's with source {:08X}, not a spell carrying {} -- not paired",
                          g_hitSource, g_unread->effect);
        }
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
        const std::string name = FormName(effect, event->magicEffect);
        std::string what;
        enum class Verdict { None, Stands, Small, Constant, Unread, Pours } verdict = Verdict::None;
        RE::ActiveEffect *pours = nullptr;
        if (heals && byParty)
        {
            auto *player = event->target.get()->As<RE::Actor>();
            RE::ActiveEffect *laid = Laid(player, effect, casterActor);
            if (!laid)
            {
                verdict = Verdict::Unread;
                what = "amount not found";
            }
            else
            {
                // Over time: so much a second for so long; at once: the amount.
                const float total = laid->magnitude * (laid->duration > 1.0f ? laid->duration : 1.0f);
                auto *owner = player->AsActorValueOwner();
                const float max = owner ? owner->GetPermanentActorValue(RE::ActorValue::kHealth) : 0.0f;
                const RE::MagicItem *spell = laid->spell;
                const auto casting = spell ? spell->GetCastingType() : RE::MagicSystem::CastingType::kConstantEffect;
                what = fmt::format("{:.0f} for {:.1f} s = {:.0f} of the {:.0f} it takes, from {} ({})", laid->magnitude,
                                   laid->duration, total, kHealShare * max,
                                   spell ? FormName(spell, spell->GetFormID()) : std::string{"no spell"},
                                   CastingName(casting));
                if (!spell || casting == RE::MagicSystem::CastingType::kConstantEffect)
                    verdict = Verdict::Constant;
                else if (total + 0.5f < kHealShare * max && casting == RE::MagicSystem::CastingType::kConcentration)
                {
                    verdict = Verdict::Pours;
                    pours = laid;
                }
                else if (total + 0.5f < kHealShare * max)
                    verdict = Verdict::Small;
                else
                    verdict = Verdict::Stands;
            }
        }
        const char *said = "";
        switch (verdict)
        {
        case Verdict::Stands: said = " -- a follower's heal: stands them up"; break;
        case Verdict::Small: said = " -- a follower's heal, too small to stand them up"; break;
        case Verdict::Constant: said = " -- a follower's ability or perk: does not stand them up"; break;
        case Verdict::Unread: said = " -- a follower's heal of unknown size: stands them up with a hit of that spell"; break;
        case Verdict::Pours: said = " -- a follower's concentration heal: added up while it lasts"; break;
        default: break;
        }
        // One line for each follower's heal on the downed player, with what
        // came of it; nothing for anything else that lands on them.
        if (verdict != Verdict::None)
            log::info("player down: {} from {} -- {}{}", name, RefName(caster), what, said);
        if (verdict == Verdict::Pours && pours)
        {
            std::scoped_lock guard{g_lock};
            const auto found = std::ranges::find_if(g_pouring, [&](const Pouring &p) {
                return p.casterId == casterActor->GetFormID() && p.effect == effect;
            });
            if (found == g_pouring.end())
                g_pouring.push_back({casterActor->GetFormID(), effect, name, 0.0f, SteadySeconds()});
        }
        if (verdict == Verdict::Stands || verdict == Verdict::Unread)
        {
            const double now = SteadySeconds();
            std::scoped_lock guard{g_lock};
            if (verdict == Verdict::Stands)
                Pend(g_heal, g_healAt, casterActor->GetFormID(), name);
            else if (g_hitBy == casterActor->GetFormID() && now - g_hitAt <= kHitPairSeconds &&
                     SpellCarries(g_hitSource, event->magicEffect))
            {
                log::info("player down: {} came with a hit of theirs -- stands them up", name);
                Pend(g_heal, g_healAt, casterActor->GetFormID(), name);
            }
            else
            {
                if (g_hitBy == casterActor->GetFormID() && now - g_hitAt <= kHitPairSeconds)
                    log::info("player down: a hit of the healer's with source {:08X}, not a spell carrying {} -- not "
                              "paired",
                              g_hitSource, name);
                Pend(g_unread, g_unreadAt, casterActor->GetFormID(), name);
                if (g_unread && g_unread->effect == name)
                    g_unreadEffect = event->magicEffect;
            }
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
        log::info("own fall: a follower's healing spell of {:.0f}% of the player's health or more stands the downed "
                  "player up (not an ability, perk or aura)",
                  kHealShare * 100.0f);
    }
    else
        log::warn("own fall: the game's events cannot be listened for -- a healing spell will not stand the player up");
}

// Each look: what the concentration heals on the player have poured since
// the last, a second at most between two looks; one that has given a tenth
// of their health stands them up, one no longer on them is let go.
void AddUpPouring(double now)
{
    if (g_pouring.empty())
        return;
    auto *player = RE::PlayerCharacter::GetSingleton();
    auto *owner = player ? player->AsActorValueOwner() : nullptr;
    const float needed = kHealShare * (owner ? owner->GetPermanentActorValue(RE::ActorValue::kHealth) : 0.0f);
    std::erase_if(g_pouring, [&](Pouring &p) {
        auto *caster = RE::TESForm::LookupByID<RE::Actor>(p.casterId);
        RE::ActiveEffect *laid = caster && player ? Laid(player, p.effect, caster) : nullptr;
        if (!laid)
        {
            log::info("player down: {} from {} let go at {:.0f} of the {:.0f} it takes", p.name,
                      caster ? NameAndId(caster) : fmt::format("{:08X}", p.casterId), p.given, needed);
            return true;
        }
        p.given += laid->magnitude * static_cast<float>(std::clamp(now - p.lastAt, 0.0, 1.0));
        p.lastAt = now;
        if (p.given + 0.5f < needed)
            return false;
        log::info("player down: {} from {} has given {:.0f} of the {:.0f} it takes -- stands them up", p.name,
                  NameAndId(caster), p.given, needed);
        Pend(g_heal, g_healAt, p.casterId, p.name);
        return true;
    });
}

std::optional<HealOnPlayer> TakeHealOnPlayer()
{
    std::scoped_lock guard{g_lock};
    AddUpPouring(SteadySeconds());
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
    g_unread.reset();
    g_unreadEffect = 0;
    g_hitBy = 0;
    g_hitSource = 0;
    g_pouring.clear();
}

} // namespace fhu::game

#include "game/Watch.h"

#include "game/CombatArea.h"
#include "game/Log.h"
#include "game/HelpUp.h"
#include "game/Party.h"
#include "game/PlayTime.h"

#include <algorithm>
#include <cmath>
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

// --- The combat AI (stability-6) ---

// Within this of someone counts as near them, for the enemy counts.
constexpr float kNearEnemy = 600.0f;
// How often every follower in a fight is looked at for a flee turning on or off.
constexpr double kFallLookEvery = 0.1;
constexpr double kFleeLookEvery = 0.25;

float Share(RE::Actor *actor, RE::ActorValue av)
{
    auto *owner = actor ? actor->AsActorValueOwner() : nullptr;
    if (!owner)
        return 0.0f;
    const float current = owner->GetActorValue(av);
    const float max = current - actor->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kDamage, av);
    return max > 0.0f ? current / max * 100.0f : 0.0f;
}

const char *FileOf(const RE::TESForm *form)
{
    const RE::TESFile *file = form ? form->GetFile(0) : nullptr;
    return file ? file->GetFilename().data() : "-";
}

bool Fleeing(RE::Actor *actor)
{
    const auto *combat = actor ? actor->GetActorRuntimeData().combatController : nullptr;
    return combat && combat->state && combat->state->isFleeing;
}

struct Enemies
{
    int onActor{0};
    int nearActor{0};
    int nearFallen{0};
};

// Those in a fight with the party (their target is the player or one of the
// party): how many have `actor` as their target, how many are near them, and
// near the fallen.
Enemies CountEnemies(RE::Actor *actor, RE::Actor *fallen)
{
    Enemies seen;
    const auto *lists = RE::ProcessLists::GetSingleton();
    if (!lists || !actor)
        return seen;
    for (const RE::ActorHandle &handle : lists->highActorHandles)
    {
        const auto other = handle.get();
        RE::Actor *one = other.get();
        if (!one || one == actor || one->IsPlayerRef() || one->IsDead() || InParty(one) || !one->IsInCombat())
            continue;
        const auto target = one->GetActorRuntimeData().currentCombatTarget.get();
        if (!target || !(target->IsPlayerRef() || InParty(target.get())))
            continue;
        if (target.get() == actor)
            ++seen.onActor;
        if (one->GetPosition().GetDistance(actor->GetPosition()) <= kNearEnemy)
            ++seen.nearActor;
        if (fallen && one->GetPosition().GetDistance(fallen->GetPosition()) <= kNearEnemy)
            ++seen.nearFallen;
    }
    return seen;
}

// The style the combat AI uses now, and whether it is the record's own or a
// copy (Follower Tactics gives a follower a copy carrying the record's id).
std::string StyleOf(RE::Actor *actor, const RE::CombatController *combat)
{
    const RE::TESCombatStyle *style = combat ? combat->combatStyle : nullptr;
    if (!style)
        return "style none";
    const auto *base = actor->GetActorBase();
    const RE::TESCombatStyle *own = base ? base->combatStyle : nullptr;
    // A copy first: Follower Tactics puts its copy on the record too.
    const char *whose = style != RE::TESForm::LookupByID<RE::TESCombatStyle>(style->GetFormID()) ? "a copy"
                        : style == own                                                           ? "the record's"
                                                                                                 : "another record";
    const auto &g = style->generalData;
    const auto &c = style->closeRangeData;
    return fmt::format("style {:08X} ({}) offensive {:.2f} defensive {:.2f} avoid threat {:.2f} circle {:.2f} "
                       "fallback {:.2f} flank {:.2f} melee {:.2f} magic {:.2f} ranged {:.2f}",
                       style->GetFormID(), whose, g.offensiveMult, g.defensiveMult, g.avoidThreatChance, c.circleMult,
                       c.fallbackMult, c.flankDistanceMult, g.meleeScoreMult, g.magicScoreMult, g.rangedScoreMult);
}

// Effects on them that make one flee, calm down or rage, and any that change
// their Confidence or Aggression: a fear potion or spell, for one.
std::string MindEffects(RE::Actor *actor)
{
    auto *target = actor ? actor->AsMagicTarget() : nullptr;
    auto *list = target ? target->GetActiveEffectList() : nullptr;
    if (!list)
        return "unread";
    std::string said;
    using A = RE::EffectSetting::Archetype;
    for (RE::ActiveEffect *active : *list)
    {
        const RE::EffectSetting *effect = active ? active->GetBaseObject() : nullptr;
        if (!effect)
            continue;
        const A kind = effect->GetArchetype();
        const bool mind = kind == A::kDemoralize || kind == A::kCalm || kind == A::kFrenzy || kind == A::kTurnUndead ||
                          kind == A::kParalysis;
        const bool value = effect->data.primaryAV == RE::ActorValue::kConfidence ||
                           effect->data.primaryAV == RE::ActorValue::kAggression ||
                           effect->data.secondaryAV == RE::ActorValue::kConfidence;
        if (!mind && !value)
            continue;
        const auto caster = active->caster.get();
        const char *name = effect->GetFullName();
        said += fmt::format("{}{} ({:08X} {}, archetype {}, from {}, magnitude {:.0f}, {:.1f} s left{})",
                            said.empty() ? "" : ", ", name && name[0] ? name : "unnamed", effect->GetFormID(),
                            FileOf(effect), static_cast<int>(kind), caster ? NameAndId(caster.get()) : "nobody",
                            active->magnitude, active->duration > 0.0f ? active->duration - active->elapsedSeconds : -1.0f,
                            active->flags.any(RE::ActiveEffect::Flag::kInactive) ? ", inactive" : "");
    }
    return said.empty() ? "none" : said;
}

// Where they are against the fallen (stability-9: under the order, followers
// aimed at the player first ran away from them, and the player, held down
// with the camera locked, cannot see why): both positions, the height
// difference, both cells, and how far their facing is turned from the way
// to the fallen (0 straight at them, 180 straight away).
std::string WhereLine(RE::Actor *actor, RE::Actor *fallen)
{
    const RE::NiPoint3 at = actor->GetPosition();
    const auto *cell = actor->GetParentCell();
    std::string said = fmt::format("at {:.0f} {:.0f} {:.0f} in {:08X}", at.x, at.y, at.z, cell ? cell->GetFormID() : 0u);
    if (!fallen)
        return said;
    const RE::NiPoint3 to = fallen->GetPosition();
    const auto *fallenCell = fallen->GetParentCell();
    const float dx = to.x - at.x;
    const float dy = to.y - at.y;
    // Skyrim's heading: 0 is north (+y), clockwise; the way to the fallen in
    // the same terms, and the difference folded into 0..180.
    constexpr float kPi = 3.14159265f;
    const float way = std::atan2(dx, dy);
    float off = std::fabs(actor->GetAngleZ() - way) * 180.0f / kPi;
    off = std::fmod(off, 360.0f);
    if (off > 180.0f)
        off = 360.0f - off;
    return fmt::format("{}; the fallen at {:.0f} {:.0f} {:.0f} in {:08X}, height difference {:.0f}, flat {:.0f}; facing "
                       "{:.0f} deg off the way to them",
                       said, to.x, to.y, to.z, fallenCell ? fallenCell->GetFormID() : 0u, to.z - at.z,
                       std::sqrt(dx * dx + dy * dy), off);
}

// --- Who stands in their way (stability-14) ---

// Ahead: within this and this many degrees either side of the way to the
// fallen. Around: within this, any side.
constexpr float kWayAhead = 150.0f;
constexpr float kWayHalfAngle = 35.0f;
constexpr float kWayAround = 90.0f;

bool FightsParty(RE::Actor *one)
{
    if (!one->IsInCombat())
        return false;
    const auto target = one->GetActorRuntimeData().currentCombatTarget.get();
    return target && (target->IsPlayerRef() || InParty(target.get()));
}

std::string Who(RE::Actor *one, float distance)
{
    return fmt::format("{} {:.0f} away ({})", NameAndId(one), distance,
                       InParty(one) || one->IsPlayerRef() ? "ours" : FightsParty(one) ? "a foe" : "not fighting us");
}

// The nearest one standing ahead of `actor` on the way to the fallen, and
// the nearest one close by on any side: what a helper who runs on the spot
// has run into, if it is anyone (stability-11's fall 8: Lydia ran facing the
// player, 8 s on the spot, and the log could not tell bodies from a rock).
std::string InTheWay(RE::Actor *actor, RE::Actor *fallen)
{
    const auto *lists = RE::ProcessLists::GetSingleton();
    if (!lists || !actor || !fallen)
        return "in the way: -";
    const RE::NiPoint3 at = actor->GetPosition();
    const RE::NiPoint3 to = fallen->GetPosition();
    const float wayLength = std::sqrt((to.x - at.x) * (to.x - at.x) + (to.y - at.y) * (to.y - at.y));
    RE::Actor *ahead = nullptr;
    float aheadAt = 0.0f;
    RE::Actor *around = nullptr;
    float aroundAt = 0.0f;
    auto look = [&](RE::Actor *one) {
        if (!one || one == actor || one == fallen || one->IsDead() || !one->Is3DLoaded())
            return;
        const RE::NiPoint3 there = one->GetPosition();
        const float dx = there.x - at.x;
        const float dy = there.y - at.y;
        const float flat = std::sqrt(dx * dx + dy * dy);
        if (std::fabs(there.z - at.z) > 150.0f)
            return;
        if (flat <= kWayAround && (!around || flat < aroundAt))
        {
            around = one;
            aroundAt = flat;
        }
        if (flat > kWayAhead || wayLength <= 1.0f || flat <= 1.0f)
            return;
        const float cosine = (dx * (to.x - at.x) + dy * (to.y - at.y)) / (flat * wayLength);
        if (cosine >= std::cos(kWayHalfAngle * 3.14159265f / 180.0f) && (!ahead || flat < aheadAt))
        {
            ahead = one;
            aheadAt = flat;
        }
    };
    for (const RE::ActorHandle &handle : lists->highActorHandles)
    {
        const auto other = handle.get();
        look(other.get());
    }
    look(RE::PlayerCharacter::GetSingleton());
    return fmt::format("in the way: {}; close by: {}", ahead ? Who(ahead, aheadAt) : std::string{"nobody"},
                       around ? Who(around, aroundAt) : std::string{"nobody"});
}

// Staggered, weapon out, shield in hand (stability-14): a helper pinned by
// blows is not one blocked by bodies, and Shield Run needs the shield out.
std::string Hands(RE::Actor *actor)
{
    bool staggering = false;
    const bool staggerKnown = actor->GetGraphVariableBool("IsStaggering", staggering);
    const auto *state = actor->AsActorState();
    const RE::TESForm *left = actor->GetEquippedObject(true);
    const auto *armor = left ? left->As<RE::TESObjectARMO>() : nullptr;
    return fmt::format("staggering {} (flag {}), weapon drawn {}, shield {}",
                       staggerKnown ? (staggering ? "1" : "0") : "-", state && state->actorState2.staggered ? 1 : 0,
                       state && state->IsWeaponDrawn(), armor && armor->IsShield() ? "in hand" : "none");
}

// One line of everything the combat AI shows of them.
std::string AiLine(RE::Actor *actor, RE::Actor *fallen, const Enemies &enemies)
{
    const auto *combat = actor->GetActorRuntimeData().combatController;
    const auto *state = combat ? combat->state : nullptr;
    const auto *group = combat ? combat->combatGroup : nullptr;
    auto *values = actor->AsActorValueOwner();
    const auto target = actor->GetActorRuntimeData().currentCombatTarget.get();
    const RE::TESPackage *package = actor->GetCurrentPackage();
    // What the running package is aimed at, as the engine resolved it, and
    // the step of its procedure (stability-8: under the order, both
    // followers ran away from the player to one point).
    std::string aimed = "none";
    int step = -1;
    if (auto *process = actor->GetActorRuntimeData().currentProcess)
    {
        step = process->currentPackage.currentProcedureIndex;
        if (const auto at = process->currentPackage.target.get())
            aimed = at->IsPlayerRef() ? std::string{"the player"} : fmt::format("{:08X}", at->GetFormID());
    }
    const auto *motion = actor->AsActorState();
    return fmt::format(
        "fleeing {}, confidence {:.0f} (own {:.0f}), aggression {:.0f}, flee data: confidence modifier {:.2f} threat "
        "{:.2f} (names unverified); health {:.0f}%, stamina {:.0f}%, magicka {:.0f}%; in combat {}, target {}; "
        "enemies on them {}, near them {}, near the fallen {}; group fleeing {} fighting {}; blocking {}, attacking {} (attack "
        "state {}); moving {}, running {}, sprinting {}, knock state {}; package {:08X} ({}) aimed at {}, step {}; "
        "{}; effects: {}; {}; {}; {}; {}",
        state ? (state->isFleeing ? "true" : "false") : "unknown",
        values ? values->GetActorValue(RE::ActorValue::kConfidence) : -1.0f,
        values ? values->GetPermanentActorValue(RE::ActorValue::kConfidence) : -1.0f,
        values ? values->GetActorValue(RE::ActorValue::kAggression) : -1.0f, state ? state->confidenceModifier : 0.0f,
        state ? state->threatValue : 0.0f, Share(actor, RE::ActorValue::kHealth), Share(actor, RE::ActorValue::kStamina),
        Share(actor, RE::ActorValue::kMagicka), actor->IsInCombat(), target ? NameAndId(target.get()) : "none",
        enemies.onActor, enemies.nearActor, fallen ? std::to_string(enemies.nearFallen) : std::string{"-"},
        group ? static_cast<int>(group->fleeCount) : -1, group ? static_cast<int>(group->fightCount) : -1,
        actor->IsBlocking(), actor->IsAttacking(),
        actor->AsActorState() ? static_cast<int>(actor->AsActorState()->GetAttackState()) : -1,
        actor->IsMoving(), motion && motion->IsRunning(), motion && motion->IsSprinting(),
        motion ? static_cast<int>(motion->GetKnockState()) : -1, package ? package->GetFormID() : 0u, FileOf(package), aimed, step, StyleOf(actor, combat), MindEffects(actor), WhereLine(actor, fallen),
        Hands(actor), fallen ? InTheWay(actor, fallen) : std::string{"in the way: -"}, AreaSummary(actor));
}

// Every follower in a fight: a flee turning on or off is said with the
// whole line, and each one's time in the fight and fleeing is summed when
// they leave it. Help up or not: what a style does in any fight.
struct FightSeen
{
    std::uint32_t id{0};
    bool fleeing{false};
    double inFight{0.0};
    double fled{0.0};
    int flees{0};
};
std::vector<FightSeen> g_fights;
double g_nextFleeLook{0.0};
double g_lastFleeLook{0.0};

void LookAtFights(double now)
{
    if (now < g_nextFleeLook)
        return;
    const double step = g_lastFleeLook > 0.0 ? (std::min)(now - g_lastFleeLook, 1.0) : 0.0;
    g_lastFleeLook = now;
    g_nextFleeLook = now + kFleeLookEvery;
    for (RE::Actor *follower : PartyNearby())
    {
        const std::uint32_t id = follower->GetFormID();
        auto seen = std::ranges::find(g_fights, id, &FightSeen::id);
        if (!follower->IsInCombat())
        {
            if (seen != g_fights.end())
            {
                log::info("ai: {} out of the fight -- {:.1f} s in it, fled {:.1f} s ({:.0f}%), began fleeing {} time(s)",
                          NameAndId(follower), seen->inFight, seen->fled,
                          seen->inFight > 0.0 ? seen->fled / seen->inFight * 100.0 : 0.0, seen->flees);
                g_fights.erase(seen);
            }
            continue;
        }
        if (seen == g_fights.end())
        {
            seen = g_fights.insert(g_fights.end(), {id});
            const auto *combat = follower->GetActorRuntimeData().combatController;
            log::info("ai: {} in a fight -- {}", NameAndId(follower), StyleOf(follower, combat));
        }
        const bool fleeing = Fleeing(follower);
        seen->inFight += step;
        if (seen->fleeing)
            seen->fled += step;
        if (fleeing != seen->fleeing)
        {
            if (fleeing)
                ++seen->flees;
            log::info("ai: {} {} fleeing -- {}", NameAndId(follower), fleeing ? "BEGAN" : "stopped",
                      AiLine(follower, nullptr, CountEnemies(follower, nullptr)));
            seen->fleeing = fleeing;
        }
    }
}

// The player's falls, counted over the session.
struct FallTally
{
    int falls{0};
    int byHelper{0};
    int byHeal{0};
    int byWin{0};
    int died{0};
    int diedWaiting{0};
    int other{0};
    int lost{0};
    // The fall now, if any.
    bool open{false};
    double since{0.0};
    int sent{0};
    double reached{-1.0};
    std::string upBy;
    std::string killedBy;
};
FallTally g_tally;

void CloseFall(const std::string &outcome, int &counter, double now)
{
    ++counter;
    log::info("tally: player fall {} -- {}{}; helpers set out {}, first by them {}; so far {} fall(s): a helper {}, "
              "a heal {}, a fight won {}, died {} (of them nobody in time {}), other {}, cut by a load {}; "
              "help came in time {} of {}",
              g_tally.falls, outcome, now >= 0.0 ? fmt::format(" after {:.1f} s down", now - g_tally.since) : "",
              g_tally.sent,
              g_tally.reached >= 0.0 ? fmt::format("after {:.1f} s", g_tally.reached - g_tally.since) : "never",
              g_tally.falls, g_tally.byHelper, g_tally.byHeal, g_tally.byWin, g_tally.died, g_tally.diedWaiting,
              g_tally.other, g_tally.lost, g_tally.byHelper, g_tally.byHelper + g_tally.diedWaiting);
    g_tally.open = false;
}

// `now` below zero: not known (a load closes it).
void CloseDeath(double now)
{
    const bool waiting = g_tally.killedBy.starts_with("nobody stood by them");
    if (waiting)
        ++g_tally.diedWaiting;
    CloseFall("DIED (" + (g_tally.killedBy.empty() ? std::string{"not by the own fall"} : g_tally.killedBy) + ")",
              g_tally.died, now);
}

} // namespace

void TrackAi(AiTrack &track, RE::Actor *helper, RE::Actor *fallen, float distance, bool walking)
{
    if (!helper || helper->IsPlayerRef())
        return;
    const Enemies enemies = CountEnemies(helper, fallen);
    const bool fleeing = Fleeing(helper);
    ++track.ticks;
    if (fleeing)
        ++track.fleeTicks;
    if (walking)
        ++track.walkTicks;
    track.minDistance = track.minDistance < 0.0f ? distance : (std::min)(track.minDistance, distance);
    track.maxDistance = (std::max)(track.maxDistance, distance);
    track.mostOnHelper = (std::max)(track.mostOnHelper, enemies.onActor);
    log::info("ai: {} -> {} {} {:.0f} away{} -- {}", NameAndId(helper), NameAndId(fallen),
              walking ? "on the way," : "by them,", distance,
              fleeing != track.lastFleeing ? (fleeing ? " [FLEE ON]" : " [flee off]") : "",
              AiLine(helper, fallen, enemies));
    track.lastFleeing = fleeing;
}

std::string AiSummary(const AiTrack &track)
{
    if (track.ticks == 0)
        return {};
    return fmt::format("; ai over {} tick(s): fleeing {}, on the way {}, distance {:.0f} to {:.0f}, most enemies on "
                       "the helper {}",
                       track.ticks, track.fleeTicks, track.walkTicks, track.minDistance, track.maxDistance,
                       track.mostOnHelper);
}

void NotePlayerFall(bool down, bool dead, double now)
{
    if (down && !g_tally.open)
    {
        ++g_tally.falls;
        g_tally.sent = 0;
        g_tally.reached = -1.0;
        g_tally.upBy.clear();
        g_tally.killedBy.clear();
        g_tally.open = true;
        g_tally.since = now;
        log::info("tally: player fall {} begins", g_tally.falls);
        return;
    }
    if (!g_tally.open || down)
        return;
    // Let die by a rule of ours: a death, even when this look comes before
    // the engine says so.
    if (dead || !g_tally.killedBy.empty())
        CloseDeath(now);
    else if (g_tally.upBy.starts_with("a helper"))
        CloseFall("up by " + g_tally.upBy, g_tally.byHelper, now);
    else if (g_tally.upBy.starts_with("a heal"))
        CloseFall("up by " + g_tally.upBy, g_tally.byHeal, now);
    else if (g_tally.upBy.starts_with("the fight won"))
        CloseFall("up by " + g_tally.upBy, g_tally.byWin, now);
    else
        CloseFall("up some other way (a defeat mod, the engine, the console)", g_tally.other, now);
}

void NotePlayerUpBy(const std::string &how)
{
    if (g_tally.open && g_tally.upBy.empty())
        g_tally.upBy = how;
}

void NotePlayerKilledBy(const std::string &why)
{
    if (g_tally.open && g_tally.killedBy.empty())
        g_tally.killedBy = why;
}

void NoteHelperSent()
{
    if (g_tally.open)
        ++g_tally.sent;
}

void NoteHelperReached(double now)
{
    if (g_tally.open && g_tally.reached < 0.0)
        g_tally.reached = now;
}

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
    LookAtFights(now);
    // The tally's falls, looked at here as well as at the end of each look:
    // a fall a heal ends within one look was never counted (2026-12-15).
    static double fallLookedAt = 0.0;
    if (now - fallLookedAt >= kFallLookEvery)
    {
        fallLookedAt = now;
        if (auto *player = RE::PlayerCharacter::GetSingleton())
            NotePlayerFall(PlayerCountsAsDown(), player->IsDead(), ReadPlayTime().seconds);
    }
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
    g_fights.clear();
    g_nextFleeLook = g_lastFleeLook = 0.0;
    if (g_tally.open && !g_tally.killedBy.empty())
        CloseDeath(-1.0);
    else if (g_tally.open)
    {
        ++g_tally.lost;
        g_tally.open = false;
        log::info("tally: player fall {} cut by a load (a death's reload, or a save loaded while down)",
                  g_tally.falls);
    }
}

} // namespace fhu::game

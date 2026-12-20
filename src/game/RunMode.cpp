#include "game/RunMode.h"

#include "game/Addresses.h"
#include "game/CombatArea.h"
#include "game/Log.h"
#include "game/Party.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace fhu::game
{
namespace
{

// What each helper's run was decided to be, the last time one began.
struct Chosen
{
    std::uint32_t helperId{0};
    RunMode mode{RunMode::RunnerStyle};
};
std::vector<Chosen> g_chosen;

RunMode ModeOf(std::uint32_t helperId)
{
    const auto found = std::ranges::find(g_chosen, helperId, &Chosen::helperId);
    if (found != g_chosen.end())
        return found->mode;
    return ReadHere() ? RunMode::RunnerStyle : RunMode::StopCombat;
}

bool FightWithMeLoaded()
{
    static const bool loaded = REX::W32::GetModuleHandleW(L"FightWithMe.dll") != nullptr;
    return loaded;
}

RE::CombatController *ControllerOf(const RE::Actor *actor)
{
    return actor ? const_cast<RE::Actor *>(actor)->GetActorRuntimeData().combatController : nullptr;
}

RE::AIProcess *ProcessOf(const RE::Actor *actor)
{
    return actor ? const_cast<RE::Actor *>(actor)->GetActorRuntimeData().currentProcess : nullptr;
}

// The behaviour tree's thread is the first thing in the behaviour controller
// (47364 stops it there and leaves null).
bool TreeRuns(const RE::CombatController &controller)
{
    const auto *behaviour = reinterpret_cast<void *const *>(controller.behaviorController);
    return behaviour && *behaviour;
}

RE::TESCombatStyle *StyleInUse(RE::Actor *actor)
{
    using Get = RE::TESCombatStyle *(RE::Actor *);
    static REL::Relocation<Get *> get{addr::kGetCombatStyle};
    return get(actor);
}

// Sets the list's ExtraCombatStyle, or with null takes it off; under the
// list's own lock. Not the actor's setter: that one marks them changed for
// the save.
void PutExtraStyle(RE::Actor *actor, RE::TESCombatStyle *style)
{
    using Set = void(RE::ExtraDataList *, RE::TESCombatStyle *);
    static REL::Relocation<Set *> set{addr::kSetExtraCombatStyle};
    set(&actor->extraList, style);
}

// A style in memory of ours, no form: the engine reads it as it reads the
// record's. Kept for the session at one address, since the engine may hold
// the pointer a moment after it was taken off.
struct Runner
{
    std::uint32_t helperId{0};
    RE::ActorHandle helper;
    bool on{false};
    RE::TESCombatStyle *extraBefore{nullptr}; // somebody else's, put back
    std::unique_ptr<std::byte[]> memory{std::make_unique<std::byte[]>(sizeof(RE::TESCombatStyle))};

    [[nodiscard]] RE::TESCombatStyle *Style() const
    {
        return reinterpret_cast<RE::TESCombatStyle *>(memory.get());
    }
};
std::vector<Runner> g_runners;

// How much they use each kind of weapon stays: nothing is to be drawn or put
// away for a few seconds' run. So do the flanking and dual-wield flags.
void MakeRunner(RE::TESCombatStyle &style)
{
    auto &general = style.generalData;
    general.offensiveMult = 0.0f;
    general.defensiveMult = 0.0f;
    general.avoidThreatChance = 0.0f;
    auto &melee = style.meleeData;
    melee.attackIncapacitatedMult = 0.0f;
    melee.powerAttackIncapacitatedMult = 0.0f;
    melee.powerAttackBlockingMult = 0.0f;
    melee.bashMult = 0.0f;
    melee.bashRecoilMult = 0.0f;
    melee.bashAttackMult = 0.0f;
    melee.bashPowerAttackMult = 0.0f;
    melee.specialAttackMult = 0.0f;
    style.closeRangeData.circleMult = 0.0f;
    style.closeRangeData.fallbackMult = 0.0f;
    style.longRangeData.strafeMult = 0.0f;
}

void Release(Runner &runner)
{
    if (!runner.on)
        return;
    runner.on = false;
    const auto helper = runner.helper.get();
    if (!helper)
        return;
    PutExtraStyle(helper.get(), runner.extraBefore);
    // What the engine itself would put there now: the package's, or the
    // record's, which may be Follower Tactics' tuned one.
    if (auto *controller = ControllerOf(helper.get()); controller && controller->combatStyle == runner.Style())
        controller->combatStyle = StyleInUse(helper.get());
    log::info("style: {} fights by their own again ({})", NameAndId(helper.get()),
              StyleInUse(helper.get()) == runner.Style() ? "NOT: ours is still answered" : "checked");
}

// Who runs with nothing to hold them up: asked from the threads the actors'
// animations are told on, so ids alone, no lock.
std::array<std::atomic<std::uint32_t>, 8> g_clear{};

bool RunsClear(std::uint32_t id)
{
    return id != 0 && std::ranges::any_of(g_clear, [id](const auto &slot) {
               return slot.load(std::memory_order_relaxed) == id;
           });
}

// Dropped while they run. The engine's own for a stagger, a recoil, the
// shield and a bash; then TK Dodge RE's, which Ultimate NPC Dodging sends.
bool HoldsUp(const char *event)
{
    static constexpr std::array names{"staggerStart",   "recoilStart",    "recoilLargeStart", "blockStart",
                                      "bashStart",      "TKDodgeForward", "TKDodgeBack",      "TKDodgeLeft",
                                      "TKDodgeRight"};
    return event && std::ranges::any_of(names, [event](const char *name) { return _stricmp(name, event) == 0; });
}

// What their animations were told on the way, for the log.
struct Told
{
    std::uint32_t id{0};
    std::string event;
    bool dropped{false};
    int times{0};
};
std::mutex g_toldLock;
std::vector<Told> g_told;

void NoteTold(std::uint32_t id, const char *event, bool dropped)
{
    const std::lock_guard guard{g_toldLock};
    const auto found = std::ranges::find_if(g_told, [&](const Told &t) { return t.id == id && t.event == event; });
    if (found != g_told.end())
        ++found->times;
    else if (g_told.size() < 200)
        g_told.push_back({id, event, dropped, 1});
}

std::string TakeTold(std::uint32_t id)
{
    const std::lock_guard guard{g_toldLock};
    std::string dropped, let;
    for (const Told &t : g_told)
        if (t.id == id)
            (t.dropped ? dropped : let) += fmt::format(" {} x{}", t.event, t.times);
    std::erase_if(g_told, [id](const Told &t) { return t.id == id; });
    return fmt::format("dropped:{}; let through:{}", dropped.empty() ? " none" : dropped, let.empty() ? " none" : let);
}

struct AnimationEvent
{
    static bool Thunk(RE::IAnimationGraphManagerHolder *holder, const RE::BSFixedString &event)
    {
        const auto *actor = static_cast<const RE::TESObjectREFR *>(holder);
        if (const std::uint32_t id = actor ? actor->GetFormID() : 0; RunsClear(id))
        {
            const bool drop = HoldsUp(event.c_str());
            NoteTold(id, event.c_str(), drop);
            if (drop)
                return false;
        }
        return original(holder, event);
    }
    static inline REL::Relocation<decltype(Thunk)> original;
};

struct Frames
{
    std::array<int, 16> attackStates{}; // frames in each attack state but none
    int all{0}, staggered{0}, knocked{0}, attacking{0}, blocking{0}, dodging{0}, inCombat{0}, treeRuns{0};
    int mutedAgain{0}, notTold{0};

    void Add(const Frames &f)
    {
        all += f.all;
        staggered += f.staggered;
        knocked += f.knocked;
        attacking += f.attacking;
        blocking += f.blocking;
        dodging += f.dodging;
        inCombat += f.inCombat;
        treeRuns += f.treeRuns;
        mutedAgain += f.mutedAgain;
        notTold += f.notTold;
        for (std::size_t i = 0; i < attackStates.size(); ++i)
            attackStates[i] += f.attackStates[i];
    }

    [[nodiscard]] std::string Say() const
    {
        const auto share = [this](int n) { return all != 0 ? 100 * n / all : 0; };
        std::string states;
        for (std::size_t i = 0; i < attackStates.size(); ++i)
            if (attackStates[i] != 0)
                states += fmt::format(" {}:{}", i, attackStates[i]);
        return fmt::format("{} frames: staggered {}%, knocked {}%, attacking {}%, blocking {}%, dodging {}%, in combat "
                           "{}%, combat AI running {}%; muted again {} time(s), not told to ignore combat {}; "
                           "attack states{}",
                           all, share(staggered), share(knocked), share(attacking), share(blocking), share(dodging),
                           share(inCombat), share(treeRuns), mutedAgain, notTold,
                           states.empty() ? " none" : states);
    }
};

struct Run
{
    std::uint32_t helperId{0};
    Frames look;  // since the last look
    Frames total; // of the looks said
    double startedAt{-1.0};
    float from{0.0f};
    float last{0.0f};
    bool wasAttacking{false}; // at the last look
    int looks{0}, closer{0}, still{0}, away{0};
};
std::vector<Run> g_runs;

Run &RunOf(std::uint32_t id)
{
    const auto found = std::ranges::find(g_runs, id, &Run::helperId);
    if (found != g_runs.end())
        return *found;
    g_runs.emplace_back().helperId = id;
    return g_runs.back();
}

bool Graph(RE::Actor *actor, const char *name)
{
    bool value = false;
    return actor->GetGraphVariableBool(name, value) && value;
}

// Nearer or farther by less than this in a look is standing still.
constexpr float kStillWithin = 20.0f;

} // namespace

bool ReadHere()
{
    static const bool here = !REL::Module::IsVR() && REL::Module::get().version() == REL::Version{1, 6, 1170, 0};
    return here;
}

RunMode ChooseRunMode(RE::Actor *helper)
{
    if (!helper || !ReadHere())
        return RunMode::StopCombat;
    RunMode mode = RunMode::RunnerStyle;
    std::string why = "nobody else's style on them";
    // Ours from a run still on is no one else's.
    const bool ours = RunnerStyleOn(helper);
    const auto *controller = ControllerOf(helper);
    const auto *held = controller && !ours ? controller->combatStyle : nullptr;
    const auto *own = held ? StyleInUse(helper) : nullptr;
    if (FightWithMeLoaded())
    {
        mode = RunMode::IgnoreCombat;
        why = "Fight With Me is loaded";
    }
    else if (held && held != own)
    {
        mode = RunMode::IgnoreCombat;
        why = fmt::format("their combat holds the style {:08X}, the engine would give them {:08X}", held->GetFormID(),
                          own ? own->GetFormID() : 0u);
    }
    const std::uint32_t id = helper->GetFormID();
    auto chosen = std::ranges::find(g_chosen, id, &Chosen::helperId);
    const bool first = chosen == g_chosen.end();
    if (first)
        chosen = g_chosen.insert(g_chosen.end(), {id, mode});
    if (first || chosen->mode != mode)
        log::info("run: {} runs on mode {} from now on: {}", NameAndId(helper), ToString(mode), why);
    chosen->mode = mode;
    return mode;
}

RunMode RunModeOf(const RE::Actor *helper)
{
    return ModeOf(helper ? helper->GetFormID() : 0);
}

std::string_view ToString(RunMode mode)
{
    switch (mode)
    {
    case RunMode::StopCombat:
        return "1 (as 0.4.0)";
    case RunMode::IgnoreCombat:
        return "2 (order, IgnoreCombat)";
    case RunMode::RunnerStyle:
        return "3 (combat area, runner style)";
    }
    return "?";
}

Muted KeepMuted(RE::Actor *helper)
{
    auto *controller = ControllerOf(helper);
    const auto *process = ProcessOf(helper);
    if (!controller || !process || !ReadHere())
        return Muted::NoController;
    if (!process->ignoringCombat)
        return Muted::NotTold;
    if (controller->ignoringCombat && !TreeRuns(*controller))
        return Muted::Already;
    using Call = void(RE::CombatController *);
    static REL::Relocation<Call *> mute{addr::kMuteCombatAI};
    mute(controller);
    return Muted::Again;
}

bool UnmuteIfLeft(RE::Actor *helper)
{
    auto *controller = ControllerOf(helper);
    const auto *process = ProcessOf(helper);
    if (!controller || !process || !ReadHere() || process->ignoringCombat || !controller->ignoringCombat)
        return false;
    using Call = void(RE::CombatController *);
    static REL::Relocation<Call *> unmute{addr::kUnmuteCombatAI};
    unmute(controller);
    return true;
}

bool KeepRunnerStyle(RE::Actor *helper)
{
    auto *controller = ControllerOf(helper);
    if (!controller || !ReadHere())
        return false;
    auto runner = std::ranges::find(g_runners, helper->GetFormID(), &Runner::helperId);
    if (runner == g_runners.end())
    {
        g_runners.emplace_back().helperId = helper->GetFormID();
        runner = std::prev(g_runners.end());
    }
    if (!runner->on)
    {
        const auto *own = StyleInUse(helper);
        if (!own || own == runner->Style())
            return false;
        std::memcpy(runner->memory.get(), static_cast<const void *>(own), sizeof(RE::TESCombatStyle));
        MakeRunner(*runner->Style());
        runner->helper = helper->GetHandle();
        const auto *extra = helper->extraList.GetByType<RE::ExtraCombatStyle>();
        runner->extraBefore = extra ? extra->combatStyle : nullptr;
        PutExtraStyle(helper, runner->Style());
        runner->on = true;
        log::info("style: {} runs by the runner style now (own {:08X}: offensive {:.2f}, defensive {:.2f}, avoid "
                  "{:.2f}, circle {:.2f}, fallback {:.2f}); the engine answers {}",
                  NameAndId(helper), own->GetFormID(), own->generalData.offensiveMult, own->generalData.defensiveMult,
                  own->generalData.avoidThreatChance, own->closeRangeData.circleMult, own->closeRangeData.fallbackMult,
                  StyleInUse(helper) == runner->Style() ? "ours" : "ANOTHER");
    }
    // The controller's own pointer, which a few of the numbers are read
    // through; without the engine's setter, which has what they carry sorted
    // anew.
    controller->combatStyle = runner->Style();
    return true;
}

void ReleaseRunnerStyle(RE::Actor *helper)
{
    if (!helper)
        return;
    const auto runner = std::ranges::find(g_runners, helper->GetFormID(), &Runner::helperId);
    if (runner != g_runners.end())
        Release(*runner);
}

void ReleaseAllRunnerStyles()
{
    for (Runner &runner : g_runners)
        Release(runner);
}

bool RunnerStyleOn(const RE::Actor *helper)
{
    return helper && std::ranges::any_of(g_runners, [id = helper->GetFormID()](const Runner &r) {
               return r.helperId == id && r.on;
           });
}

void ForgetRunnerStyles()
{
    // The memory stays: an actor on their way out may still point at it.
    for (Runner &runner : g_runners)
        runner.on = false;
    g_chosen.clear();
}

void InstallRunFilter()
{
    if (!ReadHere())
        return;
    // Character's IAnimationGraphManagerHolder (at 0x38), NotifyAnimationGraph.
    REL::Relocation<std::uintptr_t> table{RE::VTABLE_Character[3]};
    AnimationEvent::original = table.write_vfunc(0x1, AnimationEvent::Thunk);
    log::info("run: a runner's stagger, shield, bash and dodge can be dropped");
}

void KeepRunClear(RE::Actor *helper)
{
    if (!helper || !ReadHere())
        return;
    const std::uint32_t id = helper->GetFormID();
    const bool first = !RunsClear(id);
    if (first)
    {
        TakeTold(id); // nothing left over from a run that had no end
        const auto slot = std::ranges::find_if(g_clear, [](const auto &s) { return s.load() == 0; });
        if (slot == g_clear.end())
            return;
        slot->store(id);
    }
    auto *state = helper->AsActorState();
    if (!state)
        return;
    const auto at = static_cast<int>(state->GetAttackState());
    const bool attacking = helper->IsAttacking();
    Run &run = RunOf(id);
    // An attack under way as the run begins, or held over a whole look.
    const bool stuck = attacking && (first || run.wasAttacking);
    run.wasAttacking = attacking;
    const bool blocking = Graph(helper, "IsBlocking");
    if (stuck)
    {
        // As the engine ends one itself (38543): the graph told, the state
        // cleared.
        const bool said = helper->NotifyAnimationGraph("attackStop");
        state->actorState1.meleeAttackState = RE::ATTACK_STATE_ENUM::kNone;
        log::info("clear: {} in an attack ({}, state {}) -- ended, the animation said {}; attacking now {}",
                  NameAndId(helper), first ? "as the run began" : "held over a look", at, said, helper->IsAttacking());
    }
    if (blocking)
    {
        const bool said = helper->NotifyAnimationGraph("blockStop");
        state->actorState2.wantBlocking = 0;
        log::info("clear: {} had the shield up -- lowered, the animation said {}", NameAndId(helper), said);
    }
}

void EndRunClear(std::uint32_t helperId)
{
    for (auto &slot : g_clear)
        if (helperId != 0 && slot.load() == helperId)
            slot.store(0);
}

void EndAllRunClear()
{
    for (auto &slot : g_clear)
        slot.store(0);
}

void SampleRun(RE::Actor *helper)
{
    if (!helper)
        return;
    Frames &look = RunOf(helper->GetFormID()).look;
    ++look.all;
    const auto *state = helper->AsActorState();
    const bool knocked =
        (state && state->GetKnockState() != RE::KNOCK_STATE_ENUM::kNormal) || helper->IsInRagdollState();
    look.staggered += Graph(helper, "IsStaggering") ? 1 : 0;
    look.knocked += knocked ? 1 : 0;
    look.attacking += helper->IsAttacking() ? 1 : 0;
    look.blocking += Graph(helper, "IsBlocking") ? 1 : 0;
    if (const auto at = state ? static_cast<std::size_t>(state->GetAttackState()) : 0;
        at != 0 && at < look.attackStates.size())
        ++look.attackStates[at];
    look.dodging += Graph(helper, "bIsDodging") ? 1 : 0;
    look.inCombat += helper->IsInCombat() ? 1 : 0;
    const auto *controller = ControllerOf(helper);
    look.treeRuns += controller && TreeRuns(*controller) ? 1 : 0;
}

void NoteMuted(const RE::Actor *helper, Muted what)
{
    if (!helper || (what != Muted::Again && what != Muted::NotTold))
        return;
    Frames &look = RunOf(helper->GetFormID()).look;
    ++(what == Muted::Again ? look.mutedAgain : look.notTold);
}

void SayRun(RE::Actor *helper, RE::Actor *fallen, float distance, bool underOrder, double now)
{
    if (!helper)
        return;
    Run &run = RunOf(helper->GetFormID());
    float change = 0.0f;
    if (run.startedAt < 0.0)
    {
        run.startedAt = now;
        run.from = distance;
    }
    else
    {
        change = distance - run.last;
        ++run.looks;
        ++(change < -kStillWithin ? run.closer : change > kStillWithin ? run.away : run.still);
    }
    run.last = distance;

    const auto *state = helper->AsActorState();
    const auto *controller = ControllerOf(helper);
    const auto *process = ProcessOf(helper);
    const auto *package = helper->GetCurrentPackage();
    const auto target = helper->GetActorRuntimeData().currentCombatTarget.get();
    auto *owner = helper->AsActorValueOwner();
    const auto share = [owner](RE::ActorValue av) {
        const float most = owner ? owner->GetPermanentActorValue(av) : 0.0f;
        return most > 0.0f ? 100.0f * owner->GetActorValue(av) / most : 0.0f;
    };
    log::info("run: {} {:.0f} from {} ({:+.0f}) -- mode {}, {}, {}; in combat {}, target {} ({:.0f} from them); "
              "package {:08X}; ignoring combat: process {}, controller {}, inactive {}; running {}, sprinting {}, "
              "walking {}, marked staggered {}; health {:.0f}%, stamina {:.0f}%; {}; {}",
              NameAndId(helper), distance, NameAndId(fallen), change, ToString(RunModeOf(helper)), underOrder ? "ORDER" : "area only",
              RunnerStyleOn(helper) ? "runner style" : "own style", helper->IsInCombat(), NameAndId(target.get()),
              target ? helper->GetPosition().GetDistance(target->GetPosition()) : 0.0f,
              package ? package->GetFormID() : 0u, process && process->ignoringCombat,
              controller && controller->ignoringCombat, controller && controller->inactive,
              state && state->IsRunning(), state && state->IsSprinting(), state && state->IsWalking(),
              state && state->actorState2.staggered != 0,
              share(RE::ActorValue::kHealth), share(RE::ActorValue::kStamina), run.look.Say(), PullSeen(helper));
    run.total.Add(run.look);
    run.look = {};
}

void EndRun(RE::Actor *helper, std::uint32_t helperId, const char *how, double now)
{
    const auto run = std::ranges::find(g_runs, helperId, &Run::helperId);
    if (run == g_runs.end())
        return;
    if (run->startedAt >= 0.0)
    {
        run->total.Add(run->look);
        log::info("run END: mode {}, {}: {} -- {:.0f} -> {:.0f} in {:.1f} s; looks {}: closer {}, still {}, away {}; {}",
                  ToString(ModeOf(helperId)), helper ? NameAndId(helper) : fmt::format("{:08X}", helperId), how, run->from,
                  run->last, now - run->startedAt, run->looks, run->closer, run->still, run->away, run->total.Say());
        log::info("run END: what their animations were told on the way -- {}", TakeTold(helperId));
    }
    g_runs.erase(run);
}

void ForgetRuns()
{
    g_runs.clear();
}

} // namespace fhu::game

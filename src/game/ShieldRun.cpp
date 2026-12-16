#include "game/ShieldRun.h"

#include "game/Log.h"
#include "game/Party.h"

#include <algorithm>
#include <chrono>
#include <mutex>
#include <vector>

namespace fhu::game
{
namespace
{

constexpr const char *kChargeFlag = "bPerkShieldCharge";
// Not more often than this: a block asked for again, the weapon drawn again.
constexpr double kBlockEvery = 0.3;
constexpr double kDrawEvery = 1.0;
// A frame longer than this is a pause or a load, not running.
constexpr double kLongestFrame = 0.25;

struct Run
{
    std::uint32_t id{0};
    RE::ActorHandle actor;
    bool flagSet{false};
    bool flagWas{false};
    bool raisedByUs{false};
    bool saidUp{false};
    bool saidNoShield{false};
    double lastFrame{-1.0};
    double lastBlock{-10.0};
    double lastDraw{-10.0};
    double sprinting{0.0};
    double sprintingUp{0.0};
    double running{0.0};
    int blockStarts{0};
    int draws{0};
};

std::mutex g_lock;
std::vector<Run> g_runs;

double Now()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool ShieldInHand(RE::Actor *actor)
{
    const RE::TESForm *left = actor->GetEquippedObject(true);
    const auto *armor = left ? left->As<RE::TESObjectARMO>() : nullptr;
    return armor && armor->IsShield();
}

void Lower(Run &run, RE::Actor *actor)
{
    if (!run.raisedByUs)
        return;
    run.raisedByUs = false;
    if (auto *state = actor->AsActorState())
        state->actorState2.wantBlocking = 0;
    actor->NotifyAnimationGraph("blockStop");
}

// Everything put back, and the run summed up in the log.
void End(Run &run, const char *why)
{
    const auto actor = run.actor.get();
    if (actor)
    {
        Lower(run, actor.get());
        if (run.flagSet)
            actor->SetGraphVariableBool(kChargeFlag, run.flagWas);
    }
    log::info("shield run: {} over ({}) -- running {:.1f} s, sprinting {:.1f} s, of it with the shield up {:.1f} s; "
              "block asked {} time(s), weapon drawn {} time(s)",
              actor ? NameAndId(actor.get()) : fmt::format("{:08X}", run.id), why, run.running, run.sprinting,
              run.sprintingUp, run.blockStarts, run.draws);
}

void Keep(Run &run, RE::Actor *actor, double now)
{
    const double step = run.lastFrame >= 0.0 ? now - run.lastFrame : 0.0;
    run.lastFrame = now;
    if (!actor->Is3DLoaded())
        return;
    if (!run.flagSet)
    {
        bool was = false;
        run.flagWas = actor->GetGraphVariableBool(kChargeFlag, was) && was;
        const bool taken = actor->SetGraphVariableBool(kChargeFlag, true);
        run.flagSet = true;
        log::info("shield run: {} on the way -- {} {} (was {}), shield {}", NameAndId(actor), kChargeFlag,
                  taken ? "set" : "NOT taken by the graph", run.flagWas, ShieldInHand(actor) ? "in hand" : "none");
    }
    if (!ShieldInHand(actor))
    {
        if (!run.saidNoShield)
            log::info("shield run: {} has no shield in hand -- runs as usual", NameAndId(actor));
        run.saidNoShield = true;
        Lower(run, actor);
        return;
    }
    auto *state = actor->AsActorState();
    if (!state)
        return;
    const bool drawn = state->IsWeaponDrawn();
    if (!drawn && now - run.lastDraw >= kDrawEvery)
    {
        actor->DrawWeaponMagicHands(true);
        run.lastDraw = now;
        ++run.draws;
    }
    const bool sprinting = state->IsSprinting();
    const bool blocking = actor->IsBlocking();
    if (step > 0.0 && step <= kLongestFrame)
    {
        if (actor->IsMoving())
            run.running += step;
        if (sprinting)
            run.sprinting += step;
        if (sprinting && blocking)
            run.sprintingUp += step;
    }
    if (sprinting && blocking && !run.saidUp)
    {
        run.saidUp = true;
        log::info("shield run: {} SPRINTS WITH THE SHIELD UP", NameAndId(actor));
    }
    // Raised while they sprint; lowered when they stop, so the block does
    // not slow a run that has not reached a sprint.
    if (sprinting && drawn && !blocking && now - run.lastBlock >= kBlockEvery)
    {
        state->actorState2.wantBlocking = 1;
        actor->NotifyAnimationGraph("blockStart");
        run.raisedByUs = true;
        run.lastBlock = now;
        ++run.blockStarts;
    }
    else if (!sprinting && run.raisedByUs)
        Lower(run, actor);
}

} // namespace

void WantShieldRun(RE::Actor *helper, bool on)
{
    if (!helper || helper->IsPlayerRef())
        return;
    const std::uint32_t id = helper->GetFormID();
    std::scoped_lock guard{g_lock};
    const auto found = std::ranges::find(g_runs, id, &Run::id);
    if (on && found == g_runs.end())
        g_runs.push_back(Run{id, helper->GetHandle()});
    else if (!on && found != g_runs.end())
    {
        End(*found, "the run is over");
        g_runs.erase(found);
    }
}

void KeepShieldRuns()
{
    std::scoped_lock guard{g_lock};
    if (g_runs.empty())
        return;
    const double now = Now();
    for (auto it = g_runs.begin(); it != g_runs.end();)
    {
        const auto actor = it->actor.get();
        if (!actor || actor->IsDead())
        {
            End(*it, "gone");
            it = g_runs.erase(it);
            continue;
        }
        Keep(*it, actor.get(), now);
        ++it;
    }
}

void EndAllShieldRuns(const char *why)
{
    std::scoped_lock guard{g_lock};
    for (Run &run : g_runs)
        End(run, why);
    g_runs.clear();
}

} // namespace fhu::game

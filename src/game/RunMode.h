#pragma once
// TEST BUILD ONLY, never in a release: three ways for a follower to run to
// the fallen player, chosen on the menu's Settings page, and what is watched
// of them on the way for the log (asked by the user 2026-12-20).

#include <cstdint>
#include <string_view>

namespace RE
{
class Actor;
}

namespace fhu::game
{

enum class RunMode : std::uint8_t
{
    StopCombat = 1,   // the order, taken out of combat every frame: as released
    IgnoreCombat = 2, // the order, in combat, the combat AI kept muted every frame
    RunnerStyle = 3   // no order: our combat area, with a combat style that runs
};

// What the menu asks for, from its own thread; and what this fall runs on,
// taken when the player goes down so that one fall has one mode. The choice
// holds until the game is closed. The last two on the game thread.
void WantRunMode(RunMode mode);
[[nodiscard]] RunMode WantedRunMode();
void TakeRunMode();
[[nodiscard]] RunMode CurrentRunMode();
[[nodiscard]] std::string_view ToString(RunMode mode);

// Mode 2. Whether the helper's combat AI runs although they are told to
// ignore combat; KeepMuted stops it again by the engine's own call. The
// engine does it once, as the package becomes current (39181), and starts it
// again as the package goes: nothing is muted that it would not unmute.
enum class Muted : std::uint8_t
{
    NoController, // not in combat: nothing to mute
    Already,      // muted, and still is
    Again,        // was running: stopped now
    NotTold       // the engine has not told them to ignore combat (yet)
};
Muted KeepMuted(RE::Actor *helper);
// Once the order is over: a combat AI left muted would stand for good. True
// when it was, and is running again.
bool UnmuteIfLeft(RE::Actor *helper);

// Mode 3. The helper fights by a copy of their own style that hardly
// strikes, shoots, casts, blocks, dodges, circles or falls back. Put on the
// reference (the engine asks there before the package and the record, which
// stays as it is: Follower Tactics tunes that one) and on their combat
// controller. Asked again each look; taken off at the end of the run, and
// before a save.
bool KeepRunnerStyle(RE::Actor *helper);
void ReleaseRunnerStyle(RE::Actor *helper);
void ReleaseAllRunnerStyles();
[[nodiscard]] bool RunnerStyleOn(const RE::Actor *helper);
void ForgetRunnerStyles(); // a load: the actors are on their way out

// The log of a helper on their way to the player: SampleRun every frame,
// SayRun each look, EndRun the totals of the run.
void SampleRun(RE::Actor *helper);
void NoteMuted(const RE::Actor *helper, Muted what);
void SayRun(RE::Actor *helper, float distance, bool underOrder, double now);
void EndRun(RE::Actor *helper, std::uint32_t helperId, const char *how, double now);
void ForgetRuns();

} // namespace fhu::game

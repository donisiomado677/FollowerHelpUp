#pragma once
// A diagnostic (stability-2, 2026-12-15): what the game says of someone who
// stood up out of bleedout while a no-recovery flag of ours was on them, for
// a while after, and of everyone in the party when the menu's button asks.
// Seen in play the same day: the player stood up from a console heal with
// our hold on and the bleedout animation went on playing; Jenassa stood up
// from a healing spell while kept down by us and then stood idle, attacking
// nothing, fight after fight. The log is to show whether the game's state
// and the animation's part ways there.

#include <string>

namespace RE
{
class Actor;
}

namespace fhu::game
{

// Watch `actor` for the next few seconds: one line now and one a second
// after. Any thread.
void WatchAfterStand(RE::Actor *actor, const char *why);

// The menu's button: everyone of the party, the player too, on the next
// update of the player. Any thread.
void AskStateDump();

// From the player's update, every frame: the watches and the dump. Game
// thread.
void StepWatches();

// A load: nothing is watched any more. Any thread.
void ForgetWatches();

// A diagnostic (stability-6, 2026-12-15): the combat AI of a helper on the
// way to the fallen and by them, to find what turns their flee on (seen
// 2026-12-13: Lydia "fleeing" at 67-77% health, moving away from the fallen
// player) and to measure a combat style changed in Follower Tactics against
// another. Lines start with "ai:"; the player's falls are counted in lines
// that start with "tally:".

// What is kept of one attempt for its summary.
struct AiTrack
{
    int ticks{0};
    int fleeTicks{0};
    int walkTicks{0};
    float minDistance{-1.0f};
    float maxDistance{0.0f};
    int mostOnHelper{0};
    bool lastFleeing{false};
};

// One tick of an attempt: a line of the helper's AI state, and the counts.
// Game thread.
void TrackAi(AiTrack &track, RE::Actor *helper, RE::Actor *fallen, float distance, bool walking);

// The attempt's counts, for its end line.
std::string AiSummary(const AiTrack &track);

// The player's fall, counted: called every tick with whether they are down;
// `NotePlayerUpBy` says what stood them up, `NoteHelperSent` and
// `NoteHelperReached` when a helper set out to them and got there. Game thread.
void NotePlayerFall(bool down, bool dead, double now);
void NotePlayerUpBy(const std::string &how);
// The own fall's rule that killed them (game/OwnFall.cpp).
void NotePlayerKilledBy(const std::string &why);
void NoteHelperSent();
void NoteHelperReached(double now);

} // namespace fhu::game

#pragma once
// A diagnostic (stability-2, 2026-12-15): what the game says of someone who
// stood up out of bleedout while a no-recovery flag of ours was on them, for
// a while after, and of everyone in the party when the menu's button asks.
// Seen in play the same day: the player stood up from a console heal with
// our hold on and the bleedout animation went on playing; Jenassa stood up
// from a healing spell while kept down by us and then stood idle, attacking
// nothing, fight after fight. The log is to show whether the game's state
// and the animation's part ways there.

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

} // namespace fhu::game

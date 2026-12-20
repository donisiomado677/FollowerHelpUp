#pragma once
// For the log alone: what the enemies of the player's fall do while the
// player is down and for a while after they are up. Written to find out why
// they follow the raised player without attacking (told by the user
// 2026-12-19). Reads the game, changes nothing. Game thread.

#include <vector>

namespace RE
{
class PlayerCharacter;
}

namespace fhu::game
{

// The player is up again: these are watched from now on, whatever state they
// are in (game/Party.h's FoesOfParty leaves out one who dropped the fight,
// and that is the one looked for).
void WatchFoesAfterFall(std::vector<RE::ActorHandle> foes, double now);

// Every frame: an attack is too short for a look each half second to see.
void SampleFoes(const std::vector<RE::ActorHandle> &foesOfFall);

// Each look. While the player is down, `foesOfFall` are said; up, those
// watched. `inPair`: the player is in the help-up animation.
void SayFoes(RE::PlayerCharacter *player, const std::vector<RE::ActorHandle> &foesOfFall, bool playerDown,
             bool inPair, double now);

// Somebody is watched still: the tick must not fall asleep.
[[nodiscard]] bool WatchingFoes();
[[nodiscard]] const std::vector<RE::ActorHandle> &WatchedFoes();

void ForgetFoeWatch();

} // namespace fhu::game

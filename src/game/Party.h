#pragma once
// The party: which of the game's actors may help each other up, and what
// they are called -- in the log, on the screen and in the save.

#include <string>
#include <vector>

namespace RE
{
class Actor;
}

namespace fhu::game
{

// Whether this actor is one of the party: alive, travelling with the player
// as the game itself sees it (its "player teammate" mark, which the vanilla
// follower system and the follower frameworks all set and clear), a person
// by race (keyword ActorTypeNPC -- no horse, dog or atronach), and neither
// summoned nor raised or charmed into it.
[[nodiscard]] bool InParty(RE::Actor *actor);

// Everyone of the party the game is simulating in full right now -- those
// in the loaded world around the player. Good until the end of this look at
// the game: nothing may keep a pointer.
[[nodiscard]] std::vector<RE::Actor *> PartyNearby();

// Whether anyone the game is simulating in full is fighting the party now:
// alive, not of the party, in combat, with the player or one of the party as
// their combat target. The fight as the enemies see it, for when the party's
// own combat flags do not tell it: a helper under a run order is taken out of
// combat by us (game/RunOrder.h). Game thread.
[[nodiscard]] bool FoesFightParty();

// The same, counted: how many fight the party now, and the first of them
// (null when none), for the log. Good until the end of this look.
struct Foes
{
    int count{0};
    RE::Actor *first{nullptr};
};
[[nodiscard]] Foes FoesOfParty();

// The name alone, for the screen and the menu.
[[nodiscard]] std::string NameOf(RE::Actor *actor);

// The name and the id, "Lydia (000A2C94)", for the log: two actors may share
// a name, and the id is what a console command wants.
[[nodiscard]] std::string NameAndId(RE::Actor *actor);

// What a follower is called outside the running game: the key their run
// distance is kept under in the save (core/FollowerKey.h), and their name.
struct Who
{
    std::string key;
    std::string name;
};
[[nodiscard]] Who WhoIs(RE::Actor *actor);

} // namespace fhu::game

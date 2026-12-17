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

// Whether this actor fights on the player's side: the player, one of the
// party, any other teammate of theirs (a dog, a horse), or one commanded by
// the player or one of the party (a summon, a thrall). Wider than InParty,
// which says who helps up and is helped: only for who the enemies fight.
// With `evenDead`, one of them killed counts too: a foe who just killed a
// follower still has them as its target a moment, and fights the party.
[[nodiscard]] bool OnPlayersSide(RE::Actor *actor, bool evenDead = false);

// Whether anyone the game is simulating in full is fighting the party now:
// alive, not on the player's side, in combat, with anyone on the player's
// side as their combat target. The fight as the enemies see it, for when the
// party's own combat flags do not tell it: a helper under a run order is
// taken out of combat by us (game/RunOrder.h), and enemies on a dog or a
// summon fight the party as much as those on the player. Game thread.
[[nodiscard]] bool FoesFightParty();

// The same, counted: how many fight the party now, and the first of them
// (null when none), for the log. Good until the end of this look.
struct Foes
{
    int count{0};
    RE::Actor *first{nullptr};
    std::vector<RE::Actor *> all; // every one of them
};
[[nodiscard]] Foes FoesOfParty();

// How many the game simulates in full are alive and hostile to the player
// within `within` units of them, in a fight or not. For a fall whose foes
// were never seen fighting the party: then they are not known by name.
[[nodiscard]] int HostilesNear(RE::Actor *player, float within);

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

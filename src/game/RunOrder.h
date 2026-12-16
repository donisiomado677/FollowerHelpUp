#pragma once
// A probe ([Probe] RunOrder, stability-7, 2026-12-15): an order to run to the fallen player
// that the combat AI cannot overrule. Seen in play the same day: in a fight
// with ten soldiers both followers stood 500 to 1100 units from the fallen
// player for a whole minute, fighting their own targets; the combat area we
// draw them with does not take a helper out of a crowd, and the player died.
//
// The order is a package made in memory: a copy of Skyrim.esm's
// DefaultFollowPlayerRun (0004B040, Follow template, the player as target)
// with IgnoreCombat, its follow radii brought inside the reach, and one
// condition, GetIsReference(<the helper>), so that it passes for them alone
// and for nobody once its parameter is cleared. It goes to the front of the
// alias package array that holds the helper's running package, where the
// engine looks first, and comes out of every array of theirs when it ends.
// Nothing of it is in a save: every order is taken back before the game
// writes one. No plugin file.
//
// What is relied on, read in Follower Tactics' notes (dev/MAGIC.md, "Forms
// at runtime" and "Where a record goes"; their code is not used here):
// TESPackage::CreatePackage with the record type 18; the engine's
// TESCustomPackageData::Copy copies inputs, template and name map; a float
// input keeps its value 0x10 into its data object; a package placed through
// Actor::PutCreatedPackage is not evaluated in a fight, the alias arrays are.

#include <cstddef>
#include <cstdint>

namespace RE
{
class Actor;
}

namespace fhu::game
{

// Order `helper` to run to the player. True when the order stands (made now
// or already standing). [Probe] RunOrder 4 gives no package: the order is
// only their combat ended and kept ended. Game thread.
bool OrderRunToPlayer(RE::Actor *helper);

// Whether `helper` is under an order now. Game thread.
[[nodiscard]] bool UnderRunOrder(const RE::Actor *helper);

// In the fight, as the mod reads it: in combat, or under an order. The
// order's IgnoreCombat may take them out of combat as the engine counts it,
// and none of the mod's "in the fight" reads may then end the run, pass the
// helper over. Not for "is the fight over": an order would keep a won fight
// going (HelpUp.cpp asks game/Party.h FoesFightParty for that).
[[nodiscard]] bool InFight(RE::Actor *actor);

// Take the order off the helper with this form id, saying why. Nothing when
// there is none. Game thread.
void EndRunOrder(std::uint32_t helperId, const char *why);

// [Probe] RunOrder 3, 4 and 5: whether `helper` is under an order that takes
// them out of the fight, and so is covered on the way (a share of the
// damage given back, as by the fallen). Game thread.
[[nodiscard]] bool CoversOnTheWay(const RE::Actor *helper);

// [Probe] RunOrder 3, 4 and 5: every helper under an order who is in combat is
// taken out of it again, and the log counts it. Every frame, from the
// player's update, and each look. Game thread.
void KeepOrderedOutOfCombat();

// Before a save and before a load: every order taken back. Game thread.
void EndAllRunOrders(const char *why);

// The ids of the helpers under an order now, for the tick's sweep.
[[nodiscard]] std::size_t RunOrderCount();
[[nodiscard]] std::uint32_t RunOrderHelperAt(std::size_t index);

} // namespace fhu::game

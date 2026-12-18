#pragma once
// An order to run to the fallen player that the combat AI cannot overrule.
// First a probe of the test builds ([Probe] RunOrder, 2026-12-15); its mode 3
// is fixed behaviour since 0.3.5, with no setting: on every run to the fallen
// player the helper is ordered there from the first moment, taken out of the
// fight (again whenever the engine draws them back in), covered on the way,
// and let go the step they arrive. Seen in play on 2026-12-15: in a fight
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
#include <vector>
#include <string>

namespace RE
{
class Actor;
}

namespace fhu::game
{

// Order `helper` to run to the player. True when the order stands (made now
// or already standing). Game thread.
bool OrderRunToPlayer(RE::Actor *helper);

// Whether orders are given at all here: on the game version they were read
// on, not with Shadow of Skyrim, and not once the order's package could not
// be made this session. Game thread.
[[nodiscard]] bool RunOrdersAvailable();

// Why the order cannot be made from Skyrim.esm's DefaultFollowPlayerRun
// (another mod changed it), or that making it failed this session, for the
// Compatibility page; empty when it can, or when the forms are not loaded
// yet. From the menu's thread too.
[[nodiscard]] std::string RunOrderSourceTrouble();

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

// The order did not bring them to the player: taken off, and none is given
// to this helper again until the player is up (as for one who never took
// it). Nothing when there is none. Game thread.
void RefuseRunOrderThisFall(std::uint32_t helperId, const char *why);

// Whether an order may be given to the helper with this form id at all now:
// not one it could not be made for, nor one refused for this fall. Game thread.
[[nodiscard]] bool RunOrderOpenTo(std::uint32_t helperId);

// Whether `helper` is under the order, which takes them out of the fight,
// and so is covered on the way (a share of the damage given back, as by the
// fallen). Game thread.
[[nodiscard]] bool CoversOnTheWay(const RE::Actor *helper);

// Every helper under an order who is in combat is taken out of it again,
// and counted for the line that lets them go. Every frame, from the
// player's update, and each look. Game thread.
void KeepOrderedOutOfCombat();

// Before a save and before a load: every order taken back. Game thread.
void EndAllRunOrders(const char *why);

// Each look: an order the helper has never been seen running for 3 s
// (knocked down not counted) is let go, and that helper is given no order
// again until the player is up -- the combat area draws them over, as in
// 0.3.0. Under an order not taken they would be kept out of combat for
// nothing. Game thread.
// PROBE 4: says whose orders it took off, to be told to fight again.
std::vector<std::uint32_t> LookAtRunOrders(double now, bool playerDown);

// A load or a new game: the helpers refused an order are asked again.
void ForgetRunOrderRefusals();

// PROBE, 2026-12-18 (throwaway). For a helper in a fight the run to the
// fallen player is a package in the followers' combat override package
// list instead of the order: they stay in combat, and nothing stops their
// fight (RunOrder.cpp has what was read). One in no fight gets the order as
// before. Counted as under an order by everything above.
//
// When the data is loaded: the package made and put first in the list, for
// the session.
void InstallCombatRun();
// After a load or at a new game: says where ours is in the list, and puts it
// first again if the load took it out.
void LookAtCombatRunList();
// For the log's line of a helper on the way: "combat run", "order" or "area
// only", and whether the package they run now is ours. Game thread.
// PROBE 2: by the fallen player the helper is held by a second package in
// the same list (the followers' own hold-position package, radius 150)
// instead of our combat area. HoldByPlayer: give it, or turn their combat
// run into it; true when it stands. False for one in no fight of the
// engine's, under the alias order, or when it could not be made: the area
// holds them then. Counted as under an order while it stands.
bool HoldByPlayer(RE::Actor *helper);
[[nodiscard]] bool HoldsByPlayer(const RE::Actor *helper);
// Under the combat run or the hold, not the alias order.
[[nodiscard]] bool UnderCombatRun(const RE::Actor *helper);
// "combat run", "hold", "order" or "area only".
[[nodiscard]] const char *RunKindOf(const RE::Actor *helper);
[[nodiscard]] bool RunsOurPackage(RE::Actor *helper);

// The ids of the helpers under an order now, for the tick's sweep.
[[nodiscard]] std::size_t RunOrderCount();
[[nodiscard]] std::uint32_t RunOrderHelperAt(std::size_t index);

} // namespace fhu::game

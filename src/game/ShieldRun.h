#pragma once
// [Probe] ShieldRun (stability-14): a helper with a shield in hand sprints
// to the fallen player with the shield raised -- the look of the player's
// Shield Charge, nobody knocked down yet.
//
// What the game data says (Skyrim.esm, read 2026-12-16): the Block Runner
// perk sets the behaviour graph's bPerkShieldCharge, which lets one move
// with a shield raised; the Shield Charge perk only carries an ability whose
// push works while its owner IsSprinting and IsBlocking. Neither is the
// player's alone in the data. Whether an NPC's graph takes a sprint with the
// block up, and whether the AI or a block mod drops it again, is what this
// probe is for: the log says how long they sprinted and how much of it with
// the shield up.
//
// Wanted by the help-up look (game/HelpUp.cpp) for a helper on the way to
// the player under the run order; kept every frame (game/PlayerPulse.cpp):
// the bPerkShieldCharge flag set, the weapon and shield drawn, the block
// raised while they sprint and lowered when they stop. Everything is put
// back when the run ends, before a save and before a load.

namespace fhu::game
{

// Whether `helper` should run with the shield raised now. Asked every look
// of an attempt; false ends it.
void WantShieldRun(RE::Actor *helper, bool on);

// Once a frame on the game thread.
void KeepShieldRuns();

// Every run ended and put back: before a save, before a load.
void EndAllShieldRuns(const char *why);

} // namespace fhu::game

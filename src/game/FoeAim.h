// Our own code.
#pragma once

#include <cstdint>
#include <string>

// PROBE 2026-12-18 (asked by the user): while a helper runs to the fallen
// player under our combat area, their fight is turned on the enemy nearest
// the player, so that the engine's own target choice pulls them the same way
// the area does instead of away from it.
//
// How: a combat controller asks its first enabled target selector whom to
// fight. The engine's standard selector keeps its last pick (+0x18), when it
// was made (+0x28, the AI clock) and how long to keep it (+0x2C); while that
// time lasts and the pick is still among the combat group's targets, it is
// answered again without scoring anyone. Writing those three is a pick of
// the selector's own: the controller's next update sets the target by the
// engine's own setter. Read on AE 1.6.1170 (D:\gipi\research-combat-movement-
// 2026-12-16\05-target-focus.md, section 1); on SE and VR nothing is written.
// Never seen on a follower before this probe.

namespace RE
{
class Actor;
} // namespace RE

namespace fhu::game
{

// Turn `helper`'s fight on the enemy among their combat group's targets who
// is nearest `fallen`, for a moment (refreshed by the next call). The pick
// of the last call is kept unless another is clearly nearer the fallen. The
// returned text says whom, or why nobody, for the log.
std::string AimAtFoeNearest(RE::Actor *helper, RE::Actor *fallen);

// The pick of this helper is forgotten (the run ended).
void ForgetFoeAim(std::uint32_t helperId);

// All forgotten: a load, a new game.
void ForgetFoeAims();

} // namespace fhu::game

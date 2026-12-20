// Our own code, first written in our fork of Follower Tactics (branch helpup-prompt).
#pragma once

#include <cstddef>
// Every address taken from the game rather than from CommonLibSSE-NG, each an
// (SE, AE) pair of Address Library ids. Read on 1.6.1170.

namespace fhu::game::addr
{

// CombatController's add-an-area: appends to the controller's list of
// combat areas and takes one reference, with no lock. What the engine
// calls after building a Hold Position area (33259 on AE) and the
// controller's default one (33214); CombatArea.cpp adds ours through it.
// Read on 1.6.1170 only (2026-12-04): SE's id is not known, so it is 0 here
// and asked for on AE alone; on SE no area is made.
inline constexpr REL::RelocationID kAddCombatArea{0, 33280};

// CombatAreaReference's constructor: (this, the controller, the reference
// the area follows, the radius), returning this. It counts the object into
// NiRefObject's total, takes the centre and the space from the reference
// and its handle, and leaves the area valid, enabled, at priority 1 with a
// quarter-second update. Read on 1.6.1170 only (re-read 2026-12-06); SE's
// (43261 by Fight With Me's reading) is not read by us, so 0 here.
inline constexpr REL::RelocationID kCombatAreaReferenceCtor{0, 44462};

// Actor::Update(float delta) in PlayerCharacter's first vtable: the
// player's own update, once a frame on the game thread while the game
// runs. Slot 0xAD on SE and AE by CommonLib's layout (Actor.h; VR's is
// another and is not used). The game's pulse is taken here and the help up
// ring puts its point on the screen from here (PlayerPulse.cpp); seen
// working in play on 1.6.1170 in the fork (2026-12-07), not read from the
// executable by us.
inline constexpr std::size_t kPlayerUpdateSlot = 0xAD;

// TESPackage::CreatePackage(type): a new package with the data object its
// type needs. The ids are CommonLibSSE-NG's (TESPackage.h); its declaration
// takes PACKAGE_PROCEDURE_TYPE, whose kPackage is 46, where the engine takes
// the record's PKDT type, kPackage 18 (Follower Tactics' notes: given 46 the
// package comes back with no data). RunOrder.cpp calls it with 18.
inline constexpr REL::RelocationID kCreatePackage{28732, 29496};

// TEST BUILD ONLY (game/RunMode.cpp). Read on 1.6.1170 alone, 2026-12-20, and
// called there alone.
// (controller): ignoringCombat on and the combat behaviour stopped; and off
// again, the behaviour started from its root. What the engine calls (39181)
// as a package with Ignore Combat becomes current, and as it goes.
inline constexpr REL::RelocationID kMuteCombatAI{0, 33247};
inline constexpr REL::RelocationID kUnmuteCombatAI{0, 33248};
// (actor): the style they fight by -- the reference's ExtraCombatStyle, else
// the running package's, else the record's.
inline constexpr REL::RelocationID kGetCombatStyle{0, 38536};
// (extra data list, style): sets its ExtraCombatStyle; null takes it off.
inline constexpr REL::RelocationID kSetExtraCombatStyle{0, 12018};

} // namespace fhu::game::addr

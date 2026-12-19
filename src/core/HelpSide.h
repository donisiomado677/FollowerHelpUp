#pragma once
// The sides a helper can pull the fallen up from. Each has a clip of its own,
// made for one place round the fallen and one way to look, so the fallen never
// has to be turned: the helper goes to the side that suits them.
//
// Headings are the game's (core/FacePoint.h): radians, clockwise, 0 is +Y.
// Bearings are degrees round the fallen's face: 0 ahead, 90 their right hand,
// -90 their left.

#include "core/FacePoint.h"

namespace fhu
{

struct HelpSide
{
    const char *name;
    float bearing;  // where the helper stands round the fallen, degrees
    float distance; // and how far
    float facing;   // the helper's heading against the fallen's, degrees
};

// Read from the clips themselves (the NPC root against the 2_ root, 2026-12-18).
inline constexpr HelpSide kHelpSides[] = {
    {"front", 0.0f, 97.0f, 180.0f},
    {"right", 90.0f, 55.0f, 0.0f},
    {"left", -90.0f, 55.0f, 0.0f},
};
inline constexpr int kHelpSideCount = 3;

// Where the helper stands for this side of someone at `at` with this heading.
[[nodiscard]] Flat SideMark(Flat at, float heading, const HelpSide &side) noexcept;

// Where a helper is put who must not stand in the fallen: on the side's line,
// `apart` from them at the least. The pair slides them the rest.
[[nodiscard]] Flat SideStand(Flat at, float heading, const HelpSide &side, float apart) noexcept;

// Between two places round someone at `centre`, `t` 0 to 1: the shorter way
// round them, never through them.
[[nodiscard]] Flat RoundThem(Flat centre, Flat from, Flat to, float t) noexcept;

// Which way `other` is from someone at `at` with this heading: -180..180.
[[nodiscard]] float BearingOf(Flat at, float heading, Flat other) noexcept;

// The side whose clip suits a helper standing at `helper` best: by the bearing
// alone, for that is what the fallen would be turned by.
[[nodiscard]] int SideByBearing(Flat at, float heading, Flat helper) noexcept;

// How far off the side's own place a helper stands.
struct SideMiss
{
    float bearing = 0.0f;  // degrees, signed
    float distance = 0.0f; // further out than the mark is positive
};
[[nodiscard]] SideMiss MissOf(Flat at, float heading, Flat helper, const HelpSide &side) noexcept;

// Near enough for the pair to start without it showing: the bearing closely
// (the fallen is turned by what is missing), the distance loosely (the helper
// slides it). Never much nearer than the mark: they would stand in each other.
[[nodiscard]] bool InReach(const SideMiss &miss, float bearingWithin, float distanceWithin) noexcept;

// The side to walk to: the shortest walk whose ground fits. `rises[i]` is how
// much higher the ground at mark i is than under the fallen; a side with its
// bit set in `tried` is left out. With none fitting, the one the least too
// high or low. -1 when every side was tried.
[[nodiscard]] int ChooseHelpSide(Flat at, float heading, Flat helper, const float (&rises)[kHelpSideCount],
                                 unsigned tried, float maxRise, float maxDrop) noexcept;

// Which of a side's `count` clips plays; a long one has its bit set in `longs`.
// Out of a fight a long one three times in four, in a fight a short one (the
// user, 2026-12-19); the clips of one kind share its part evenly. `roll` is
// 0 up to 1. With one kind only, that one.
[[nodiscard]] int PickClip(int count, unsigned longs, bool fight, float roll) noexcept;

} // namespace fhu

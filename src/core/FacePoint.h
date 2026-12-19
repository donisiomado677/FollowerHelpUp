#pragma once
// Places and headings round the fallen, for the help-up pair (core/HelpSide.h
// has the sides). Flat (x, y) only: height is the engine's business.
//
// Skyrim's heading (the z angle, radians) turns clockwise seen from above,
// and heading 0 faces +Y: forward is (sin h, cos h).

namespace fhu
{

struct Flat
{
    float x = 0.0f;
    float y = 0.0f;
};

// The place `distance` in front of someone at `at` with this heading.
[[nodiscard]] Flat FrontPoint(Flat at, float heading, float distance) noexcept;

// The heading that looks from `from` to `to`, in radians.
[[nodiscard]] float HeadingTo(Flat from, Flat to) noexcept;

// The turn from one heading to another, the short way round, in degrees:
// -180..180, clockwise positive.
[[nodiscard]] float TurnDegrees(float from, float to) noexcept;

// How much higher the ground is where the pair puts the helper than under the
// fallen: the helper stands `apart` away and `higher` above them now, the pair
// puts them `mark` away, and the slope between the two is taken as even.
// The engine places the helper at the fallen's height there and refuses when
// that is too deep in the ground: in play on 2026-12-14 every start with this
// at 9.6 or more was refused (7 of 7) and every one at 6.6 or less went ahead.
[[nodiscard]] float RiseAtMark(float higher, float apart, float mark) noexcept;

// Which of the places to stand to take: `rises[i]` is how much higher the
// ground is there than under the fallen, listed as they are liked, the best
// first. The first within `maxDrop` below and `maxRise` above; with none, the
// one the least outside those. -1 for an empty list.
[[nodiscard]] int PickStand(const float *rises, int count, float maxRise, float maxDrop) noexcept;

} // namespace fhu

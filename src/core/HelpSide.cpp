#include "core/HelpSide.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace fhu
{

Flat SideMark(Flat at, float heading, const HelpSide &side) noexcept
{
    return FrontPoint(at, heading + side.bearing * std::numbers::pi_v<float> / 180.0f, side.distance);
}

Flat SideStand(Flat at, float heading, const HelpSide &side, float apart) noexcept
{
    HelpSide stand = side;
    stand.distance = (std::max)(side.distance, apart);
    return SideMark(at, heading, stand);
}

Flat RoundThem(Flat centre, Flat from, Flat to, float t) noexcept
{
    const float start = HeadingTo(centre, from);
    const float turn = TurnDegrees(start, HeadingTo(centre, to)) * std::numbers::pi_v<float> / 180.0f;
    const float first = std::hypot(from.x - centre.x, from.y - centre.y);
    const float last = std::hypot(to.x - centre.x, to.y - centre.y);
    return FrontPoint(centre, start + turn * t, first + (last - first) * t);
}

float BearingOf(Flat at, float heading, Flat other) noexcept
{
    return TurnDegrees(heading, HeadingTo(at, other));
}

SideMiss MissOf(Flat at, float heading, Flat helper, const HelpSide &side) noexcept
{
    return {std::remainder(BearingOf(at, heading, helper) - side.bearing, 360.0f),
            std::hypot(helper.x - at.x, helper.y - at.y) - side.distance};
}

int SideByBearing(Flat at, float heading, Flat helper) noexcept
{
    int best = 0;
    for (int i = 1; i < kHelpSideCount; ++i)
        if (std::abs(MissOf(at, heading, helper, kHelpSides[i]).bearing) <
            std::abs(MissOf(at, heading, helper, kHelpSides[best]).bearing))
            best = i;
    return best;
}

bool InReach(const SideMiss &miss, float bearingWithin, float distanceWithin) noexcept
{
    return std::abs(miss.bearing) <= bearingWithin && miss.distance <= distanceWithin &&
           miss.distance >= -distanceWithin / 2.0f;
}

int ChooseHelpSide(Flat at, float heading, Flat helper, const float (&rises)[kHelpSideCount], unsigned tried,
                   float maxRise, float maxDrop) noexcept
{
    int sides[kHelpSideCount];
    float walks[kHelpSideCount];
    int count = 0;
    for (int i = 0; i < kHelpSideCount; ++i)
    {
        const Flat mark = SideMark(at, heading, kHelpSides[i]);
        walks[i] = std::hypot(mark.x - helper.x, mark.y - helper.y);
        if ((tried & (1u << i)) == 0)
            sides[count++] = i;
    }
    std::sort(sides, sides + count, [&walks](int a, int b) { return walks[a] < walks[b]; });
    float ordered[kHelpSideCount];
    for (int i = 0; i < count; ++i)
        ordered[i] = rises[sides[i]];
    const int pick = PickStand(ordered, count, maxRise, maxDrop);
    return pick < 0 ? -1 : sides[pick];
}

int PickClip(int count, unsigned longs, bool fight, float roll) noexcept
{
    constexpr float kFitting = 0.75f;
    int longOnes = 0;
    for (int i = 0; i < count; ++i)
        longOnes += (longs >> i) & 1u;
    const int shortOnes = count - longOnes;
    float longPart = fight ? 1.0f - kFitting : kFitting;
    if (longOnes == 0 || shortOnes == 0)
        longPart = longOnes == 0 ? 0.0f : 1.0f;
    for (int i = 0; i < count; ++i)
    {
        const bool isLong = ((longs >> i) & 1u) != 0;
        roll -= isLong ? longPart / static_cast<float>(longOnes) : (1.0f - longPart) / static_cast<float>(shortOnes);
        if (roll < 0.0f)
            return i;
    }
    return count - 1;
}

} // namespace fhu

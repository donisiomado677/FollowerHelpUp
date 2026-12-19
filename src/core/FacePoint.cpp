#include "core/FacePoint.h"

#include <cmath>
#include <numbers>

namespace fhu
{

Flat FrontPoint(Flat at, float heading, float distance) noexcept
{
    return {at.x + distance * std::sin(heading), at.y + distance * std::cos(heading)};
}

float HeadingTo(Flat from, Flat to) noexcept
{
    // atan2(x, y), not (y, x): heading 0 is +Y and it turns towards +X.
    return std::atan2(to.x - from.x, to.y - from.y);
}

float TurnDegrees(float from, float to) noexcept
{
    // remainder() brings any difference into -180..180, whole turns and all.
    return std::remainder((to - from) * 180.0f / std::numbers::pi_v<float>, 360.0f);
}

float RiseAtMark(float higher, float apart, float mark) noexcept
{
    return apart > 1.0f ? higher * mark / apart : 0.0f;
}

int PickStand(const float *rises, int count, float maxRise, float maxDrop) noexcept
{
    int least = -1;
    float leastOutside = 0.0f;
    for (int i = 0; i < count; ++i)
    {
        const float outside = rises[i] > maxRise ? rises[i] - maxRise : rises[i] < -maxDrop ? -maxDrop - rises[i] : 0.0f;
        if (outside <= 0.0f)
            return i;
        if (least < 0 || outside < leastOutside)
        {
            least = i;
            leastOutside = outside;
        }
    }
    return least;
}

} // namespace fhu

#include "core/Glow.h"

namespace fhu
{

bool HoldGlows(const HelpUpState &state) noexcept
{
    return !state.walking && state.inReach;
}

} // namespace fhu

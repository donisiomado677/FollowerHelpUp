#pragma once
// The gold glow on a helper and on the one they help up. No Skyrim.

#include "core/HelpUp.h"

namespace fhu
{

// Whether a help up glows gold on both now: the helper by the fallen, within
// reach. Not on the way over; a knock does not let go (the ring shows that),
// a step away does, and it comes back on the next step within reach.
[[nodiscard]] bool HoldGlows(const HelpUpState &state) noexcept;

} // namespace fhu

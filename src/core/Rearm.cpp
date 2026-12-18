#include "core/Rearm.h"

#include <iterator>

namespace fhu
{

RearmStep StepRearm(RearmState &state, const RearmSeen &seen) noexcept
{
    RearmStep step;
    if (seen.runStart)
    {
        state = RearmState{};
        if (!seen.valid)
        {
            step.rearm = true;
            state.distanceAtRearm = seen.distance;
        }
        state.lastValid = true;
        return step;
    }
    if (state.lastValid && !seen.valid)
    {
        step.dropped = true;
        if (!state.givenUp)
        {
            const bool noNearer =
                state.distanceAtRearm >= 0.0f && state.distanceAtRearm - seen.distance < kRearmProgress;
            if (noNearer)
                ++state.stillDrops;
            if (state.stillDrops >= kRearmStillDrops ||
                state.timedRearms >= static_cast<int>(std::size(kRearmDelays)))
            {
                state.givenUp = true;
                step.gaveUp = true;
                state.dueAt = -1.0;
            }
            else
                state.dueAt = seen.now + kRearmDelays[state.timedRearms];
        }
    }
    state.lastValid = seen.valid;
    if (!seen.valid && !state.givenUp && state.dueAt >= 0.0 && seen.now >= state.dueAt)
    {
        step.rearm = true;
        ++state.timedRearms;
        state.dueAt = -1.0;
        state.distanceAtRearm = seen.distance;
        state.lastValid = true;
    }
    return step;
}

} // namespace fhu

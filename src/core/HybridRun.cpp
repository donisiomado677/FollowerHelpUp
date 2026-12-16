#include "core/HybridRun.h"

#include "core/Approach.h"

#include <algorithm>

namespace fhu
{

double HybridStuckSeconds(double waitSeconds) noexcept
{
    return std::clamp(0.5 + 0.05 * waitSeconds, kHybridStuckMinSeconds, kHybridStuckMaxSeconds);
}

double HybridWalkStallSeconds(bool ordered, double stuckSeconds) noexcept
{
    return ordered ? kStallSeconds : (std::max)(kStallSeconds, stuckSeconds + kHybridStallMargin);
}

const char *ToString(HybridMove move) noexcept
{
    switch (move)
    {
    case HybridMove::Keep:
        return "keep";
    case HybridMove::Order:
        return "order";
    case HybridMove::Release:
        return "release";
    }
    return "?";
}

namespace
{

// A switch is a new way over: it is given its own moment from here.
void Restart(HybridRun &run, double now, float distance) noexcept
{
    run.bestDistance = distance;
    run.progressAt = now;
}

} // namespace

HybridRun BeginHybrid(double now, float distance, bool ordered) noexcept
{
    HybridRun run;
    Restart(run, now, distance);
    if (ordered)
    {
        run.orders = 1;
        run.ringExit = true;
    }
    return run;
}

void NoteHybridOrderAtStart(HybridRun &run, double now, float distance, float ring) noexcept
{
    ++run.orders;
    run.ringExit = !run.released && distance > ring;
    Restart(run, now, distance);
}

HybridMove StepHybrid(HybridRun &run, const HybridSeen &seen, double now) noexcept
{
    if (seen.distance <= run.bestDistance - kHybridProgress)
    {
        run.bestDistance = seen.distance;
        run.progressAt = now;
    }
    if (seen.ordered)
    {
        if (run.ringExit && seen.distance <= seen.ring)
        {
            run.ringExit = false;
            run.released = true;
            Restart(run, now, seen.distance);
            return HybridMove::Release;
        }
        return HybridMove::Keep;
    }
    // No order standing: one let go elsewhere has nothing left to let go.
    run.ringExit = false;
    if (run.orders < kHybridMaxOrders && now - run.progressAt >= seen.stuckSeconds)
    {
        ++run.orders;
        run.ringExit = !run.released && seen.distance > seen.ring;
        Restart(run, now, seen.distance);
        return HybridMove::Order;
    }
    return HybridMove::Keep;
}

} // namespace fhu

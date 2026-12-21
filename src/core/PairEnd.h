#pragma once
// The end of a pair. Animation Injector puts a pair's exit into its clips, an
// event a little before their end, and the graph leaves the pair on it. On
// Skyrim 1.5.97 that event never comes (1.2.0, seen in play 2026-12-21): the
// clips play out and both stand frozen in the last pose until Animation
// Injector's own limit of 15 s breaks the pair off. The same event sent to the
// two of them ends it as it should (played the same day), so it is sent by us.
// No Skyrim.

#include <string>
#include <string_view>

namespace fhu
{

// How long after the exit's time a pair still on is taken for a stuck one.
inline constexpr float kPairOverdue = 0.8f;

// The event that ends the pair begun by `start`, by the names in
// FollowerHelpUp.xml (FHUP_HelpUpX starts FHUP_PairX) and Animation Injector's
// own way of naming; empty when `start` is not one of ours.
inline std::string PairExitEvent(std::string_view start)
{
    constexpr std::string_view ours = "FHUP_HelpUp";
    if (!start.starts_with(ours))
        return {};
    return "AI_FollowerHelpUp_FHUP_Pair" + std::string{start.substr(ours.size())} + "_Exit";
}

// `played` and `exitAt`: seconds since the pair began.
[[nodiscard]] constexpr bool LetPairGo(float played, float exitAt, bool injectorEndsIt) noexcept
{
    return played >= (injectorEndsIt ? exitAt + kPairOverdue : exitAt);
}

} // namespace fhu

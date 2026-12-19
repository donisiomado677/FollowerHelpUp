#pragma once
// Whether the paired animation is worth asking for: Animation Injector may be
// there and play nothing of ours (too old a version, our files not taken), and
// then every help up would move the helper about for nothing. Three refused
// with not one played, and it is left alone until the game is started again
// (the user, 2026-12-19). One played proves that it can: refusals after that
// are of the place. No Skyrim.

namespace fhu
{

inline constexpr int kRefusalsAllowed = 3;

struct PairRefusals
{
    int refused{0};
    bool played{false};

    void Played() noexcept { played = true; }
    // True when this was the one too many.
    bool Refused() noexcept { return !played && ++refused == kRefusalsAllowed; }
    [[nodiscard]] bool GivenUp() const noexcept { return !played && refused >= kRefusalsAllowed; }
};

} // namespace fhu

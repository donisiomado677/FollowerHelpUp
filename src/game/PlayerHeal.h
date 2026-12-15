#pragma once
// A follower's healing spell on the player down by the own fall stands them
// up, as a helper's raise would -- the spell is the help, so long as it is
// meant to heal: one that gives a tenth of their health or more in all, and
// is cast, not an ability, perk or aura (those trickle a few points on the
// party every few seconds). Followers are left to the engine.
// Seen in play 2026-12-15: Lydia's Heal Other left her hand seven times at
// the downed player and their health did not move once (-30 before and
// after), while the same spell stood Jenassa up. So every hit and every
// magic effect on the downed player is written to the log too, to show
// where such a heal is lost.

#include <cstdint>
#include <optional>
#include <string>

namespace fhu::game
{

// Listen for hits and magic effects on the player. Once, at data loaded.
void InstallPlayerHeal();

struct HealOnPlayer
{
    std::uint32_t casterId{0};
    std::string effect;
};

// A follower's healing effect laid on the player down by the own fall in
// the last moment, taken once. Game thread.
[[nodiscard]] std::optional<HealOnPlayer> TakeHealOnPlayer();

// A load: nothing is pending. Any thread.
void ForgetHealOnPlayer();

} // namespace fhu::game

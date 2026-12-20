#include "game/PlayTime.h"

#include "core/PlayClock.h"
#include "game/Partners.h"
#include "game/PlayerDown.h"
#include "game/PlayerPulse.h"

#include <chrono>
#include <mutex>

namespace fhu::game
{

namespace
{

std::mutex g_clockLock;
PlayClock g_clock;

// Whether the game is going on. A menu that pauses it is one way it is not;
// another is time frozen with no menu at all (the console's `tfc 1`),
// where everyone stands still and an attempt must not grow old meanwhile.
[[nodiscard]] bool GameGoesOn(double realSeconds)
{
    if (auto *ui = RE::UI::GetSingleton(); ui && ui->GameIsPaused())
    {
        HoldPlayerDownClock();
        return false;
    }
    if (const auto *main = RE::Main::GetSingleton(); main && main->GetRuntimeData().freezeTime)
    {
        HoldPlayerDownClock();
        return false;
    }
    // A mod that holds the player down may stop their update (Death Alternative
    // turns their AI off): the game still runs for the follower coming over.
    if (PlayerDown())
        return true;
    // So may Shadow of Skyrim's hold, and one told of over the API.
    if (ShadowOfSkyrimHolds() || PartnerHolds(RE::PlayerCharacter::GetSingleton()))
        return true;
    // Not paused, and still not running: the end of a load, behind the fade,
    // where the player is not updated yet (core/PlayClock.h, PulseFelt).
    return PulseFelt(realSeconds, LastPlayerPulse(), PlayerPulseKnown());
}

} // namespace

PlayTime ReadPlayTime()
{
    const std::chrono::duration<double> real = std::chrono::steady_clock::now().time_since_epoch();
    PlayTime time;
    time.running = GameGoesOn(real.count());
    const std::scoped_lock lock(g_clockLock);
    time.seconds = g_clock.Advance(real.count(), time.running);
    return time;
}

} // namespace fhu::game

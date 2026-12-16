#pragma once
// Every number of the mod a player may set outside the game: one struct, its
// defaults here, and the text of FollowerHelpUp.ini turned into it. The game
// side reads the file and logs the notes (game/Settings.cpp); what the text
// means is decided here, where a wrong number can be tested. No Skyrim.
//
//   [HelpUp]
//   DefaultRunDistance = 1536
//   [Balance]
//   HoldSeconds = 3
//
// A value that cannot be read, or that makes no sense, leaves the default
// standing and adds a note. The parser never fails: a broken file is the
// defaults and a list of what was wrong with it.

#include "core/HybridRun.h"

#include <string>
#include <string_view>
#include <vector>

namespace fhu
{

// How far a follower may be asked to run to someone down, in game units
// (1536 is about 22 m). Zero: this follower never helps.
inline constexpr float kRunDistanceMin = 0.0f;
inline constexpr float kRunDistanceMax = 3072.0f;
inline constexpr float kRunDistanceDefault = 1536.0f;

struct Settings
{
    // [General]
    bool enabled{true};
    std::string logLevel{"info"}; // debug, info, warn, error

    // [HelpUp]
    // The run distance of every follower the player has not given one of
    // their own in the menu (core/Distances.h).
    float defaultRunDistance{kRunDistanceDefault};

    // [Balance] -- the numbers of a raise, as a player writes them: seconds
    // and whole percents. A number outside its range is brought to the
    // nearest end of it, with a note. core/HelpUp.h (StyleOf) turns them
    // into what the rule runs on.
    double holdSeconds{3.0};          // 0.5 to 10: time by the fallen, in all
    float raiseHealthPercent{30.0f};  // 5 to 90: health the one raised stands with
    float staminaCostPercent{30.0f};  // 0 to 100: of the helper's maximum stamina
    float coverPercent{50.0f};        // 0 to 100: of the damage taken while holding, given back
    float retreatHealthPercent{25.0f}; // 0 to 90: under it the helper lets go
    double restSeconds{5.0};          // 0 to 30: after an attempt given up
    bool oncePerFight{true};          // each follower is helped up once a fight
    // 5 to 60: how long the player down by the own fall waits for a helper
    // before they die after all (core/OwnFall.h).
    double fallWaitSeconds{20.0};

    // [Probe] -- a test of stability-7 (game/RunOrder.h): whether a helper
    // on the way to the fallen player is ordered there by a package the
    // combat AI cannot overrule. 0 never, 1 once a helper has stalled on the
    // way this fall, 2 on every run to the player, 3 as 2 and the helper's
    // combat is ended whenever they are in it under the order, 4 as 3
    // without the package: their combat ended, nothing else. 5, the hybrid
    // (stability-16, core/HybridRun.h): the combat area leads them first,
    // the order of 3 takes over once they are stuck, and lets go inside
    // the ring below.
    int runOrder{5};
    // RunOrder 5: the ring round the fallen player inside which the order
    // lets go and the area leads them the rest of the way, in units, 200
    // (the reach: never before arrival) to 2000.
    float hybridRing{kHybridRingDefault};
    // stability-14: 1 has a helper with a shield in hand sprint to the
    // fallen player under the order with the shield raised, as the player's
    // Shield Charge does (game/ShieldRun.h); the look only, nobody is pushed.
    int shieldRun{0};

    friend bool operator==(const Settings &, const Settings &) = default;
};

// The settings a file's text describes. `notes` gains one line for each thing
// that was not understood or not accepted; an empty text is the defaults and
// no notes.
[[nodiscard]] Settings ParseSettings(std::string_view iniText, std::vector<std::string> &notes);

// The same, read over `settings` instead of the defaults: what the text says
// replaces what was there, the rest stays. A value it gets wrong leaves the
// one before standing, with a note.
[[nodiscard]] Settings ParseSettingsOver(Settings settings, std::string_view iniText,
                                         std::vector<std::string> &notes);

// The menu's balance file read over `settings`: only its [Balance] values
// are taken. Anything else in it (a section copied in by hand) is read for
// its notes and left out, so the file cannot switch the mod off or change a
// probe (game/Settings.cpp).
[[nodiscard]] Settings ParseBalanceOver(Settings settings, std::string_view iniText,
                                        std::vector<std::string> &notes);

// The file's text with every [Balance] value set to `settings`' -- what the
// menu's Balance page saves. Nothing else moves: comments, the other
// sections, the order, the line ends and a byte-order mark stay as they are.
// A key the text lacks is added at the end of [Balance]; a text without the
// section gains it at its end.
[[nodiscard]] std::string WithBalance(std::string_view iniText, const Settings &settings);

// `from`'s [Balance] put into `to`; the rest of `to` stays.
void CopyBalance(Settings &to, const Settings &from) noexcept;

} // namespace fhu

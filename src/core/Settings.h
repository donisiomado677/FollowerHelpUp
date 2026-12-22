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

#include "core/Keys.h"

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
    // 0 to 10: how often each of the party is helped up in one fight; 0 is no
    // limit. Until 0.6.0 a yes or no, OncePerFight (Settings.cpp reads it still).
    int raisesPerFight{3};
    // A fallen follower nobody has helped up stays down until the fight is
    // over; off, the engine stands them up as their health comes back.
    bool stayDown{true};
    // 5 to 60: how long the player down by the own fall waits for a helper
    // before they die after all (core/OwnFall.h).
    double fallWaitSeconds{20.0};
    // With Animation Injector: a raise plays its animation (game/HelpUpPair.h).
    // Off: the fallen is raised as the ring fills, as without it.
    bool animations{true};
    // What the player presses to help up once the ring is full, by name in
    // the file (core/Keys.h); 0 is none. Not balance, but kept with it: the
    // menu writes this one section alone.
    int helpKey{KeyNamed("X")};
    int helpButton{ButtonNamed("A")};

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
// menu's Settings page saves. Nothing else moves: comments, the other
// sections, the order, the line ends and a byte-order mark stay as they are.
// A key the text lacks is added at the end of [Balance]; a text without the
// section gains it at its end. A line of a key an older version wrote goes:
// what it said is in `settings` by now, under the key of today.
[[nodiscard]] std::string WithBalance(std::string_view iniText, const Settings &settings);

// `from`'s [Balance] put into `to`; the rest of `to` stays.
void CopyBalance(Settings &to, const Settings &from) noexcept;

} // namespace fhu

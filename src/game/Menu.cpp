#include "game/Menu.h"

#include "core/Distances.h"
#include "core/Keys.h"
#include "core/OwnFall.h"
#include "game/Glow.h"
#include "game/HelpUp.h"
#include "game/HelpUpPair.h"
#include "game/Log.h"
#include "game/OwnFall.h"
#include "game/PlayerDown.h"
#include "game/RunOrder.h"
#include "game/Settings.h"
#include "game/State.h"
#include "game/Tick.h"

#include <SKSEMenuFramework.h>

#include <cmath>
#include <cstddef>
#include <span>
#include <string>
#include <vector>

namespace fhu::game
{

namespace
{

namespace Im = ImGuiMCP;

// A grey line under a control, wrapped to the page.
void Note(const std::string &text)
{
    Im::PushTextWrapPos(0.0f);
    Im::TextDisabled("%s", text.c_str());
    Im::PopTextWrapPos();
}

// A list of keys by name; true when another is picked.
bool KeyChoice(const char *label, std::span<const NamedKey> keys, int &code)
{
    int at = 0;
    for (std::size_t i = 0; i < keys.size(); ++i)
        if (keys[i].code == code)
            at = static_cast<int>(i);
    Im::SetNextItemWidth(Im::GetFontSize() * 8.0f);
    const std::string shown{keys[static_cast<std::size_t>(at)].name};
    bool picked = false;
    if (Im::BeginCombo(label, shown.c_str()))
    {
        for (const NamedKey &key : keys)
            if (Im::Selectable(std::string{key.name}.c_str(), key.code == code) && key.code != code)
            {
                code = key.code;
                picked = true;
            }
        Im::EndCombo();
    }
    return picked;
}

// What the player presses once the ring is full. Kept for every save, with
// the balance (core/Settings.h).
void KeyChoices()
{
    Settings changed = CurrentSettings();
    const bool key = KeyChoice("Key", Keys(), changed.helpKey);
    const bool button = KeyChoice("Gamepad button", Buttons(), changed.helpButton);
    if (changed.helpKey == 0 && changed.helpButton == 0)
        Note("With no key: once the ring is full, stand still in front of them or at their side for a second.");
    else
        Note("Pressed once the ring is full, in front of them or at their side: you help them up. The game does not "
             "get that press. In first person there is no animation, they just stand up.");
    if (!key && !button)
        return;
    const bool wrote = SaveBalance(changed);
    ApplyBalance();
    log::info("menu: the key to help up: {}, on a gamepad {}{}", KeyName(changed.helpKey),
              ButtonName(changed.helpButton), wrote ? "" : " (NOT written to FollowerHelpUp_Balance.ini)");
}

// Drawn by the framework on its own thread, every frame the page is open:
// it reads the followers the tick last saw (game/State.h) and never the
// game's actors. The state lock is held for the whole of it.
void __stdcall Render()
{
    // The page is being looked at: the tick, asleep unless someone is down,
    // takes one look so that the list below is who is with the player now.
    RouseTick();

    const auto lock = LockState();

    const float iniDistance = CurrentSettings().defaultRunDistance;
    const std::vector<RosterRow> &roster = Roster();

    if (!CurrentSettings().enabled)
    {
        Im::TextWrapped("%s", "Follower Help Up is turned off (Enabled = false in SKSE\\Plugins\\FollowerHelpUp.ini). "
                              "Set it to true and load a save.");
        return;
    }

    // Shown only with a supported defeat mod: without one the player is never
    // down, and the switch would do nothing (what to set in it: Compatibility).
    if (AnyDefeatModLoaded())
    {
        bool helpPlayer = CurrentDistances().helpPlayer;
        if (Im::Checkbox("Followers help you up", &helpPlayer))
        {
            CurrentDistances().helpPlayer = helpPlayer;
            log::info("menu: followers help the player up: {}", helpPlayer ? "on" : "off");
        }
        Note("When your defeat mod puts you down. See Compatibility for its settings.");
    }
    // Without any death-alternative mod: the mod's own, off unless chosen
    // (game/OwnFall.h).
    else if (!AnyDeathModPresent())
    {
        // After a load that failed the switch stays off until a game is
        // loaded: said instead of a box that would show the save's choice.
        bool ownFall = CurrentDistances().ownFall;
        if (OwnFallLoadUnfinished())
            Note("Fall instead of dying: off until a game is loaded (the last load did not finish).");
        else if (Im::Checkbox("Fall instead of dying", &ownFall))
        {
            CurrentDistances().ownFall = ownFall;
            SetOwnFallSwitch(ownFall);
            log::info("menu: the player's own fall: {}", ownFall ? "on" : "off");
        }
        Note(fmt::format("A killing blow puts you down instead. A follower can help you up, a healing spell can, and "
                         "you stand up once your followers win the fight. With nobody helping you up for {:.0f} s in "
                         "all, or every follower in the fight down too, you die; outside a fight (a fall, a trap) "
                         "you die all the same. "
                         "Switching this off while down ends the fall.",
                         CurrentSettings().fallWaitSeconds));
    }
    bool playerHelps = CurrentDistances().playerHelps;
    if (Im::Checkbox("You help followers up", &playerHelps))
    {
        CurrentDistances().playerHelps = playerHelps;
        log::info("menu: the player helps followers up: {}", playerHelps ? "on" : "off");
    }
    Note("Stand by a downed follower until the ring fills. Costs stamina, as it does for them.");
    bool glow = CurrentDistances().glow;
    if (Im::Checkbox("Followers glow", &glow))
    {
        CurrentDistances().glow = glow;
        SetGlowOn(glow);
        log::info("menu: followers glow: {}", glow ? "on" : "off");
    }
    Note("Gold on helper and fallen while a help up holds. A moment of green on a follower too tired to help "
         "someone up, of red on one too hurt to.");
    Im::Separator();

    Im::TextUnformatted("Run distance");
    Note("How far each follower will run to help someone up. Off: never.");
    if (roster.empty())
        Im::TextUnformatted("No followers nearby. Followers told to wait show up when they rejoin you.");

    for (std::size_t i = 0; i < roster.size(); ++i)
    {
        const RosterRow &row = roster[i];
        const float distance = CurrentDistances().For(row.key, iniDistance);
        const bool own = CurrentDistances().Has(row.key);
        // The slider shows the distance as it is; a number typed into the
        // ini between two stops is not rounded until the slider is moved.
        const std::string label = RunDistanceLabel(distance);
        int step = RunDistanceStep(distance);

        // By place in the list: two of the same follower (a console copy)
        // share a key.
        Im::PushID(static_cast<int>(i));
        Im::SetNextItemWidth(Im::GetFontSize() * 14.0f);
        // The label is the slider's whole text: no number of its own, and no
        // typing one in, which would be read as a count of stops.
        const bool moved =
            Im::SliderInt("##run", &step, 0, kRunDistanceSteps, label.c_str(),
                          Im::ImGuiSliderFlags_AlwaysClamp | Im::ImGuiSliderFlags_NoInput);
        if (moved && RunDistanceAtStep(step) != distance)
            CurrentDistances().Set(row.key, row.name, RunDistanceAtStep(step));
        if (Im::IsItemDeactivatedAfterEdit())
            log::info("menu: {} [{}] runs {} now", row.name, row.key,
                      RunDistanceLabel(CurrentDistances().For(row.key, iniDistance)));
        Im::SameLine(0.0f, -1.0f);
        Im::TextUnformatted(row.name.c_str());
        if (!own)
        {
            Im::SameLine(0.0f, -1.0f);
            Im::TextDisabled("%s", "(default)");
        }
        Im::PopID();
    }

    Im::Separator();
    Note(fmt::format("Followers you have not set use the default: {}.", RunDistanceLabel(iniDistance)));
}

// The help-up animation: on or off, the player's key for it, and whether what
// plays it was found (game/HelpUpPair.h).
void __stdcall RenderAnimations()
{
    const auto lock = LockState();
    if (!CurrentSettings().enabled)
    {
        Im::TextWrapped("%s", "Follower Help Up is turned off (Enabled = false in SKSE\\Plugins\\FollowerHelpUp.ini).");
        return;
    }
    Settings changed = CurrentSettings();
    if (Im::Checkbox("Help-up animations", &changed.animations))
    {
        const bool wrote = SaveBalance(changed);
        ApplyBalance();
        log::info("menu: the help-up animations: {}{}", changed.animations ? "on" : "off",
                  wrote ? "" : " (NOT written to FollowerHelpUp_Balance.ini)");
    }
    Note("Once the ring is full, the helper takes the fallen by the hand and pulls them up. Off: they stand up as the "
         "ring fills, and you press nothing. A help up already under way is finished first.");
    const PairsFound found = WhatPairsFound();
    if (changed.animations && found.injector && found.gameFits && !found.givenUp)
        KeyChoices();
    Im::Separator();

    if (!found.injector)
    {
        Im::TextUnformatted("Animation Injector: not found");
        Note("The animations are played by the mod Animation Injector. Without it everyone is helped up without one.");
        return;
    }
    Im::TextUnformatted(
        fmt::format("Animation Injector: {}", found.version.empty() ? "found" : found.version + " found").c_str());
    if (found.tooOld)
        Note("This version is too old for the animations: they need 1.1.0 or later.");
    if (!found.gameFits)
        Note("The animations are not for this version of the game.");
    if (found.filesMissing == 0)
        Im::TextUnformatted("Animation files: all there");
    else
    {
        Im::TextUnformatted(fmt::format("Animation files: {} of {} not found", found.filesMissing, found.files).c_str());
        Note(fmt::format("The first of them: {}. Install Follower Help Up again.", found.firstMissing));
    }
    if (found.givenUp)
        Note("Animation Injector is there but did not play the animation three times in a row. Everyone is helped up "
             "without it until you start the game again. AnimationInjector.log says why.");
    else if (found.played)
        Im::TextUnformatted("Played since the game was started: yes");
}

// The defeat mods found in this load order, and what to set in each. Only
// those found: a list of every supported one would read as if they worked
// together.
void __stdcall RenderCompatibility()
{
    std::size_t found = 0;
    for (const DefeatMod &mod : SupportedDefeatMods())
    {
        if (!mod.loaded)
            continue;
        if (found++ != 0)
            Im::Separator();
        Im::Text("%s detected", mod.name);
        Note(mod.advice);
    }
    if (found == 0)
    {
        Im::TextWrapped("%s", "No supported defeat mod detected.");
        Note("Followers help each other up, and you can help them. With a supported defeat mod installed, they "
             "help you up too.");
    }
    else if (found > 1)
    {
        Im::Separator();
        Note("More than one defeat mod is installed. They are meant to be used one at a time.");
    }
    // Said only in the log until rc3 (review of rc1).
    if (const std::string trouble = RunOrderSourceTrouble(); !trouble.empty())
    {
        Im::Separator();
        Note(trouble);
    }
}

// The numbers of a raise, as the ini's [Balance] has them: moved here, they
// are written to the menu's balance file, FollowerHelpUp_Balance.ini, and
// taken by the mod (game/Settings.h, SaveBalance).
// What is being dragged is kept apart until the slider is let go, so that a
// drag is one write.
Settings g_balanceEdit;
bool g_balanceDirty = false;

// A slider of whole percents. True once it is let go after a change.
bool PercentSlider(const char *label, const char *note, float &value, int least, int most)
{
    int whole = static_cast<int>(std::lround(value));
    Im::PushID(label);
    Im::SetNextItemWidth(Im::GetFontSize() * 14.0f);
    if (Im::SliderInt("##percent", &whole, least, most, "%d%%",
                      Im::ImGuiSliderFlags_AlwaysClamp | Im::ImGuiSliderFlags_NoInput) &&
        static_cast<float>(whole) != value)
    {
        value = static_cast<float>(whole);
        g_balanceDirty = true;
    }
    const bool done = Im::IsItemDeactivatedAfterEdit();
    Im::SameLine(0.0f, -1.0f);
    Im::TextUnformatted(label);
    Im::PopID();
    Note(note);
    return done;
}

// A slider of seconds, in halves or (`whole`) in whole seconds. True once it
// is let go after a change.
bool SecondsSlider(const char *label, const char *note, double &value, double least, double most, bool whole = false)
{
    const double per = whole ? 1.0 : 2.0;
    int stop = static_cast<int>(std::lround(value * per));
    const std::string shown = whole ? fmt::format("{} s", stop) : fmt::format("{:.1f} s", stop / per);
    Im::PushID(label);
    Im::SetNextItemWidth(Im::GetFontSize() * 14.0f);
    if (Im::SliderInt("##seconds", &stop, static_cast<int>(std::lround(least * per)),
                      static_cast<int>(std::lround(most * per)), shown.c_str(),
                      Im::ImGuiSliderFlags_AlwaysClamp | Im::ImGuiSliderFlags_NoInput) &&
        stop / per != value)
    {
        value = stop / per;
        g_balanceDirty = true;
    }
    const bool done = Im::IsItemDeactivatedAfterEdit();
    Im::SameLine(0.0f, -1.0f);
    Im::TextUnformatted(label);
    Im::PopID();
    Note(note);
    return done;
}

void __stdcall RenderBalance()
{
    const auto lock = LockState();
    if (!CurrentSettings().enabled)
    {
        Im::TextWrapped("%s", "Follower Help Up is turned off (Enabled = false in SKSE\\Plugins\\FollowerHelpUp.ini).");
        return;
    }
    // Nothing being dragged: what the mod runs on, which a load may have changed.
    if (!g_balanceDirty)
        g_balanceEdit = CurrentSettings();
    Settings &b = g_balanceEdit;

    Note("The numbers of a help up, for every save: they are kept in FollowerHelpUp_Balance.ini, which an update of the mod leaves alone. A help up already under "
         "way finishes on the numbers it began with; the rest is taken at once.");
    Im::Separator();

    bool done = false;
    done |= SecondsSlider("Time by the fallen", "How long the helper stays by them. A knock pauses it, it adds up.",
                          b.holdSeconds, 0.5, 10.0);
    done |= PercentSlider("Health on standing", "What the one raised stands with, of their maximum.",
                          b.raiseHealthPercent, 5, 90);
    done |= PercentSlider("Stamina cost", "What a raise costs the helper, of their maximum. A follower with less "
                                          "does not go -- except to you: they pay what they have.",
                          b.staminaCostPercent, 0, 100);
    done |= PercentSlider("Cover while helping", "How much of the damage a helper takes by the fallen, or on the way to "
                                                 "you when you are down, is given back.",
                          b.coverPercent, 0, 100);
    done |= PercentSlider("Too hurt to help under", "A follower under this health does not go, and lets go.",
                          b.retreatHealthPercent, 0, 90);
    done |= SecondsSlider("Rest after a failed attempt", "Before the same follower tries again. Not when it is you who is down.",
                          b.restSeconds, 0.0, 30.0);
    if (Im::Checkbox("Once a fight", &b.oncePerFight))
    {
        g_balanceDirty = true;
        done = true;
    }
    Note("Each of the party is helped up once a fight. Off: as often as they fall.");
    Im::Separator();
    // Only where the own fall can be had at all, as its switch on Settings.
    if (!AnyDefeatModLoaded() && !AnyDeathModPresent())
    {
        done |= SecondsSlider("Fallen: wait for a helper",
                              "With \"Fall instead of dying\": how long you lie there with nobody by you before you "
                              "die after all; the time a helper stands by you is not counted. Taken at once.",
                              b.fallWaitSeconds, 5.0, 60.0, /*whole*/ true);
        Im::Separator();
    }
    if (Im::Button("Reset to defaults"))
    {
        // The animations and their key are not balance, and not on this page.
        Settings defaults;
        defaults.animations = b.animations;
        defaults.helpKey = b.helpKey;
        defaults.helpButton = b.helpButton;
        CopyBalance(b, defaults);
        g_balanceDirty = true;
        done = true;
    }

    if (done && g_balanceDirty)
    {
        g_balanceDirty = false;
        const bool wrote = SaveBalance(b);
        ApplyBalance();
        log::info("menu: balance -- {:.1f} s by the fallen, {:.0f}% health, {:.0f}% stamina, cover {:.0f}%, too hurt "
                  "under {:.0f}%, rest {:.1f} s, {}, the fallen player waits {:.1f} s{}",
                  b.holdSeconds, b.raiseHealthPercent, b.staminaCostPercent, b.coverPercent, b.retreatHealthPercent,
                  b.restSeconds, b.oncePerFight ? "once a fight" : "as often as they fall", b.fallWaitSeconds,
                  wrote ? "" : " (NOT written to FollowerHelpUp_Balance.ini)");
    }
}

} // namespace

void InstallMenu()
{
    // Required (README); still, without it the mod loads and carries on with the ini's distance.
    if (!SKSEMenuFramework::IsInstalled())
    {
        log::warn("menu: SKSE Menu Framework is not installed -- it is required: without it there is no settings "
                  "page, and nothing can be switched off in game");
        return;
    }
    SKSEMenuFramework::SetSection("Follower Help Up");
    SKSEMenuFramework::AddSectionItem("Settings", Render);
    SKSEMenuFramework::AddSectionItem("Balance", RenderBalance);
    SKSEMenuFramework::AddSectionItem("Animations", RenderAnimations);
    SKSEMenuFramework::AddSectionItem("Compatibility", RenderCompatibility);
    log::info("menu: pages \"Follower Help Up / Settings\", \"Balance\", \"Animations\" and \"Compatibility\" "
              "registered with SKSE Menu Framework");
}

} // namespace fhu::game

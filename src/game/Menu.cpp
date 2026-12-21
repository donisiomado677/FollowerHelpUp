#include "game/Menu.h"

#include "core/Distances.h"
#include "core/Keys.h"
#include "core/OwnFall.h"
#include "game/DownCamera.h"
#include "game/Glow.h"
#include "game/HelpUp.h"
#include "game/HelpUpPair.h"
#include "game/Log.h"
#include "game/OwnFall.h"
#include "game/Partners.h"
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

// In place of every page while the ini has the mod off.
void ModOff()
{
    Im::TextUnformatted("Disabled in FollowerHelpUp.ini.");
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
        ModOff();
        return;
    }

    // Shown only with a supported defeat mod, or one that speaks the API: without
    // one the player is never down, and the switch would do nothing (what to set
    // in it: Compatibility).
    if (AnyDefeatModLoaded() || AnyPartnerMod())
    {
        bool helpPlayer = CurrentDistances().helpPlayer;
        if (Im::Checkbox("Followers help you up", &helpPlayer))
        {
            CurrentDistances().helpPlayer = helpPlayer;
            log::info("menu: followers help the player up: {}", helpPlayer ? "on" : "off");
        }
        Note("When your defeat mod knocks you down. See Compatibility for the settings it needs.");
    }
    // Without any death-alternative mod: the mod's own, off unless chosen
    // (game/OwnFall.h).
    else if (!AnyDeathModPresent())
    {
        // After a load that failed the switch stays off until a game is
        // loaded: no box that would show the save's choice.
        bool ownFall = CurrentDistances().ownFall;
        if (!OwnFallLoadUnfinished() && Im::Checkbox("Fall instead of dying", &ownFall))
        {
            CurrentDistances().ownFall = ownFall;
            SetOwnFallSwitch(ownFall);
            log::info("menu: the player's own fall: {}", ownFall ? "on" : "off");
        }
        Note(fmt::format("A killing blow in combat knocks you down instead. You get back up if a follower helps or "
                         "heals you, or once the fight is won. If no one helps within {:.0f} s, you die. You can't "
                         "save while down.",
                         CurrentSettings().fallWaitSeconds));
    }
    // A death-alternative mod this mod does not help with (Compatibility names it).
    else
        Note("Your defeat mod isn't supported: followers help each other up, but not you. See Compatibility.");
    bool playerHelps = CurrentDistances().playerHelps;
    if (Im::Checkbox("You help followers up", &playerHelps))
    {
        CurrentDistances().playerHelps = playerHelps;
        log::info("menu: the player helps followers up: {}", playerHelps ? "on" : "off");
    }
    Note("Stand next to a downed follower until the ring fills. Costs stamina.");
    bool glow = CurrentDistances().glow;
    if (Im::Checkbox("Help-up glow", &glow))
    {
        CurrentDistances().glow = glow;
        SetGlowOn(glow);
        log::info("menu: help up glow: {}", glow ? "on" : "off");
    }
    Note("The helper and the one being helped glow gold while the ring fills.");
    Im::Separator();

    Im::TextUnformatted("Run distance");
    Note("How far each follower will run to help.");
    if (roster.empty())
        Im::TextUnformatted("No followers nearby.");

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
    Note(fmt::format("Default: {}.", RunDistanceLabel(iniDistance)));
}

// The help-up animation: on or off, the player's key for it, and whether what
// plays it was found (game/HelpUpPair.h).
void __stdcall RenderAnimations()
{
    const auto lock = LockState();
    if (!CurrentSettings().enabled)
    {
        ModOff();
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
    Note("Adds help-up animations.");
    const PairsFound found = WhatPairsFound();
    if (changed.animations && found.injector && found.gameFits && !found.givenUp)
        KeyChoices();
    Im::Separator();

    // One line: what plays them, and whether it can (the log has the why).
    const char *status = !found.injector                           ? "not found"
                         : found.tooOld                            ? "needs an update"
                         : !found.gameFits || found.givenUp || found.filesMissing != 0 ? "not working"
                                                                   : "OK";
    Im::TextUnformatted(fmt::format("Animation Injector - Status: {}", status).c_str());
}

// One mod found: its name and its status, and what to set in it if anything.
void FoundMod(std::size_t &shown, const std::string &name, const char *status, const char *note = nullptr)
{
    if (shown++ != 0)
        Im::Separator();
    Im::TextWrapped("%s", fmt::format("{} - Status: {}", name, status).c_str());
    if (note)
        Note(note);
}

// The mods found in this load order that put the player down or take their
// fall, each with its status. Only those found.
void __stdcall RenderCompatibility()
{
    std::size_t shown = 0;
    std::size_t defeat = 0; // mods that put the player down
    for (const DefeatMod &mod : SupportedDefeatMods())
        if (mod.loaded)
        {
            ++defeat;
            FoundMod(shown, mod.name, "OK", mod.advice);
        }
    // Those that speak the API (game/Partners.h).
    for (const std::string &mod : PartnerMods())
    {
        ++defeat;
        FoundMod(shown, mod, "OK");
    }
    for (const std::string &mod : UnsupportedDeathMods())
    {
        ++defeat;
        FoundMod(shown, mod, "not supported");
    }
    if (RevengeRespawnTooOld())
    {
        ++defeat;
        FoundMod(shown, "Revenge and Respawn", "needs 1.4 or later");
    }
    // Mods that take a lost fall of Fall instead of dying instead of death
    // (Revenge and Respawn by its own handshake, the rest by the API's case B):
    // of no use beside a defeat mod, where Fall instead of dying is off.
    std::vector<std::string> takers;
    if (RevengeRespawnPaired())
        takers.emplace_back("Revenge and Respawn");
    else
        takers = TakerMods();
    for (const std::string &mod : takers)
        FoundMod(shown, mod, defeat != 0 ? "not used with a defeat mod" : "OK");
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
        ModOff();
        return;
    }
    // Nothing being dragged: what the mod runs on, which a load may have changed.
    if (!g_balanceDirty)
        g_balanceEdit = CurrentSettings();
    Settings &b = g_balanceEdit;

    bool done = false;
    done |= SecondsSlider("Time to help up", "How long the helper must stay next to them.",
                          b.holdSeconds, 0.5, 10.0);
    done |= PercentSlider("Health after getting up", "Percent of their max health.",
                          b.raiseHealthPercent, 5, 90);
    done |= PercentSlider("Stamina cost", "Percent of the helper's max stamina. Followers short on stamina only help you.",
                          b.staminaCostPercent, 0, 100);
    done |= PercentSlider("Damage healed while helping", "Percent of the damage the helper takes that is healed back.",
                          b.coverPercent, 0, 100);
    done |= PercentSlider("Too hurt to help", "Followers below this health won't help, and stop if they drop below it.",
                          b.retreatHealthPercent, 0, 90);
    done |= SecondsSlider("Cooldown after a failed try", "Before the same follower tries again. No cooldown when you're the one down.",
                          b.restSeconds, 0.0, 30.0);
    if (Im::Checkbox("Once per fight", &b.oncePerFight))
    {
        g_balanceDirty = true;
        done = true;
    }
    Note("Each follower can be helped up once per fight. Off: every time they go down.");
    Im::Separator();
    // Only where the own fall can be had at all, as its switch on Settings.
    if (!AnyDefeatModLoaded() && !AnyDeathModPresent())
    {
        done |= SecondsSlider("Time to wait for help", "Fall instead of dying: how long you stay down before you die.",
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

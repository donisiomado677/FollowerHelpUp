#include "game/OwnFall.h"

#include "core/Distances.h"
#include "core/OwnFall.h"
#include "game/Log.h"
#include "game/PlayerDown.h"
#include "game/PlayerHeal.h"
#include "game/Settings.h"
#include "game/State.h"
#include "game/Tick.h"

#include <atomic>
#include <chrono>
#include <string>

namespace fhu::game
{
namespace
{

// Death-alternative mods this mod does not support, by the file each brings
// (studied 2026-12-12/13, D:\paratruper\knowledge\mods\player-bleedout-mods).
// With any of them the own fall stays off: they decide what a fall is, and
// some write the same essential flag.
constexpr const char *kOtherDeathPlugins[] = {"DeathDefianceSystem.esl", "LastManStanding.esp", "StayInTheFight.esp"};
struct Dll
{
    const wchar_t *file;
    const char *name;
};
constexpr Dll kOtherDeathDlls[] = {{L"PriceOfDefeat.dll", "PriceOfDefeat.dll"},
                                   {L"PlayerSelfRevive.dll", "PlayerSelfRevive.dll"}};

std::atomic<bool> g_otherDeathMod{false};
// The menu's switch, as saved (core/Distances.h), and the mod switched on in
// the ini: read here from the player's update, which takes no lock; told on
// each load and each click, and off from the start of a load to its end.
std::atomic<bool> g_switch{false};
RE::TESQuest *g_brawl{nullptr}; // DGIntimidateQuest, Skyrim.esm 0x47AE6
RE::TESRace *g_werewolf{nullptr};    // WerewolfBeastRace, Skyrim.esm 0xCDD84
RE::TESRace *g_vampireLord{nullptr}; // DLC1VampireBeastRace, Dawnguard.esm 0x283A

// The flag is ours: we set it, and take it off again.
std::atomic<bool> g_owned{false};
// The wait is over and the player is being let die: the flag stays off.
std::atomic<bool> g_dying{false};
std::atomic<bool> g_killedOnce{false};
std::atomic<double> g_killedAt{0.0}; // steady clock
// The switch was turned off: a player lying down by it dies (the way out of
// a fall gone wrong, as Last Man Standing's give-up key).
std::atomic<bool> g_giveUp{false};
// How often the engine took the flag off on its own while it was ours.
std::atomic<int> g_engineCleared{0};
// Taken off for a save: put back on the next frame, said at debug.
std::atomic<bool> g_saved{false};

// The hold while the player lies there by the own fall: the actor's
// no-recovery flag, without which the engine stands a player left alone
// up with full health in about two seconds (own-fall-3, 2026-12-13; Price
// of Defeat sets it every frame for the same reason), and saving switched
// off (Shadow of Skyrim and Death Alternative do the same). Each ours only
// if we set it.
std::atomic<bool> g_holding{false};
std::atomic<bool> g_blockingSaves{false};
std::atomic<int> g_holdLost{0};
// The health at which the engine stands the player up, from the last look:
// healed to it by anything but us (a spell, a potion), the hold lets go.
std::atomic<float> g_standsAt{1.0e9f};
// Let go for a heal this fall: not held again until they are up.
std::atomic<bool> g_healed{false};
// Standing up from the engine's bleedout, the player is healed to full by
// the engine itself, a follower is not (seen 2026-12-13: raised to 113,
// 376 of 376 half a second later). For a while after our raise, health
// above what the raise gave is taken back, once.
std::atomic<float> g_keepTo{-1.0f};
std::atomic<double> g_keepUntil{0.0}; // steady clock
constexpr double kKeepSeconds = 2.0;

// Whose fall it is, settled once on the frame the player goes into bleedout
// and not asked again until they are out of it (found reading the code,
// 2026-12-13: asked afresh each frame, a brawl lost became "ours" the moment
// its quest let the player go, still lying there -- held down with the tick
// asleep, or let die at the wait). Another's: a brawl, or any quest alias
// that makes the player essential itself. And whether they were in combat
// on that frame: a fight, even if it is over by the first look.
std::atomic<bool> g_engineDown{false};
std::atomic<bool> g_fallForeign{false};
std::atomic<bool> g_fallInCombat{false};

OwnFallWait g_wait;
bool g_wasDown{false};
double g_lastSaid{-100.0};

bool SwitchOn()
{
    return g_switch.load();
}

double SteadySeconds()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

RE::PlayerCharacter *Player()
{
    return RE::PlayerCharacter::GetSingleton();
}

// A brawl goes on: the player fills an alias of the brawl quest, whose
// Player alias makes them essential itself (FNAM 0x240). Not IsRunning():
// CommonLib's says yes for a quest merely stopped, and it did so in every
// load of the user's save, with no brawl anywhere (own-fall-1, 2026-12-13).
bool Brawling()
{
    auto *player = Player();
    if (!g_brawl || !player || !g_brawl->IsEnabled())
        return false;
    auto *aliases = player->extraList.GetByType<RE::ExtraAliasInstanceArray>();
    if (!aliases)
        return false;
    RE::BSReadLockGuard guard{aliases->lock};
    for (const auto *instance : aliases->aliases)
        if (instance && instance->quest == g_brawl)
            return true;
    return false;
}

// The quest one of whose aliases makes the player essential itself, if any:
// that quest keeps them alive and stands them up its own way.
const RE::TESQuest *EssentialByAlias()
{
    auto *player = Player();
    auto *aliases = player ? player->extraList.GetByType<RE::ExtraAliasInstanceArray>() : nullptr;
    if (!aliases)
        return nullptr;
    RE::BSReadLockGuard guard{aliases->lock};
    for (const auto *instance : aliases->aliases)
        if (instance && instance->alias && instance->alias->IsEssential())
            return instance->quest;
    return nullptr;
}

// A werewolf or a vampire lord: no bleedout of its own (Last Man Standing
// and Death Alternative leave them alone too).
bool Beast()
{
    auto *player = Player();
    const auto *race = player ? player->GetRace() : nullptr;
    return race && (race == g_werewolf || race == g_vampireLord);
}

// The flag is wanted whenever the own fall is on, a brawl or not: a brawl
// keeps the player alive its own way, and the flag only adds to that.
bool FlagWanted()
{
    return OwnFallOn(SwitchOn(), AnyDeathModPresent(), false, Beast()) && !g_dying.load();
}

// The player's record, as the game holds it in memory. The engine works
// the actor's own flag out afresh every frame from this and from quest
// aliases: set on the actor alone it lived less than a frame (own-fall-1,
// 2026-12-13, 60 times a second), so it goes on the record, as Death
// Alternative, Stay In The Fight and Last Man Standing do -- in memory only,
// and off before every save.
RE::TESNPC *Record(RE::PlayerCharacter *player)
{
    return player ? player->GetActorBase() : nullptr;
}

bool FlagSet(RE::PlayerCharacter *player)
{
    const auto *record = Record(player);
    return record && record->actorData.actorBaseFlags.all(RE::ACTOR_BASE_DATA::Flag::kEssential);
}

bool ActorFlagSet(RE::PlayerCharacter *player)
{
    return player->GetActorRuntimeData().boolFlags.all(RE::Actor::BOOL_FLAGS::kEssential);
}

void SetFlag(RE::PlayerCharacter *player, bool on)
{
    auto *record = Record(player);
    if (!record)
        return;
    auto &flags = player->GetActorRuntimeData().boolFlags;
    if (on)
    {
        record->actorData.actorBaseFlags.set(RE::ACTOR_BASE_DATA::Flag::kEssential);
        flags.set(RE::Actor::BOOL_FLAGS::kEssential); // no frame without it
    }
    else
    {
        record->actorData.actorBaseFlags.reset(RE::ACTOR_BASE_DATA::Flag::kEssential);
        flags.reset(RE::Actor::BOOL_FLAGS::kEssential);
    }
}

// Off, if it is ours to take off.
void TakeFlagOff(const char *why)
{
    auto *player = Player();
    if (!player || !g_owned.exchange(false))
        return;
    SetFlag(player, false);
    log::debug("own fall: essential flag off ({})", why);
}

int LifeState(RE::PlayerCharacter *player)
{
    const auto *state = player->AsActorState();
    return state ? static_cast<int>(state->GetLifeState()) : -1;
}

float Health(RE::PlayerCharacter *player)
{
    auto *owner = player->AsActorValueOwner();
    return owner ? owner->GetActorValue(RE::ActorValue::kHealth) : 0.0f;
}

bool EngineDown(RE::PlayerCharacter *player)
{
    const auto *state = player->AsActorState();
    return state && state->IsBleedingOut() && !player->IsDead();
}

auto &BoolFlags(RE::PlayerCharacter *player)
{
    return player->GetActorRuntimeData().boolFlags;
}

auto &CharGenFlags(RE::PlayerCharacter *player)
{
    return player->GetGameStatsData().byCharGenFlag;
}

// Into bleedout or out of it since the last frame: whose fall it is.
void NoteFall(RE::PlayerCharacter *player)
{
    const bool down = EngineDown(player);
    if (g_engineDown.exchange(down) == down)
        return;
    if (!down)
    {
        g_fallForeign = false;
        g_fallInCombat = false;
        return;
    }
    const bool brawl = Brawling();
    const RE::TESQuest *quest = brawl ? nullptr : EssentialByAlias();
    g_fallForeign = brawl || quest;
    g_fallInCombat = player->IsInCombat();
    if ((brawl || quest) && SwitchOn())
        log::info("own fall: the player is down by another's doing ({}) -- left to it for this fall",
                  brawl ? std::string("a brawl")
                        : fmt::format("an essential alias of quest {:08X}", quest->GetFormID()));
}

// The hold off, what of it is ours.
void LetGo(RE::PlayerCharacter *player, const char *why)
{
    if (!player)
        return;
    const bool held = g_holding.exchange(false);
    if (held)
        BoolFlags(player).reset(RE::Actor::BOOL_FLAGS::kNoBleedoutRecovery);
    const bool blocked = g_blockingSaves.exchange(false);
    if (blocked)
        CharGenFlags(player).reset(RE::PlayerCharacter::ByCharGenFlag::kDisableSaving);
    if (held || blocked)
        log::info("own fall: hold off and saving allowed again ({})", why);
}

// Just up from our raise or a heal: the engine's full heal taken back to
// what was given, once; nothing after the window, nor while still down.
void KeepRaisedHealth(RE::PlayerCharacter *player)
{
    const float keepTo = g_keepTo.load();
    if (keepTo < 0.0f)
        return;
    if (SteadySeconds() > g_keepUntil.load() || player->IsDead())
    {
        g_keepTo = -1.0f;
        return;
    }
    if (EngineDown(player))
        return;
    const float health = Health(player);
    if (health <= keepTo + 1.0f)
        return;
    if (auto *owner = player->AsActorValueOwner())
        owner->DamageActorValue(RE::ActorValue::kHealth, health - keepTo);
    log::info("own fall: the engine healed the player to {:.0f} on standing; taken back to {:.0f}", health, keepTo);
    g_keepTo = -1.0f;
}

// While down by the own fall: held there and no saving; otherwise let go.
// Down by the own fall at the last frame: a heal left pending from a fall
// is forgotten once they stand (harness S4: a heal in the raise's own tick
// stood the player up from the next fall at once).
std::atomic<bool> g_heldLastFrame{false};

void KeepHold(RE::PlayerCharacter *player, bool down)
{
    if (!down)
    {
        // Not while the death is being done: a heal in that window still
        // stands them up, as before (harness S5).
        if (g_heldLastFrame.exchange(false) && !g_dying.load())
            ForgetHealOnPlayer();
        g_healed = false;
        g_standsAt = 1.0e9f;
        LetGo(player, "not down by the own fall");
        return;
    }
    g_heldLastFrame = true;
    if (g_healed.load())
        return;
    if (g_holding.load() && Health(player) >= g_standsAt.load())
    {
        // Healed past the mark by something of the game's (a spell): let
        // the engine stand them up, as it does a follower.
        log::info("own fall: healed to {:.0f} (stands at {:.0f}) -- the engine may stand them up", Health(player),
                  g_standsAt.load());
        g_healed = true;
        g_keepTo = Health(player);
        g_keepUntil = SteadySeconds() + kKeepSeconds;
        LetGo(player, "healed");
        return;
    }
    auto &flags = BoolFlags(player);
    if (!flags.all(RE::Actor::BOOL_FLAGS::kNoBleedoutRecovery))
    {
        if (g_holding.load())
        {
            const int times = ++g_holdLost;
            if (times <= 3 || times % 50 == 0)
                log::warn("own fall: the no-recovery flag was taken off (time {}); put back", times);
        }
        else
        {
            log::info("own fall: holding the player down (no recovery, no saving; save flags were {:#x})",
                      CharGenFlags(player).underlying());
            // The hold ends only by a look: the tick is woken here too,
            // not left to the game's bleedout event alone.
            RouseTick();
        }
        flags.set(RE::Actor::BOOL_FLAGS::kNoBleedoutRecovery);
        g_holding = true;
    }
    auto &chargen = CharGenFlags(player);
    if (!g_blockingSaves.load() && !chargen.all(RE::PlayerCharacter::ByCharGenFlag::kDisableSaving))
    {
        chargen.set(RE::PlayerCharacter::ByCharGenFlag::kDisableSaving);
        g_blockingSaves = true;
    }
}

// The flag off and the kill asked for; the pulse makes sure of it.
void LetDie(RE::PlayerCharacter *player, const char *why)
{
    log::info("own fall: {} -- the player dies", why);
    g_dying = true;
    LetGo(player, why);
    TakeFlagOff(why);
    g_killedOnce = false;
    g_killedAt = SteadySeconds();
    player->KillImpl(nullptr, 0.0f, true, false);
}

} // namespace

void InstallOwnFall()
{
    std::string found;
    if (auto *data = RE::TESDataHandler::GetSingleton())
    {
        for (const char *plugin : kOtherDeathPlugins)
            if (data->LookupModByName(plugin))
                found += fmt::format("{}{}", found.empty() ? "" : ", ", plugin);
        g_brawl = data->LookupForm<RE::TESQuest>(0x47AE6, "Skyrim.esm");
        g_werewolf = data->LookupForm<RE::TESRace>(0xCDD84, "Skyrim.esm");
        g_vampireLord = data->LookupForm<RE::TESRace>(0x283A, "Dawnguard.esm");
    }
    for (const Dll &dll : kOtherDeathDlls)
        if (REX::W32::GetModuleHandleW(dll.file))
            found += fmt::format("{}{}", found.empty() ? "" : ", ", dll.name);
    g_otherDeathMod = !found.empty();
    if (AnyDefeatModLoaded() || !found.empty())
        log::info("own fall: off for good -- a death-alternative mod is installed{}{}",
                  found.empty() ? "" : ": ", found);
    else
        log::info("own fall: can be switched on in the menu (no death-alternative mod installed); brawl quest {}, "
                  "werewolf race {}, vampire lord race {}",
                  g_brawl ? "found" : "NOT found", g_werewolf ? "found" : "NOT found",
                  g_vampireLord ? "found" : "NOT found");
}

bool AnyDeathModPresent() noexcept
{
    return AnyDefeatModLoaded() || g_otherDeathMod.load();
}

bool OwnFallActive()
{
    return OwnFallOn(SwitchOn(), AnyDeathModPresent(), Brawling(), Beast());
}

bool PlayerDownByOwnFall()
{
    auto *player = Player();
    if (!player)
        return false;
    NoteFall(player);
    return OwnFallOn(SwitchOn(), AnyDeathModPresent(), false, Beast()) && EngineDown(player) &&
           !g_fallForeign.load();
}

void KeepOwnFallFlag()
{
    auto *player = Player();
    if (!player)
        return;
    NoteFall(player);
    // Unticked while lying there by it: the fall ends the way a lost one does.
    if (g_giveUp.exchange(false))
    {
        const bool owned = g_owned.load(), down = EngineDown(player), foreign = g_fallForeign.load();
        log::info("own fall: switched off -- flag ours {}, in bleedout {}, down by another's doing {}", owned, down,
                  foreign);
        if (owned && down && !foreign)
            LetDie(player, "the own fall was switched off while down");
    }
    // Asked to die a second ago and still alive: the hard way, once.
    if (g_dying.load() && !player->IsDead() && !g_killedOnce.load() && SteadySeconds() - g_killedAt.load() >= 1.0)
    {
        g_killedOnce = true;
        log::warn("own fall: still alive 1 s after the kill (life state {}) -- killing outright", LifeState(player));
        player->KillImmediate();
    }
    KeepHold(player, PlayerDownByOwnFall() && !g_dying.load());
    KeepRaisedHealth(player);
    if (!FlagWanted())
    {
        TakeFlagOff(g_dying.load() ? "letting the player die" : "the own fall is off");
        return;
    }
    if (FlagSet(player))
    {
        // The record says essential, ours or another's: the engine should
        // follow it on the actor. Counted if it does not.
        if (g_owned.load() && !ActorFlagSet(player))
        {
            const int times = ++g_engineCleared;
            if (times <= 3 || times % 50 == 0)
                log::warn("own fall: the record is essential but the actor is not (time {})", times);
        }
        return;
    }
    if (g_saved.exchange(false))
        log::debug("own fall: essential flag back on after the save");
    else if (g_owned.load())
    {
        const int times = ++g_engineCleared;
        if (times <= 3 || times % 50 == 0)
            log::warn("own fall: something took the record's essential flag off (time {}); put back", times);
    }
    else
        log::info("own fall: essential flag on, on the player's record in memory (health {:.0f})", Health(player));
    SetFlag(player, true);
    g_owned = true;
}

OwnFallEnd StepOwnFall(double now, const OwnFallLook &look)
{
    auto *player = Player();
    if (!player)
        return OwnFallEnd::None;
    const bool down = PlayerDownByOwnFall();
    if (down)
        g_standsAt = look.threshold;
    // In the engine's bleedout with the switch on, and yet not ours: say why, once.
    static bool saidNotOurs = false;
    const bool engineDown = EngineDown(player);
    if (engineDown && SwitchOn() && !down && !saidNotOurs)
        log::info("own fall: the player is in bleedout but not by the own fall -- down by another's doing {}, "
                  "beast form {}, death-alternative mod {}",
                  g_fallForeign.load(), Beast(), AnyDeathModPresent());
    saidNotOurs = engineDown && !down;
    if (down && !g_wasDown)
        log::info("own fall: the player is down (health {:.0f}, stands at {:.0f}, life state {}, in combat {}, in "
                  "combat as they fell {}, party fighting {}, a follower standing {}, every follower down {})",
                  Health(player), look.threshold, LifeState(player), player->IsInCombat(), g_fallInCombat.load(),
                  look.partyFighting, look.followerStanding, look.partyDown);
    if (!down && g_wasDown)
        log::info("own fall: the player is {} after {:.1f} s (health {:.0f}, life state {})",
                  player->IsDead() ? "dead" : engineDown ? "still in bleedout, no longer by the own fall" : "up",
                  g_wait.Since(now), Health(player), LifeState(player));
    // Truly up again (not merely no longer ours, as when the switch went off
    // and the kill is under way): the next fall is a fall again.
    if (g_dying.load() && !engineDown && !player->IsDead())
        g_dying = false;
    // While down, every two seconds: what the engine does with a player held this way.
    if (down && now - g_lastSaid >= 2.0)
    {
        g_lastSaid = now;
        log::info("own fall: down {:.1f} s -- health {:.0f} (stands at {:.0f}), life state {}, essential {}, in "
                  "combat {}, party fighting {}, a follower standing {} (one who fought {}), foes of the fall left "
                  "{}, every follower down {}, nobody to come {}, a helper by them {}, on the way {}, waited {:.1f} "
                  "of {:.0f} s, flag lost {} time(s)",
                  g_wait.Since(now), Health(player), look.threshold, LifeState(player), FlagSet(player),
                  player->IsInCombat(), look.partyFighting, look.followerStanding, look.fighterStanding,
                  look.foesLeft, look.partyDown, look.nobodyToCome, look.helped, look.onTheWay, g_wait.Waited(),
                  look.waitSeconds, g_engineCleared.load());
    }
    g_wasDown = down;

    const OwnFallEnd end = g_wait.Step(
        {.down = down, .helped = look.helped, .partyFighting = look.partyFighting,
         .followerStanding = look.followerStanding, .partyDown = look.partyDown,
         .waitSeconds = look.waitSeconds, .foughtAtFall = g_fallInCombat.load(),
         .fighterStanding = look.fighterStanding, .foesLeft = look.foesLeft, .nobodyToCome = look.nobodyToCome},
        now);
    if (end == OwnFallEnd::Die)
        LetDie(player, g_wait.Death() == OwnFallDeath::Cap         ? "down for the longest a fall may last"
                       : g_wait.Death() == OwnFallDeath::NoFight   ? "no fight in it -- a fall, a trap"
                       : g_wait.Death() == OwnFallDeath::PartyDown ? "every follower in the fight is down too"
                       : g_wait.Death() == OwnFallDeath::NobodyLeft
                           ? "no follower near or in the fight, nobody on the way"
                           : "nobody stood by them in time");
    else if (end == OwnFallEnd::StandUp)
        log::info("own fall: the fight is won and over -- the player stands up ({} of the foes of the fall left, a "
                  "follower who fought standing {})",
                  look.foesLeft, look.fighterStanding);
    return end;
}

void OwnFallBeforeSave()
{
    // Saving should be off while held; should a save come all the same,
    // nothing of the hold may go into it.
    LetGo(Player(), "a save");
    if (g_owned.load())
    {
        TakeFlagOff("a save");
        g_saved = true;
    }
}

void ReleaseOwnFallHold(float standWith)
{
    if (!PlayerDownByOwnFall())
        return;
    // Not held again should the engine take a frame to stand them up.
    g_healed = true;
    g_keepTo = standWith;
    g_keepUntil = SteadySeconds() + kKeepSeconds;
    LetGo(Player(), "raised");
}

// A load began and did not finish (OwnFallLoadUnfinished).
static std::atomic<bool> g_loadUnfinished{false};

void OwnFallBeforeLoad()
{
    g_loadUnfinished = true;
    g_switch = false;
    g_giveUp = false;
    LetGo(Player(), "a load");
    g_standsAt = 1.0e9f;
    g_healed = false;
    g_keepTo = -1.0f;
    g_holdLost = 0;
    TakeFlagOff("a load");
    g_saved = false;
    g_dying = false;
    g_killedOnce = false;
    g_wasDown = false;
    g_engineDown = false;
    g_fallForeign = false;
    g_fallInCombat = false;
    g_wait.Forget();
}

bool OwnFallLoadUnfinished()
{
    return g_loadUnfinished.load();
}

void SetOwnFallSwitch(bool on)
{
    g_switch = on && CurrentSettings().enabled;
    // Off asks the player lying there to die; on again before that is done takes it back.
    g_giveUp = !g_switch.load();
    log::info("own fall: switch {}, in a brawl {}", g_switch.load() ? "on" : "off", Brawling());
}

void OwnFallAfterLoad()
{
    g_loadUnfinished = false;
    g_switch = CurrentDistances().ownFall && CurrentSettings().enabled;
    auto *player = Player();
    if (!player)
        return;
    // Read before the next frame puts ours back: what the save itself brought.
    log::info("own fall: {}; the loaded player's record is essential {}, the actor {}, no-recovery {}, saving off {}, "
              "life state {}, in a brawl {} (brawl quest enabled {})",
              !SwitchOn()             ? "off in this save"
              : AnyDeathModPresent() ? "on in this save but OFF: a death-alternative mod is installed"
                                     : "on in this save",
              FlagSet(player) ? "ON" : "off",
              ActorFlagSet(player) ? "ON" : "off",
              BoolFlags(player).all(RE::Actor::BOOL_FLAGS::kNoBleedoutRecovery) ? "ON" : "off",
              CharGenFlags(player).all(RE::PlayerCharacter::ByCharGenFlag::kDisableSaving) ? "ON" : "off",
              LifeState(player), Brawling(), g_brawl && g_brawl->IsEnabled());
}

} // namespace fhu::game

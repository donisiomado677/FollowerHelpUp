# Follower Help Up for mod authors

What the mod touches in the game, how to get along with it, and how to build it. For players:
[README.md](README.md).

## In short

- One DLL. No plugin file, no Papyrus, no edited records.
- A follower is a player teammate with the keyword `ActorTypeNPC`, alive, not summoned or charmed.
- It sleeps until a follower enters bleedout or the player goes down.
- Nothing of it is in the `.ess`. Run distances and switches are in the SKSE co-save.
- Your mod puts the player or followers down? Followers can help in it: [the API](#the-api-your-fall-our-help).
  Something missing in it, open an [issue](https://github.com/donisiomado677/FollowerHelpUp/issues).

## What it changes in the game

All of it is in memory. Whatever a save could hold is taken off before every save.

| On | What | When |
|---|---|---|
| Helper | a combat area of priority 4, centred on the fallen (radius 100 on the way, 180 by them) | while helping |
| Helper | a copy of their combat style with attack, block, dodge and circling at 0 (`ExtraCombatStyle` and the combat controller's pointer) | on the way |
| Helper | animation events dropped: `staggerStart`, `recoilStart`, `recoilLargeStart`, `blockStart`, `bashStart`, `TKDodge*` | on the way |
| Fallen follower | the no-bleedout-recovery flag, so that they do not stand up alone | while somebody is by them |
| Fallen | the record flag No AI Acquire: the engine takes the downed for a body, and enemies come to loot a weapon | while down |
| Enemies of the fall | a target that is down, or none, is changed to the nearest of your side on their feet | while the player is down |
| Player | essential | as long as *Fall instead of dying* is on |
| Player | no-bleedout-recovery, saving switched off | while down by *Fall instead of dying* |

Forms made at run time (a package, a shader) use the ids `FF3E0800` to `FF3E10FF`.

A raise restores health to the share set in the menu; the engine then stands the actor up.

## If your mod...

**...sets combat styles.** Change the record and nothing clashes: the copy is made from what the
engine answers, and your style is back on arrival. One you set on the actor during the run stays.
If the combat controller holds a style that the engine would not give, or `FightWithMe.dll` is
loaded, the style is never touched. Then the follower runs to the player by a package instead: a copy
of `DefaultFollowPlayerRun` (`0004B040`) with Ignore Combat, put first in their alias package array.
They stay in combat with the combat AI off until they arrive.

**...keeps followers down** with the no-bleedout-recovery flag. The flag is lifted for the raise and
put back.

**...puts the player down.** Supported now:

| Mod | Seen by | Raised by |
|---|---|---|
| Death Alternative | `da_BeginBleedout`, `da_UpdateBleedout` | the mod event `da_StartRecoverSequence` |
| Acheron | the keyword `AcheronDefeated` | `Acheron.RescueActor` |
| Shadow of Skyrim | its quest, and health at 0 or less | restoring health |

With Death Alternative and Acheron the help-up animation starts once the mod has let the player go:
`da_PlayerRecovered`, or the keyword gone. If that takes over 2 seconds, there is no animation.

*Fall instead of dying* stays off with these three and with Death Defiance System, Last Man Standing,
Stay In The Fight, Price of Defeat and Player Self Revive. Any other defeat mod is not noticed: both
would take the same fall. With [the API](#the-api-your-fall-our-help) a mod says so by itself.

**...takes over a lost fall.** Where *Fall instead of dying* would kill the player, Revenge and Respawn
can take them instead. Two globals in `RevengeRespawn.esp` say who does what:

| Global | Value |
|---|---|
| `DefeatRevenge_FhuState` (`81C`) | 1: we hold the player down. 2: the fall is lost, take over. 3, written by that mod: it holds the player itself, we keep out. 0: nothing |
| `DefeatRevenge_FhuTaken` (`81D`) | 1, written by that mod: taken |

Not taken in 45 seconds of play, the player dies. A `RevengeRespawn.esp` without the globals counts as
a defeat mod that is not supported, and *Fall instead of dying* stays off.

## The API: your fall, our help

Your mod puts the player or a follower down and stands them up by its own rules. Followers run over, hold
by them, and the help-up animation plays. Health, potions, timers and prices stay yours. It works by SKSE mod
events, from Papyrus or a DLL: no header, no dependency, and nothing happens where Follower Help Up is not
installed.

### 1. Say that you are there: a file

Ship an empty file named as your mod:

```
Data\SKSE\Plugins\FollowerHelpUp\Partners\My Defeat Mod.txt
```

*Fall instead of dying* then stays off, and the menu's Compatibility page names your mod.

### 2. The events

The sender is always the fallen actor, and the string always your mod's name.

| You send | Number | When |
|---|---|---|
| `FHU_Down` | for how many seconds this holds; 0 means 10 | they are down and may be helped |
| `FHU_Up` | 0 | they begin to get up, controls and AI already back |
| `FHU_Lost` | 0 | the fall goes on another way: blackout, respawn, death |

| You hear | Number | What |
|---|---|---|
| `FHU_Help` | 1 | a helper is on the way |
| | 2 | a helper is by them, the ring fills |
| | 0 | nobody is helping any more |
| `FHU_Raise` | share of their health, 0.3 by default | stand them up now |

- **Say `FHU_Down` again before its seconds run out**, as often as you like. Silence counts as up. The
  seconds stand still while a helper is by them or on the way, so you may stop your own clock on `FHU_Help`.
- **Never just go silent.** If they stand up by themselves say `FHU_Up`, or a helper already near goes on
  with a standing actor until the question is left unanswered.
- **After a load say it again** if they are still down. Nothing of it is kept in the save.
- **On `FHU_Raise` stand them up as you always do, and say `FHU_Up` as you begin.** The animation starts that
  moment, over your own. Over 2 seconds after the question, or with them on their feet already, there is none,
  and none for your falls after it either, until you answer in time once more.
  No answer in 10 seconds: the fall is forgotten until you say `FHU_Down` again.
- Switch saving off while the player lies in a pose (`Game.SetInChargen(true, false, false)` in Papyrus, and all
  three false again as they stand). Once such a save is loaded, their graph refuses the pose for some seconds, and
  they may run on the spot when they are up. In our test, asking for the pose again each frame was enough.
- The health is yours to give. The number is what the player set in our menu.
- Check that the string is your name: another mod may be listening too. Compare without case.
- Keep the fallen from being moved, and end a looping pose before `FHU_Up`, or it will cut the animation.
- Several may be down at once, each with their own events.

### Papyrus

Use `SendModEvent` **on the fallen actor**. Events made with `ModEvent.Create()` never reach a DLL, ours included.

```papyrus
Scriptname MyDefeatPlayerAlias extends ReferenceAlias

String Property ModName = "My Defeat Mod" AutoReadOnly
Bool isDown = False

Event OnInit()
    Listen()
EndEvent

; Registrations do not outlive a load.
Event OnPlayerLoadGame()
    Listen()
    If isDown
        GetActorReference().SendModEvent("FHU_Down", ModName, 10.0)
    EndIf
EndEvent

Function Listen()
    RegisterForModEvent("FHU_Raise", "OnFHURaise")
EndFunction

; Call this where your mod puts the player down.
Function PutDown()
    isDown = True
    ; ...your fall...
    GetActorReference().SendModEvent("FHU_Down", ModName, 10.0)
    RegisterForSingleUpdate(5.0)
EndFunction

Event OnUpdate()
    If isDown
        GetActorReference().SendModEvent("FHU_Down", ModName, 10.0)
        RegisterForSingleUpdate(5.0)
    EndIf
EndEvent

Event OnFHURaise(String eventName, String strArg, Float numArg, Form sender)
    Actor fallen = sender as Actor
    If isDown && strArg == ModName && fallen == GetActorReference()
        isDown = False
        ; ...your way of standing them up, with numArg of their health...
        fallen.SendModEvent("FHU_Up", ModName)
    EndIf
EndEvent
```

Compiled without errors or warnings, against the game's scripts and SKSE's (not run in a game). A DLL that speaks
the API, ours for testing, is in
[testmod/TestDefeat.cpp](testmod/TestDefeat.cpp).

### A DLL

```cpp
SKSE::ModCallbackEvent down{"FHU_Down", "My Defeat Mod", 10.0f, actor};
SKSE::GetModCallbackEventSource()->SendEvent(&down);
```

Add a `BSTEventSink<SKSE::ModCallbackEvent>` to the same source to hear us. `FHU_Help` and `FHU_Raise` come on the
game thread, and you may answer inside the call.

## Game versions

Read and played on **1.6.1170** only. The runner's combat style, the dropped events, the muted combat
AI and the turned enemies are off on every other version. Other 1.6 versions run as 0.4.0 did, with two
things of 0.4.1 on top: No AI Acquire on the fallen, and the cover on the way. On 1.5.97 and VR there is
no run at all, only No AI Acquire. None of this was played there. Every address is in `src/game/Addresses.h`.

## Settings files

In `SKSE\Plugins`:

- `FollowerHelpUp.ini`: the defaults, with a comment for each key.
- `FollowerHelpUp_Balance.ini`: written by the menu, read after the first and wins. No release ships it.

`LogLevel = debug` adds every area, style change and turned enemy to the log.

## The source

`src/core` decides and knows nothing of Skyrim, so it is unit-tested. `src/game` reads and changes
the game.

| File in `src/game` | What |
|---|---|
| `HelpUp` | the attempts: who helps whom, from the run to the raise |
| `CombatArea`, `RunMode`, `RunOrder` | the ways to reach the fallen |
| `FoeTurn` | the enemies around the fallen player |
| `HelpUpPair`, `HelpKey`, `HelpUpRing`, `Glow` | the animation, the key, the ring, the glow |
| `OwnFall`, `PlayerHeal` | *Fall instead of dying* |
| `FallenHold`, `PlayerDown`, `Acheron` | who holds the fallen, and the defeat mods |
| `Partners` | the API |

## Building

Visual Studio 2022 with C++ desktop development, and vcpkg with `VCPKG_ROOT` set. Get the SKSE Menu
Framework header first: [extern/SKSEMenuFramework/README.md](extern/SKSEMenuFramework/README.md).

```powershell
git submodule update --init
```

```powershell
.\tools\build.ps1 -Preset plugin -Test
```

```powershell
.\tools\package.ps1
```

`-TestDefeat` builds the API's test mod too. `-Preset tests` builds and tests `src/core` alone. Licence: GPL-3.0, as the
plugin links CommonLibSSE-NG, which is GPL-3.0-or-later.

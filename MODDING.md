# Follower Help Up for mod authors

What the mod touches in the game, how to get along with it, and how to build it. For players:
[README.md](README.md).

## In short

- One DLL. No plugin file, no Papyrus, no edited records.
- A follower is a player teammate with the keyword `ActorTypeNPC`, alive, not summoned or charmed.
- It sleeps until a follower enters bleedout or the player goes down.
- Nothing of it is in the `.ess`. Run distances and switches are in the SKSE co-save.
- There is no API yet. If your mod needs one, open an
  [issue](https://github.com/donisiomado677/FollowerHelpUp/issues).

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

*Fall instead of dying* stays off with these three and with Death Defiance System, Last Man Standing,
Stay In The Fight, Price of Defeat and Player Self Revive. Any other defeat mod is not noticed: both
would take the same fall. Open an issue to have yours added.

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

`-Preset tests` builds and tests `src/core` alone. Licence: GPL-3.0, as the
plugin links CommonLibSSE-NG, which is GPL-3.0-or-later.

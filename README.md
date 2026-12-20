# Follower Help Up

An SKSE plugin for Skyrim Special Edition. When one of your followers goes down in a
fight (bleedout), another follower runs over through the fight and helps them up.

No scripts, no plugin file (.esp), nothing of its own in your save. A follower who runs to the
fallen stays in combat: the engine's own combat AI is drawn towards them, and on the way it hardly
strikes, blocks or dodges, so that they get there. Beside mods that set a follower's combat style
themselves (Fight With Me), a run to *you* is an order instead (see *The player*).

Followers also help the player up: when a death-alternative mod puts the player down, or, with
none installed, through the mod's own fall, off unless you switch it on (see below).

**Status:** 0.4.0 is the released version, for Skyrim SE 1.6.1170. This source is ahead of it:
*Changes since 0.4.0* are in test builds only. Licence: GPL-3.0.

The mod does nothing while everyone is on their feet. It wakes when the game itself says
one of your followers went into bleedout, works for as long as someone is down or being
helped, and goes back to sleep.

## Changes since 0.4.0 (not released)

On Skyrim 1.6.1170. On other versions runs go as in 0.4.0.

- **Followers run, they do not fight their way over.** On the way to the fallen, you or a follower,
  they use a copy of their own combat style that hardly strikes, shoots, casts, blocks, dodges or
  circles; their own is back as they arrive. A blow they are stuck in is ended, and staggers, blocks
  and dodges (TK Dodge too) are kept off until they are there.
- **They stay in combat all the way.** The order that took a follower out of the fight is no longer
  given in an ordinary run, and a lone follower comes the same way as the rest.
- **Beside Fight With Me**, or any mod whose combat style a follower is fighting by, that style is
  never touched. They run to you by the order, still in combat, and to a follower by the combat
  area alone.
- **Cover on every run**: a follower on the way to another follower gets back the Balance page's
  *Cover* share of what they lose, as by the fallen.
- **Enemies no longer put their weapons away by a downed player** to go up to them. The game took
  the downed for a body to take a better weapon from. Enemies left with nobody to fight turn to your
  followers at once. With a defeat mod whose falls this mod does not help in, nothing of it is done.
- **A follower just raised, or still raising, helps nobody** until the animation is over.
- **A follower held down by another mod's no-recovery flag can be raised** (Nether's Follower
  Framework's *Disable Bleedout Recovery*, Last Man Standing). The flag is put back after. Not yet
  tried in play.
- A follower who got no nearer to you on a run lets another go first.

## Changes in 0.4.0

- **Help-up animations**, with [Animation Injector](https://www.nexusmods.com/skyrimspecialedition/mods/197945)
  installed: once the ring is full, the helper takes the fallen by the hand and pulls them up.
  Followers with followers, followers with you, and you with a follower; seven animations for
  three sides (front, right, left). See *Animations*. Without Animation Injector everything goes
  as in 0.3.5.
- **You help up by a key.** With the animations on, the full ring stays over the follower with a key
  in it (X, or A on a gamepad): bright where you can do it from, dim where you cannot.
- A new page in the menu, **Animations**: a switch, the key, and what was found.

## Changes in 0.3.5

- **Followers get to you.** A follower on the way to you while you are down is drawn through the
  fight as in 0.3.0; one who stands stuck for 3 s (held up, or walking into bodies) is taken out of
  the fight and ordered to run to you, past the enemies, covered on the way. At you, the order ends
  and they fight again at once. Only one follower at a time is ordered, and only while another
  fights on, so the enemies always have someone to fight; a single follower is never ordered. In
  0.3.0 a crowd could keep them from you for a whole minute.
- An order that ends before they reach you (you stood up first, or it did not bring them) sends
  them straight back into the fight with the nearest enemy.
- **The way the game gave up is tried again.** The game drops the area that draws a follower through
  the fight when it finds the way out of reach, and never takes it back up; the follower then stood
  where they were. The mod now switches it back on: at the start of a run, then 1, 2 and 4 s after
  it drops, and no more in that run.
- **Fixed: a follower's healing magic stands you up** from your own fall. In 0.3.0 a healing spell
  on you while you were down did nothing: the game itself does not heal a downed player. Now any
  follower's healing spell does: Heal Other, a healer from a follower framework, a custom healer
  follower. Only a real heal counts: a cast spell worth at least a tenth of your health, not an aura
  or a perk that restores a little at a time, not a fortify. You stand with the Balance page's
  *Health on standing*; the healer pays no stamina, and it does not count as your one help-up per fight.
- **Fixed, your own fall: a fight is won only by those who fought it.** A follower who stood by and
  never fought, with the enemies who put you down still alive, stood you up as having won. Now the
  fight is won when a follower who fought in it stands by you, or when every enemy of it is dead or
  gone, whoever killed them.
- **Fixed, your own fall: nobody to come is not a wait.** With no follower on their feet near you or
  in the fight, and nobody on the way, you lay the whole wait (60 s at a wait of 60). Now you die
  2 s later.
- Enemies fighting your dog or your summon keep the fight going: it no longer reads as won, nor
  does a hold by you end as a fight over, while they fight on.
- A follower who fought for you and was pushed away from you while out of combat (as the order
  leaves them for a moment) is sent back to you.
- With Shadow of Skyrim installed the order is not used (its own revive reads whether your
  followers are in combat): they are drawn over by the combat area, as in 0.3.0.
- **You come first.** When you go down and nobody is on the way to you, a follower who is helping
  another follower up leaves them and runs to you, unless they are a second or less from done
  (then they finish first). The follower they left keeps the time already spent by them.
- **Room to fight while helping up.** On the way the fight holds a helper within 100 units of the
  fallen, so they come well into the ring; once there it gives them 180, so they can step to a
  foe or turn and shoot without leaving the ring of 200.
- A follower helping another is no longer let go as "the fight is over" while enemies fight on.
- Three followers who could not get through no longer take turns while a fourth stands by: who
  failed a fallen most often goes last.
- Heals on you while you are down: a concentration heal (Healing Hands and the like) adds up while
  it lasts; a heal left over from one fall no longer stands you up from the next; a heal whose size
  could not be read counts only together with a hit of that spell, not any blow of that follower.
- Nobody sets out to someone just raised until they are seen on their feet: a defeat mod slow to
  stand you up made the raise paid twice with *once a fight* off.
- The *Compatibility* page says so when another mod changed the package the order is made from.
- Stability: the glows' shaders are kept on ids of the mod's own, clear of the ids a save gives
  your brewed potions and enchanted items (in 0.3.0 they shared them); a long fight with many saves
  no longer leaves an unused combat area on a helper at every save.
- **The menu's balance survives updates.** It is kept in a file of its own,
  `SKSE\Plugins\FollowerHelpUp_Balance.ini`, which no release ships. Updating from 0.3.0, the
  numbers set in the menu are back at their defaults once.
- Unticking *once a fight* takes effect at once.
- A failed load leaves your own fall off, and the menu shows it off; the menu never writes over an ini it could only read in part,
  and a balance file another program kept open at load is named in the log and read before the menu
  writes it.
- Clearer log lines.

## What happens

1. A follower is in bleedout, alive, in the loaded area. Nobody runs to them in the first
   second, so the fall plays out.
2. The nearest follower who can help is chosen: on their feet, in the fight, not already
   helping, with stamina for it (30% of their maximum), and standing no further away than
   their own **run distance**.
3. They run over. The time allowed grows with the distance (4 s plus 1 s per 150 units,
   between 8 and 20 s); a run that gets no closer for 3 s is given up. If the game finds the
   way out of reach and drops the area that draws them, the mod puts it back: at the start of
   the run, then 1, 2 and 4 s after it drops, and no more in that run.
4. Within 200 units of the fallen they have to spend **3 seconds** on their feet, in all.
   A stagger, a knockdown or a step too far stops the count. The count is the fallen's: a
   helper the fight pulls out of reach for 2 s is the helper no more, and whoever comes
   next goes on from where it was. While they hold there the fight keeps them within 180 of
   the fallen, room to go on fighting. On the way and within reach, they are covered:
   **half of the health they lose is given back** to them. While a helper is by them the
   fallen follower does not get up by themself: the game would otherwise stand them up with
   next to no health before the count is through. The moment the helper is gone, it may again.
5. The fallen stands with **30% of their health**. The helper pays **30% of their maximum
   stamina**. A line on the screen says who helped whom.

With SKSE Menu Framework installed, a ring hangs over the place the fallen lies: empty
while the helper runs over, filling during the 3 seconds they hold. One ring for a fallen,
however many are helping them.

**Glow.** While a help up holds, helper and fallen glow gold; it fades when the helper steps
out of reach, or when the fallen stands. A follower who cannot go glows for a moment instead:
green when too tired (not the stamina a raise costs) or still resting after an attempt given
up, red when too hurt. Once for each reason,
never a light that stays on. The switch is *Followers glow* in the menu, on by default.

**Animations.** Optional: they need [Animation Injector](https://www.nexusmods.com/skyrimspecialedition/mods/197945)
(tested with 1.1.7), no Nemesis or Pandora run. When the ring is full, the helper is put by the
fallen's side that suits best, at most a few steps away, and the two play the help up; neither can
be hurt while it plays. Until then a follower fights on as before. Out of a fight mostly the long
animations are picked, in a fight mostly the short ones (3 to 1).

- Where none can be played (steep ground, walls, somebody in the way), the fallen simply
  stands up when the ring is full, as without Animation Injector.
- Third person only: in first person a raise you are part of has no animation.
- Not for creatures, nor for someone a defeat mod holds down. You are pulled up with one from this
  mod's own *Fall instead of dying*.
- The page *Follower Help Up / Animations* has the switch and the key, and says whether Animation
  Injector and the files were found. If it refuses three times and none has played, the mod goes on
  without animations until the game is started again, and the page says so.

The numbers that keep it from being a free revive:

- each follower can be helped up **once per fight** (the fight is over when they have been
  out of combat for 5 s);
- a helper whose own health falls under 25% lets go and fights on, and does not go to
  help at all while that hurt;
- an attempt that gets nowhere is given up after 20 s by the fallen;
- a helper whose attempt failed fights on for 5 s before trying again, and lets another
  go first (who failed a fallen most often goes last);
- one helper per fallen (two may go to you), one fallen per helper.

## The player

**Followers help you up.** Vanilla Skyrim has no downed state for the player, so this works with a
death-alternative mod that puts you down. Supported:

- **Death Alternative - Your Money or Your Life**
- **Acheron**, and **Acheron NG** (the same keyword and rescue call). Acheron decides when you fall:
  if your followers are still fighting the one who beat you, you stay down until helped (or until
  its own recovery), and this mod's followers can raise you; if you were the last one they had to
  beat, Acheron starts its defeat event at once. So keep *Defeat Followers alongside Player* off
  (on, it downs your followers with you, and nobody is left to help), and set *Mid Combat Event
  Chance* to 0% if its in-fight events should not cut a rescue short.
- **Shadow of Skyrim** (in its default alternate-death mode), with its *Bleedout Timer* raised to
  20 s or more (at the default 6 s its defeat event usually starts before a follower arrives) and
  its *Bleedout Style* set to **Animation**: in *Physics* the ragdoll can throw you far, and followers often do not reach you
  before the fight ends (Shadow of Skyrim then stands you up itself once they win)

When one of them puts you down, a follower runs over, the ring fills over you, and when it is full
the mod asks that mod to stand you up, with the same share of health a follower gets.

**How they get to you.** As to a fallen follower: drawn by the combat area, in combat all the way,
with a combat style that runs instead of fighting, and covered (the Balance page's *Cover* share of
what they lose is given back). At you they have their own style again and fight while they hold. One
who comes no closer for 3 s is given up, and another goes first.

**The order.** Where Fight With Me is installed, or a follower is fighting by a combat style some
other mod gave them, the mod leaves that style alone and orders them to run to you, past the
enemies. They stay in combat under it, but their combat AI is off until they arrive, or until the
order is let go. Several may be under it at once. One it does not bring, or who does not take it
within 3 s, is let go for the rest of that fall and comes on by the combat area; when an order ends
while the fight goes on, they are sent back into it. The same order is given when no combat area
can be put on a follower. It is a copy of Skyrim's own follow package, made while the game runs; it is taken back
when they reach you and before every save. Not with Shadow of Skyrim installed: they are drawn over
by the combat area alone.

On other 1.6 versions of the game none of this was tried: there the run and the order go as in 0.4.0
(the area first; one who is stuck is taken out of combat and ordered, one at a time).

A follower goes to you before a downed follower: with nobody on the way to you, one already helping a
follower leaves them for you (unless a second or less from done), and the follower left keeps the
time spent by them. They go tired or not: stamina does not hold them back from
you (they pay what they have), nor does the rest after an attempt given up. Two followers may set
out to you at once, so that one who cannot get there does not keep the help from you: the first to
arrive begins, and the ring goes on with whoever stands by you. Otherwise the rules are a follower's
(run distance, their own health, once a fight). Each of these mods keeps its own clock: if no follower gets there in time, it stands
you up itself or goes on to its defeat scenario, as it would without this mod. Shadow of Skyrim
keeps you down for its *Bleedout Timer* (6 s by default), and by its own scripts for 30 s more
while a follower of yours is still standing near the enemy that beat you (its *Allow revive*
option); in play the extra time did not always come, so raise the timer. When your followers win
the fight it stands you up itself; this mod adds the raise during the fight.

**Your own fall.** With no death-alternative mod installed, the menu offers *Fall instead of
dying*, off unless you switch it on. A killing blow then puts you down instead:

- a follower can help you up, as they help each other (the ring, 3 s, 30% of your health);
- a follower's healing spell on you stands you up as well (a real heal: not an aura or a perk
  that keeps restoring a little, not a fortify, and at least a tenth of your health; a
  concentration heal counts what it pours while the follower holds it on you);
- once the fight is won, you stand up by yourself: a follower who fought in it stands by you, or
  every enemy of it is dead or gone, whoever killed them (a follower who only stood by while the
  enemies live won nothing);
- with nobody helping you up for **20 s** in all (the Balance page's *Fallen: wait for a
  helper*; the time a helper who has reached you is at it is not counted, nor the calm of a
  fight being won; a helper still on the way is), you die; if every follower in the fight goes down too,
  or no follower is on their feet near you or in the fight and nobody is on the way, you die a moment
  later (2 s), as nobody is left to come. Whatever happens, after 90 s down you die;
- outside a fight it stays death: a fall, a trap, a burn after the last enemy is dead. You go
  down and die 3 s later, as followers do not help out of combat;
- *once a fight* counts for you as for a follower: on a second fall in the same fight nobody
  comes, and only a heal or the fight being won stands you up.

While you are down the game cannot be saved. It is off on its own in beast form, and a fall
that begins in a brawl, or while a quest keeps you alive itself, is left to that brawl or quest.
Switching it off while down ends the fall. With a death-alternative mod installed
(supported or not) the switch is not shown and that mod decides.

**You help followers up.** Stand by a downed follower: the ring fills while you stay, and the raise
costs 30% of your stamina as it costs a follower, with the same cover against blows. In a fight or
out of one. A blow that throws you back only pauses the ring; walk
away and stay away 3 s and it lets go, so a follower can come instead.

With the animations on, the full ring waits for you with a key in it: X, or A on a gamepad (both can
be changed on the *Animations* page). Bright, it can be pressed; dim, it cannot be done from where
you stand: too far from the follower's front or sides, steep ground, or somebody in the way. Walk
round to another side. Not pressed for 10 s, or you walk away, and the follower stands up without
the animation: a full ring is never lost. The same goes at once when you are on a mount or swimming. With None for both
keys, stand still by them for a second instead. The key is kept from the game only while it is
bright. Without SKSE Menu Framework there is no ring to show it in, so your help has no animation.

Each has a switch in the menu (*Followers help you up*, *Fall instead of dying*, *You help
followers up*), saved with the run distances; all on by default but the fall. *Followers help you up* is shown only when a supported defeat mod is
installed. The page **Follower Help Up / Compatibility** names the defeat mod found in your load
order and what to set in it.

With Death Alternative installed, a raised follower also has its Incapacitated debuff taken off, as
its own revive spell does; with Acheron, its downed followers are raised through Acheron's rescue.

## Known limits

- A follower on the way may stand for a few seconds in a crowd, sometimes a few steps short of the
  fallen: the game means them to go on and they do not move. After 3 s the attempt is given up, and
  they or another try again. Why is not known yet; most likely bodies in the way.
- A frightened follower (a fear poison, a fear spell) runs away first and comes when it wears off.
- A follower who was in no fight when you fell does not set out to you.
- Enemies and followers fighting by you still push you about while you are down.
- With *Fall instead of dying*, a fall just after the last enemy died is a fall outside a
  fight: death 3 s later.

## Run distance

How far a follower runs to help, in game units, 0 to 3072 (1536, the default, is about
22 m). 0 means that follower never helps.

- `SKSE\Plugins\FollowerHelpUp.ini`, `DefaultRunDistance`: one number for everyone.
- With [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352)
  installed: the page **Follower Help Up / Settings** has a slider for each follower
  near you (within about 58 m; one told to wait elsewhere is listed when they are back). A
  follower whose slider was moved keeps their own distance in the co-save; everyone else
  follows the ini.

## Balance

The numbers of a raise are on the page **Follower Help Up / Balance** of the menu: a slider
for each, taken at once (a help up already under way finishes on the numbers it began with)
and kept for every save in `SKSE\Plugins\FollowerHelpUp_Balance.ini`, a file the menu writes and
no release ships. It is read over `FollowerHelpUp.ini` each time a save is loaded, and only its
`[Balance]` section counts. Either file can be edited by hand; the balance file wins.

| Key | Default | Range | What it is |
|---|---|---|---|
| `HoldSeconds` | 3 | 0.5 to 10 | time the helper has to stay by the fallen, in all |
| `RaiseHealthPercent` | 30 | 5 to 90 | health the one raised stands with |
| `StaminaCostPercent` | 30 | 0 to 100 | what a raise costs the helper |
| `CoverPercent` | 50 | 0 to 100 | share of the damage given back while holding, and on the way |
| `RetreatHealthPercent` | 25 | 0 to 90 | the helper lets go under this much health |
| `RestSeconds` | 5 | 0 to 30 | pause after an attempt given up |
| `OncePerFight` | true | true, false | each follower is helped up once a fight |
| `FallWaitSeconds` | 20 | 5 to 60 | with *Fall instead of dying*: how long you lie with nobody by you |
| `Animations` | true | true, false | play the help-up animations (the *Animations* page) |
| `HelpKey` | X | a key's name, None | the key in the full ring |
| `HelpButton` | A | a button's name, None | the same on a gamepad |

A number outside its range is brought to the nearest end of it, and the log says so. The
log's `balance:` line shows the numbers in use.

An update replaces `FollowerHelpUp.ini` but not the balance file, so the numbers set in the menu
stay. (Updating from 0.3.0, where the menu wrote into `FollowerHelpUp.ini`, they are back at their
defaults once.)

## Requirements

- Skyrim Special Edition **1.6.1170** (what it was built and read against), SKSE64.
- [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444).
- [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352): the
  settings page and the ring over the fallen. Without it the mod still loads and followers
  help each other with the ini's distance, but there is no ring and no way to switch anything
  off in game.
- Optional: [Animation Injector](https://www.nexusmods.com/skyrimspecialedition/mods/197945)
  for the help-up animations.

On Skyrim 1.5.97 and VR the plugin loads, but the parts that draw a follower through a
fight and order them to you were read on 1.6.1170 only: there a follower helps only someone
they already stand next to (within 200 units).

Works with any follower framework: a follower is anyone the game itself marks as the
player's teammate who is a person by race (keyword `ActorTypeNPC`), alive, and not summoned,
raised or charmed.

## Is it working?

`Documents\My Games\Skyrim Special Edition\SKSE\FollowerHelpUp.log` (under MO2: the
profile's SKSE folder). The lines to look for:

```
followers with the player: Lydia (000A2C94) [Skyrim.esm-A2C8E] runs 1536, ...
combat areas: ready (built and added by the engine's own calls); a follower runs to whom they help
help: Lydia (000A2C94) runs 870 to Jenassa (000B9980) (7.8 s allowed)
help: Lydia (000A2C94) -> Jenassa (000E1BA9): raised (health 0 of 210, +63; stands at 32; -62 stamina) in 6.50 s, 3.0 s of it by them; knocked 1, out of reach 0; 24 health given back to the helper
```

`LogLevel = debug` in the ini adds a line for every area made and let go, and for the mod
waking and going back to sleep.

## Adding and removing mid-playthrough

Safe both ways.

- No plugin file, no scripts, no factions or spells; no record of the game is changed.
- The numbers of the Balance page are written to the mod's own `FollowerHelpUp_Balance.ini`,
  nowhere else.
- While a follower runs to the fallen, they fight by a copy of their combat style made in memory.
  Their own comes back as they arrive, and before every save; no style of the game or of another mod
  is changed. Enemies are kept from taking a downed one for a body by a mark in memory, off as they
  stand and before every save.
- While a follower is ordered to you, they carry an order made in memory: a copy of Skyrim.esm's
  `DefaultFollowPlayerRun` package, put first in their own package list. It is taken back when
  they reach you, when you stand, and before every save, so no save holds it.
- The only other thing the mod keeps is the run distances and switches set in the menu, and those are in the
  SKSE co-save (the `.skse` file beside the save), in the mod's own block. The save itself
  (`.ess`) holds nothing of ours. Remove the mod and SKSE drops the block by itself.
- Your own fall marks your character essential in memory only, every frame, and takes the
  mark off before every save; a save never holds it. Removing the mod with it switched on
  leaves an ordinary mortal character (tried in play).
- The glows are copies of a Skyrim.esm shader made while the game runs, with the mod's own
  textures (`Textures\FollowerHelpUp`); every one still on is ended before a save.
- What a help up changes in the game is what a potion would: the fallen's health goes up,
  the helper's stamina goes down.
- While a follower runs over, their combat AI is given an area to move to -- an object of
  the engine's own kind, which lives only as long as that fight. Before every save the
  mod switches its areas off and takes its mark off them, so a save made in the middle of
  a fight holds at most a switched-off engine object that the game discards when the
  fight ends.
- After a load nothing is begun, and no time is counted, until the game is really running
  again: the mod waits for the player to be updated, not just for the loading screen to
  go.

To uninstall, remove the files.

## Building

Visual Studio 2022 with "Desktop development with C++" (C++23; its CMake and Ninja are
used) and vcpkg, with `VCPKG_ROOT` set. CommonLibSSE-NG is a submodule; the SKSE Menu
Framework header is downloaded separately (`extern/SKSEMenuFramework/README.md`).

```powershell
git submodule update --init
```

```powershell
.\tools\build.ps1 -Preset plugin -Test
```

```powershell
.\tools\package.ps1
```

`-Preset tests` builds only the logic (`src/core`, no Skyrim types) and runs its unit
tests. The source is in two parts: `src/core` decides, and is tested without the game;
`src/game` reads and changes the game.

## Credits and licence

GPL-3.0 (`LICENSE`). The plugin links CommonLibSSE-NG statically, and that library is
GPL-3.0-or-later, so the plugin as a whole is under the GPL too. The notices of every
library compiled into the DLL are in `THIRD-PARTY-NOTICES.txt`, and go into the archive
beside it.

- The help-up animations are the mod author's own, made with Animation Tool - HKX Edit by lSmoothl.
  They are played by
  [Animation Injector](https://www.nexusmods.com/skyrimspecialedition/mods/197945) by lSmoothl
  ([source](https://github.com/skypia0147-dev/Animation-Injector)), without which they might never have happened; a mod
  of its own; none of its code is in this one.
- The help-up mechanic began as our own work in a fork of
  [Follower Tactics](https://github.com/Whocares66-Dev/SkyrimFollowerTactics), where the
  idea was tried first. This mod is written separately and contains none of Follower
  Tactics' code.
- Walking a follower through a fight with an engine combat area was first worked out by
  [Fight With Me](https://github.com/fatalCMD/fight-with-me); this is an independent
  implementation of the same engine mechanism, with none of its code.
- The order to run to you relies on facts about packages made while the game runs, as Follower
  Tactics' notes (`dev/MAGIC.md`) describe them; written separately, with none of its code.
- Built on [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG), with
  [nlohmann/json](https://github.com/nlohmann/json), and with spdlog, {fmt}, rapidcsv,
  DirectXTK and DirectXMath, which CommonLibSSE-NG is compiled against; for
  [SKSE](https://skse.silverlock.org/) and SKSE Menu Framework.

# Follower Help Up

An SKSE plugin for Skyrim Special Edition. When a follower goes down in a fight, another follower
runs over, takes them by the hand and pulls them back up. Followers help you up too, and you can
help them.

No ESP, no scripts. Works with any follower framework. Safe to add or remove mid-playthrough.

- **Download:** [Nexus Mods](https://www.nexusmods.com/skyrimspecialedition/mods/202862)
- **Mod authors:** compatibility, how it works and building are in [MODDING.md](MODDING.md)

## What you need

- Skyrim SE **1.6.1170** and [SKSE64](https://skse.silverlock.org/)
- [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444)
- [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352): the settings
  and the ring over the fallen
- Optional: [Animation Injector](https://www.nexusmods.com/skyrimspecialedition/mods/197945) for the
  help-up animations (tested with 1.1.7 and 1.2.0). No Nemesis or Pandora run

On 1.5.97 and VR a follower only helps someone they already stand next to.

## How it works

1. A follower goes down. The nearest one who can help runs over.
2. They stay by the fallen for 3 seconds while a ring fills.
3. The ring is full: they pull the fallen up.

It has a cost: the one raised stands with 30% health, the helper pays 30% stamina, and everyone can
be raised once per fight. On the way and by the fallen, the helper gets back half of the damage
taken. A follower under 25% health does not help. All of this can be changed in the menu.

**You help a follower.** Stand by them until the ring is full, then press the key in it (X, or A on
a gamepad). If the key is dim, try another side. Not pressed for 10 seconds, they stand up anyway, as
they do with the animations off.

**Followers help you.** This needs one of the two:

- **A defeat mod that puts you down.**

  | Mod | Set in it |
  |---|---|
  | Death Alternative - Your Money or Your Life | nothing |
  | Acheron, Acheron NG | *Defeat Followers alongside Player* off, *Mid Combat Event Chance* 0% |
  | Shadow of Skyrim | *Bleedout Style*: Animation, *Bleedout Timer*: 20 s or more |

  Any other defeat mod can connect itself (its author follows [MODDING.md](MODDING.md)). Until then,
  with it followers help each other, but not you.

- **The mod's own *Fall instead of dying*.** On by default; greyed out in the menu when a defeat mod it knows is installed. A
  killing blow in a fight puts you down. You get up when a follower helps or heals you, or when the
  fight is won. If nobody comes within 20 seconds, you die, or, with
  [Revenge and Respawn](https://www.nexusmods.com/skyrimspecialedition/mods/193087) 1.4 or later installed,
  it takes your fall instead (its older versions count as a defeat mod: *Fall instead of dying* stays
  off). You cannot save while you are down.
  While you lie there, the mouse or the right stick turns the camera round you and the wheel brings it
  nearer or further, so you can watch the fight and who comes for you.

## Settings

Open SKSE Menu Framework, **Follower Help Up**:

| Page | What is there |
|---|---|
| Settings | who helps whom, the glow, how far each follower runs |
| Balance | health, stamina, times and the other numbers |
| Animations | on or off, and the key |
| Compatibility | the defeat and respawn mods found, whether each is supported, and what to set in it |

An update keeps your settings.

## Good to know

- The animations are third person only, and not for creatures. If there is no room (a wall, a steep
  slope, someone in the way), the fallen simply stands up.
- The animation also plays when Death Alternative or Acheron put you down. With Shadow of Skyrim you
  are raised without it.
- You tremble while down by Death Alternative, and you have Precision? Turn *Apply Hit Impulse* off in
  Precision's menu. It is between those two mods.
- In a thick crowd a follower may be held up for a few seconds before they get through.
- A follower who was not in the fight does not come.
- Works with Fight With Me: its combat styles are left alone.

## New in 0.5.0

- The help-up animation now plays when Death Alternative or Acheron put you down.
- *Fall instead of dying* is now on by default, in saves from before too. Switch it off in the menu if you
  don't want it.
- With *Fall instead of dying* and Revenge and Respawn 1.4 or later, a fall nobody could help you up
  from goes to Revenge and Respawn instead of death.
- Down by *Fall instead of dying*, you can turn the camera with the mouse or the right stick and move
  it nearer or further with the wheel. By a wall it comes in instead of jumping round.
- Defeat mods can connect to Follower Help Up by themselves: their author adds a few lines, and
  followers come to raise you or each other in that mod's falls, with the animation. How:
  [MODDING.md](MODDING.md), "The API".
- Mods of consequences (injuries, a price, a respawn) can hear how a fall ended: raised by a follower,
  healed, or up alone after so many seconds. A mod can also take a lost fall instead of death.
  How: [MODDING.md](MODDING.md), "The API: our fall, your consequence".

## New in 0.4.1

- Followers run to the fallen instead of fighting their way over, and get there much more often.
- Enemies no longer put their weapons away next to you while you are down.
- A follower just raised gets to their feet before helping the next one.
- The green and red glow is gone, the gold one stays.

## Something is wrong?

Open an [issue](https://github.com/donisiomado677/FollowerHelpUp/issues) or write on Nexus, and attach
`Documents\My Games\Skyrim Special Edition\SKSE\FollowerHelpUp.log`.

## Credits

- [Animation Injector](https://www.nexusmods.com/skyrimspecialedition/mods/197945) by lSmoothl plays
  the animations. I made them with Animation Tool - HKX Edit, also by lSmoothl.
- [Follower Tactics](https://github.com/Whocares66-Dev/SkyrimFollowerTactics): the idea was first
  tried in a fork of it.
- [Fight With Me](https://github.com/fatalCMD/fight-with-me) was first to walk a follower through a
  fight with a combat area.
- [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG), [SKSE](https://skse.silverlock.org/)
  and SKSE Menu Framework.

None of the other mods' code is in this one. Licence: GPL-3.0 (`LICENSE`); the notices of the libraries
inside the DLL are in `THIRD-PARTY-NOTICES.txt`.

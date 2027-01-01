# Mods for the PC version

OpenLeonidaMenu can run mods that were made for the PC version of the game. It does that with
[VIModLoader](https://github.com/flashierpeak/VIModLoader) by flashierpeak, which is built in since version 0.8.2.

> **This is experimental.** Mods can slow the game down or close it without a warning, and now and then the whole console can turn itself
> off. Back up your save first, save often, and never go online with mods.

- [Install a mod](#install-a-mod)
- [Each mod](#each-mod): [Kerosene](#kerosene), [Homestead](#homestead), [Fight Club VI](#fight-club-vi), [VISE](#vise),
  [SuperGTA](#supergta), [VI Emotes](#vi-emotes), [GPS HUD](#gps-hud), [GTAmari](#gtamari), [VICEHUSTLING](#vicehustling),
  [Real Vehicles Pack](#real-vehicles-pack)
- [What we tested](#what-we-tested)
- [Buttons that clash](#buttons-that-clash)
- [When something goes wrong](#when-something-goes-wrong)

## Install a mod

You need an FTP program on your computer, and an FTP server that runs on the PS5.

1. Download the mod and unzip it on your computer.
2. Copy its files to this folder on the PS5, arranged as the mod's table [below](#each-mod) says:

   ```
   /data/openleonida/vimodloader/mods
   ```

3. In the menu, turn on **Mods > Enable VIModLoader**. That also works while you play. The menu counts the seconds until the mods are
   there.

Each mod then has a row on that page, with a switch and its settings. A mod that you add later, or switch on or off, changes with the
**next start of the game**.

Other guides may name another folder. That one is for VIModLoader on its own, not for this menu. Only mods on a USB drive go in the folder
that [VIModLoader's own guide](https://github.com/flashierpeak/VIModLoader#readme) names.

## Each mod

For every mod:

- Copy only what its table says. "On the PS5" is always inside `/data/openleonida/vimodloader/mods`.
- Leave out everything for Windows: `install.bat`, `INSTALL.cmd`, `.exe`, `.ps1`, `ViceHook.dll`, `xinput1_4.dll`.
- Keep the names exactly as they are. A file and a folder with the same name belong side by side.

### Kerosene

A mod menu. [Downloads](https://github.com/ACDevkit/Kerosene/releases)

- **Take** `Kerosene-<version>-victory-darner.zip`
- **Not** the one with `larp` in its name, and not the installer

| From the download | On the PS5 |
|---|---|
| `mods/Kerosene.asi` | `Kerosene.asi` |
| `mods/Kerosene/` | `Kerosene/` |

**Open it:** R1 + D-pad Left, both at the same moment. Then use the D-pad, Cross and Circle.

When the logo at the top of its menu is missing, the folder `Kerosene` is not there.

### Homestead

Buy and furnish houses. [Downloads](https://git.gtahub.st/seven/homestead/releases)

- **Take** `Homestead-<version>.zip`
- **Not** the one with `pengvin` in its name, and not the installer

| From the download | On the PS5 |
|---|---|
| `homestead.dll` | `homestead.dll` |
| `Homestead/` | `Homestead/` |

**Open it:** on foot, hold the touchpad pressed and press Options.

| Action | Buttons |
|---|---|
| Move the pointer | Slide a finger on the touchpad |
| Click, scroll | Press the touchpad, slide two fingers |
| Edit your home | Hold L3 + R3 inside a home you own |
| Undo, redo while decorating | L2 + L1, L2 + R1 |

- Save by hand after you buy a home or garage.
- **Update from 0.5.8 or older:** first delete `pictures`, `properties` and `pets` in `Homestead` on the PS5, and nothing else.

### Fight Club VI

Fight nights. [Downloads](https://github.com/eyedeuh/Fight-Club-VI/releases)

- **Take** `FightClub-VI-<version>.zip`. It has two more zips inside: unzip the one that ends in `-VODKA.zip`
- **Not** the one that ends in `-LARP-VI.zip`

| From the `-VODKA.zip` | On the PS5 |
|---|---|
| `fight_club.dll` | `fight_club.dll` |
| `FightClub/` | `FightClub/` |

**Start it:** after 10 PM in the game, go to one of its places on the map and talk to Abel out front.

### VISE

It does nothing on its own, but **SuperGTA, VI Emotes and VICEHUSTLING need it**. You need it only once.
[Downloads](https://github.com/letilav0/VISE/releases)

- **Take** `VISE-Runner-Bundle-<version>-windows-x64.zip`
- **Not** the Manager, the Developer SDK, Kelvaroq or the bundle for Linux

| From the download | On the PS5 |
|---|---|
| `plugins/vise-luau.asi` | `VISE/plugins/vise-luau.asi` |
| `scripts/lib/` | `VISE/scripts/lib/` (only VICEHUSTLING needs it) |

Make the folders `VISE` and `plugins` yourself. Leave out `vise-menu.asi`: it opens with the same buttons as Kerosene.

### SuperGTA

Be a superhero. **Needs [VISE](#vise)**, 1.2.5 or newer. [Downloads](https://github.com/iDannyMZ/SuperGTA/releases)

- **Take** the zip that ends in `without-VISE.zip`

| From the download | On the PS5 |
|---|---|
| `mods/` | `SuperGTA/mods/` |
| `packages/` | `SuperGTA/packages/` |

**Open it:** R1 + D-pad Up. The first time, its menu opens by itself. Choose **Powers** there first.

| Action | Buttons |
|---|---|
| Take off or land | R1 + L1 |
| Fly up, fly down | R2, L2 |
| Faster | R1 + L3, again for more speed |
| Launch | Hold R1 + Cross |
| Punch or throw | R1 + Square |
| Grab or let go | R1 + Triangle |
| Heat vision | Hold R1 + R2 |
| Slow motion on or off | R1 + D-pad Down |

- Do not change its files: it checks them, and turns itself off when one is changed or missing.
- **Update:** delete the old folder `SuperGTA` first.

### VI Emotes

Dances. **Needs [VISE](#vise).** [Downloads](https://github.com/skicarver522/VI-Emotes/releases)

- **Take** `VI-Emotes-v<version>.zip` (about 600 MB)
- **Not** the small one with `hotfix` in its name, which is only for updating

| From the download | On the PS5 |
|---|---|
| `plugins/` | `VI-Emotes/plugins/` |
| `scripts/` | `VI-Emotes/scripts/` |

**Open it:** hold **R3 + D-pad Down**, on foot. Its settings are in the menu, under **Mods > VI Emotes**.

| Action, while its wheel is open | Buttons |
|---|---|
| Choose an emote | Point with the right stick, then let go |
| Change the page | L1, R1 |
| People nearby join in, or stop | Triangle |
| Close it without dancing | Circle |
| Stop everything | Square |

During an emote that walks, R3 + D-pad Up starts a conga line.

### GPS HUD

Arrows on the road that show the way. [Downloads](https://github.com/garuspl/gta6-gps-hud/releases)

- **Take** `GpsArrows-v<version>.zip`

| From the download | On the PS5 |
|---|---|
| `plugins/GpsArrows.asi` | `GpsArrows/plugins/GpsArrows.asi` |

Set a waypoint and drive. Its settings are in the menu, under **Mods**.

### GTAmari

A ball that rolls everything up. It also needs one file of ViceHook.
[Downloads](https://github.com/StackOwOFlow/GTAmari/releases), [ViceHook](https://github.com/0x000NULL/vicehook/releases)

- **Take** `gtamari-<version>.zip` and `ViceHook-<version>-windows-x64.zip`

| From the download | On the PS5 |
|---|---|
| GTAmari: `asi/` | `GTAmari/asi/` |
| GTAmari: `scripts/` | `GTAmari/mods/scripts/` |
| GTAmari: `vicemod.json` | `GTAmari/vicemod.json` |
| ViceHook: `bin/ViceLua.asi` | `GTAmari/mods/ViceLua.asi` |

Make the folders `GTAmari` and, in it, `mods` yourself.

**Start and stop it:** L1 + D-pad Down, on foot.

Use a save that you can spare: the game goes on saving during a round, and a very big ball can close it.

### VICEHUSTLING

A business on your phone. **Needs [VISE](#vise)**, with its folder `scripts/lib`.
[Downloads](https://github.com/Sylvester404/VICEHUSTLING/releases)

- **Take** `VICEHUSTLING-<version>.zip`
- **Not** the one with `source` in its name

| From the download | On the PS5 |
|---|---|
| `bin/plugins/` | `VICEHUSTLING/plugins/` |
| `bin/scripts/` | `VICEHUSTLING/scripts/` |

**Open it:** the app **TRAP** on the phone.

| Action | Buttons |
|---|---|
| Take a text or call, hand over | Hold L1 + Cross |
| Ignore it, cancel | Hold L1 + Circle |
| Book it for later | Hold L1 + Square |
| Sell to the customer you lock on to | L2 + Triangle |

### Real Vehicles Pack

Real cars in place of the game's. [Downloads](https://github.com/Politohh/gta6-real-vehicles-pack/releases)

- **Take** the three files below (3.7 GB). **Do not unzip them, and do not join the two parts**
- Keep **12 GB** more free on the console: the converted cars need 10.4 GB

| From the download | On the PS5 |
|---|---|
| `levels.o6tail.part1` | `Real Vehicles Pack/levels.o6tail.part1` |
| `levels.o6tail.part2` | `Real Vehicles Pack/levels.o6tail.part2` |
| `pack-extras.zip` | `Real Vehicles Pack/pack-extras.zip` |

**The cars have to be converted once, while the game is closed:**

1. Turn on **Mods > Enable VIModLoader** and copy the files.
2. Close the game. The PS5 says "Preparing mods. Do not open the game yet."
3. Wait for "Mods ready. You can open the game now." For us that took a minute and a half.

VIModLoader normally ends together with the game. This is the only time that it goes on for a while, and then it ends by itself. It does
not happen again until you change the files of the pack. If you open the game too early, close it again and wait for the message.

## What we tested

On a PS5 Pro with firmware 13.00, in game version 01.003.001, with VIModLoader beta 0.36.2, on 2027-01-01:

| Mod | Version | What we tried |
|---|---|---|
| VI Emotes | 2.0.1 | The wheel, dances, the conga line and its settings. Also in game version 01.002.001 |
| GPS HUD | 1.6.0 | The arrows and its settings. Also in game version 01.002.001 |
| VISE | 1.2.6 | It runs the three mods that need it |
| Real Vehicles Pack | 1.0.0-wip | All 534 models were converted, and the cars are on the streets |
| SuperGTA | 1.4.1 | Its menu, flying and landing |
| Kerosene | 0.15.6-alpha | Its menu |
| Homestead | 0.6.1 | Its window |
| GTAmari | 0.1.2, with ViceHook 0.39.0 | One short round |
| VICEHUSTLING | 1.7.1 | Its app |
| Fight Club VI | 0.6.0-beta | It loads and shows its places. We did not try a fight |

Nobody has played these for hours yet. When a newer version makes trouble, try the one from this table. Other mods may work too: see
the list in [VIModLoader's own guide](https://github.com/flashierpeak/VIModLoader#readme).

## Buttons that clash

| Who | Buttons |
|---|---|
| This menu, open or close | R3 + D-pad Right |
| This menu, quick wheel | R3 + D-pad Left |
| VI Emotes, wheel | R3 + D-pad Down |
| VI Emotes, conga line | R3 + D-pad Up |
| Kerosene | R1 + D-pad Left |
| SuperGTA, menu | R1 + D-pad Up |
| SuperGTA, slow motion | R1 + D-pad Down |
| GTAmari | L1 + D-pad Down |
| VICEHUSTLING, test menu | L1 + D-pad Down |
| Homestead | Touchpad + Options |

- **GTAmari and VICEHUSTLING:** to use both, open `VICEHUSTLING/scripts/drug_dealer.luau` in a text editor and change `admin = true` to
  `admin = false`. That turns the test menu off.
- **VI Emotes and the quick wheel:** VI Emotes wants R3 + D-pad Left as well. The menu gives it R3 + D-pad Down, unless you chose
  something else, so there is nothing to do.
- **Homestead and Kerosene** both use the touchpad. You can change it in Homestead, under *Settings > General > Controller shortcut*.

## When something goes wrong

- **Add one or two mods at a time**, and play a little before the next. Then you know which one makes trouble.
- **A mod closed the game:** it is off at the next start, and a message names it. You can turn it on again in the menu.
- **The game closed early two times in a row:** the mods stay out once, so that you can turn one off. Early is less than 90 seconds
  after they started, also when you close the game yourself.
- **Do not send another VIModLoader** next to the built-in one. Restart the console before you change from one to the other.
- **The log** is `/data/openleonida/vimodloader/vimodloader.log`. Please send it along when you report a problem.
- **To get rid of everything,** turn off *Enable VIModLoader* and delete `/data/openleonida/vimodloader`. That also deletes what the
  mods saved.

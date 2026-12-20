# Versions and support

What Dead Aim does on each OpenRAC build, game disc, platform and controller, and how it gets on
with other mods. Dead Aim works out what the running build offers when the game starts: there is
nothing to set up.

## OpenRAC builds

Dead Aim supports the **latest OpenRAC release (1.2.0)** and the **latest development build**. It
asks for mod interface 1.42, the one 1.2.0 has, so older releases can't load it.

| OpenRAC | Mod interface | Supported |
|---|---|:---:|
| 1.0 and 1.1 releases | 1.14–1.20 | No (won't load; Dead Aim 0.3.1 is the last for them) |
| 1.2.0 release (latest release) | 1.42 | Yes, tested |
| Latest development builds | 1.42 and later | Yes (checked on 1.2.1-dev.1026432) |

- **The settings page** is drawn in the game's own look, with Going Commando's font, button icons
  and menu shapes, which Dead Aim reads from the running game when a level is loaded (it ships none
  of them). It fills the picture at any shape OpenRAC draws, 4:3 to 32:9: on a narrower one the
  preview beside the options gives way first, then the options' column. Its previews play under the
  current level's sky, read from the OpenRAC data (`port/<disc>/level_NN/sky.png`), and Ratchet in
  them is the game's model from the same folder (`mobys/moby_0.glb`, and the model of what he
  holds), posed by his animations read from the running game. Without the sky they use a plain one,
  and without the models a figure of simple shapes stands in. If the game's art can't be read, the
  same settings show as **text pages**, a page a tab, in the game's own menu.
- **Mouse and gyro**: Dead Aim uses OpenRAC's own keyboard, mouse and gyro bindings and settings
  (open them with **`** or **Start + Select**).
- **The keyboard** has no key for L3 in OpenRAC's controls, so Wrench Throw's default button is a
  controller's. On the keyboard, Crouch + Square throws the wrench, or Wrench Throw can be set on
  another button. The d-pad has no keys in play either: in a rifle's scope the keyboard zooms in with
  Crouch (and out with R2 where it is set to Hold to Strafe), and each press of Aim starts the zoom
  over.

## Game discs

| Disc | OpenRAC name | Supported |
|---|---|:---:|
| USA v1.01 | `ntsc` | Yes |
| USA v2.00 (Greatest Hits) | `ntsc2` | Yes |
| PAL (Europe) | `pal` | Yes |
| Japan | | No |

Every supported disc gets every feature, the drawn menu page included. The automated tests run on all
three (since 0.4.2 Auto Gadgets and the wrench throw too); playing by hand is on v1.01.

- **PAL runs at 50 fps** (the USA discs at 60), as the disc shipped. Dead Aim's camera,
  stick turning, eases and timings are scaled to match, so they feel the same in real time on
  every disc. The game's own speeds and timings are PAL's.
- **Languages**: the page follows the PAL disc's language: English, French, German, Spanish or
  Italian. The text pages and the launcher's settings list stay English. In English on the
  PAL disc the menu names the games as they were sold in Europe: Locked and Loaded (Going Commando),
  Gladiator (Deadlocked) and Ratchet and Clank 3 (Up Your Arsenal).

## Platforms

| Platform | Built | Dead Aim's gyro | Tested |
|---|:---:|:---:|:---:|
| Linux x86_64, Steam Deck | Yes | Yes | Yes (the Steam Deck's own gyro not yet) |
| Linux arm64 | Yes | Yes | Not yet |
| Windows x86_64 | Yes | Yes | Not yet |
| macOS (Apple silicon and Intel) | Yes | Yes | Not yet |
| Android arm64 (OpenRAC's app) | Yes | No | Earlier versions |

- **Dead Aim's gyro** is in every desktop build. The Windows build's controller code has been tried
  under Wine with a DualSense, the macOS build's not at all. Android's has none: there Dead Aim
  uses the turn of the OpenRAC app's own gyro, where it has one (not tested).
- **OpenRAC's mouse and gyro settings** changed mid-game reach Dead Aim within a second: it reads
  them from OpenRAC's settings file, in OpenRAC's data folder (checked on Linux).

## Controllers and gyro

OpenRAC does not pass the gyro to mods, and rests its own while the right stick is pushed. So Dead
Aim reads the controller itself, stick and gyro together, with the same
[SDL](https://github.com/libsdl-org/SDL) OpenRAC is built with (3.4.18) and a port of OpenRAC's own
gyro filter. Any controller whose gyro OpenRAC reads on a desktop should work, on Windows, macOS and
Linux.

| Controller | Tested |
|---|:---:|
| DualSense | Yes, over USB |
| DualSense Edge, DualShock 4 | Not yet |
| Switch Pro Controller, Joy-Cons, third-party Switch pads | Not yet |
| Steam Deck (with Steam closed), Wireless HORIPAD for Steam | Not yet |
| Third-party PlayStation pads, 8BitDo pads | Not yet |

- **Beside OpenRAC:** the game and Dead Aim have the controller open at once. Dead Aim sends
  PlayStation pads no light or rumble commands, so those stay OpenRAC's; it only reads their
  calibration to turn the motion sensors on. Other controllers get the commands SDL opens them
  with, a second time; that is untested on Switch pads.
- **DualSense and DualShock 4 over Bluetooth** send motion once something has turned their full
  reports on: reading the calibration does, as OpenRAC's own gyro setting and Linux's drivers
  do (Bluetooth has not been tested).
- **On Linux**, read access to the controller's device is needed; Steam's controller rules
  (`steam-devices`) give it.
- **Steam Deck:** its gyro (and its rumble) reach the game directly only with Steam fully closed.
  Started through Steam (Game Mode), or with Steam running in the background, Steam Input holds the
  controller and passes on a desktop mapping instead: there the gyro works through Steam Input's
  "gyro as mouse", which Dead Aim turns the camera with too.
- **OpenRAC's own gyro** turns the game's own cameras (Standard, Hybrid's
  when Ratchet is not strafing or aiming, the Glider, vehicles). Dead Aim's reading covers the Modern
  camera.

## Other mods

| Mod | With Dead Aim |
|---|---|
| Auto Gadgets (Joebannerlord) | Works. Dead Aim's own Gadgets setting turns itself off, so his handles the gadgets; Dead Aim's menu shows its row dimmed. Auto Gadgets asks to be first in the mod list. |
| Contextual Wrench and Fire (Joebannerlord) | Works (0.2.2 on). Dead Aim leaves L2 and R2 to it, as pressed, and its menu shows those two dimmed with what they do there; the other buttons stay Dead Aim's. |
| Steam Deck Pack (Moritz Wallinger) | Works (0.2.2 on). It turns Steam Input's gyro and trackpad into the right stick, which the Modern camera follows; Dead Aim's mouse and gyro turning stands down. Its page takes the pause menu's row for mods, so Dead Aim's page is on the title menu, under Options. |
| Run on Mud & Water (Christian, PAL) | Works. Both mods read the pad: mashing X runs on the mud as it does without Dead Aim. A shoulder button set to Jump does too when Dead Aim is ahead of it in the mod list; behind it, that button is the game's own jump out of the mud. |
| Multiplayer (Keros) | 0.14.1 does not load on OpenRAC 1.2.0, with or without Dead Aim: OpenRAC refuses its menu pages (too many). |
| Any other Going Commando mod in the index | Works in the check below. None of the others change the controls in play or the camera. Expanded Quick Select's L1 and R1 turn its wheel's pages while the quick select is open, where Dead Aim gives the game's buttons back (not yet tried by hand). |

Dead Aim declares no conflicts: where another mod wants the same buttons or camera, Dead Aim steps
aside, and it loads after Contextual Wrench and Fire and Steam Deck Pack so they see the pad as
pressed.

OpenRAC's pause menu has two rows for mods' pages, and its own Keyboard and Mouse always takes
one. When another mod's page takes the other (Steam Deck Pack's, or Multiplayer's should it load
first), Dead Aim's page goes on the title menu, under Options, as text pages.

This table is a record of one check, not a promise: other mods change on their own schedule. Dead
Aim 0.4.3 was checked on 20 December 2026, on OpenRAC 1.2.0, against every Going Commando mod in
OpenRAC's mod index, each at its newest version that day (Expanded Quick Select's 2.1.1 from its own
page, ahead of the index): Accessibility Pack, Ammo at the most, Auto Gadgets, Boldan Nanotech at
any hour, Challenge Bolt Streak, Challenge Environment Bolts, Challenge Minigame Skip, Charge Boots,
Contextual Wrench and Fire, Cutscene Manager, Difficulty, Ear & Tail Physics, Early Bolt Multiplier,
Encore, Expanded Quick Select, HD Achievements, Item randomizer, Levitator Pack, MASB, Megaturret
Fix, Model Swap Framework, Multiplayer, NG++, Platinum Weapons, Run on Mud & Water, Seeker Fix,
Showroom Star Explorer, Stadia button icons, Steam Deck Pack and Xbox button icons. Each one but
Multiplayer (which does not load, as the table says) ran beside Dead Aim through the same course of
moves (walking, jumps, crouching, strafing, aiming, firing) and was compared with Dead Aim alone,
tick for tick, up to the course's strafing, where Dead Aim alone varies by a hair from run to run.
Only Contextual Wrench and Fire changed anything, on L2 and R2 as it should; with Steam Deck Pack,
Ratchet's place and the view differed by a thousandth at most, as Dead Aim leaves the turning to it.
Challenge Bolt Streak, Challenge Environment Bolts, Challenge Minigame Skip and Charge Boots publish
Windows builds only: they were built from their source for the check. A mod that stops getting on
with Dead Aim is worth [an issue](https://github.com/gytdoo/rac2-dead-aim/issues).

## Multiplayer

Dead Aim is each player's own: other players in a party don't need it, and everyone keeps their own
layout and camera settings. Party play has not been tested yet.

## Reporting a problem

[Open an issue](https://github.com/gytdoo/rac2-dead-aim/issues) with the OpenRAC version, the disc
(USA v1.01, v2.00 or PAL), the system, the controller, and any settings changed from their defaults. The game log helps
too: `openrac-rac2-ntsc.log` (`-ntsc2.log` for v2.00, `-pal.log` for PAL) in the game's data folder, which on Linux
is `~/OpenRAC/active/rac2/data/`.

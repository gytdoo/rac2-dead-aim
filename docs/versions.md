# Versions and support

What Dead Aim does on each OpenRAC build, game disc, platform and controller, and how it gets on
with other mods. Dead Aim works out what the running build offers when the game starts: there is
nothing to set up.

## OpenRAC builds

Dead Aim supports two OpenRAC builds: the **latest release** and the **latest development build**.
It's built with the current mod SDK (1.42) but asks for no more than the release's mod interface
(1.20), and turns on each newer feature only where the running build has it. Development builds
between the two should work; they aren't tested.

| OpenRAC | Mod interface | Supported | Settings menu | Mouse and gyro |
|---|---|:---:|---|---|
| 1.0 releases | 1.14 | No (won't load) | | |
| 1.1.0 release (latest release) | 1.20 | Yes, tested | Text pages | Dead Aim's own (the Mouse and Gyro tabs) |
| Development builds before interface 1.41 | 1.21–1.40 | Not tested | Text pages | OpenRAC's own where the build has it, else Dead Aim's own |
| Latest development builds (1.1.1 development) | 1.41 and later | Yes, tested | The page in the game's own look, with live previews | OpenRAC's own keyboard, mouse and gyro |

- **Text pages** hold the same settings as the drawn page, a page a tab, in the game's own menu.
  Where the build has no mouse and gyro of its own, they add Dead Aim's Mouse and Gyro tabs. A build
  with the drawn page shows them too if the game's art can't be read.
- **The page in the game's own look** draws with Going Commando's font, button icons and menu
  shapes, which Dead Aim reads from the running game when a level is loaded (it ships none of them).
  It needs interface 1.41, which lets a mod draw pictures in its overlay. It fills the picture at
  any shape OpenRAC draws, 4:3 to 32:9: on a narrower one the preview beside the options gives way
  first, then the options' column. Its previews play under the current level's sky, read from the
  OpenRAC data (`port/<disc>/level_NN/sky.png`); without it they use a plain sky.
- **Mouse and gyro** on builds with OpenRAC's own support: Dead Aim uses OpenRAC's bindings and
  settings (open them with **`** or **Start + Select**), and its Mouse and Gyro tabs are hidden.
  On builds without it, the Mouse and Gyro tabs set Dead Aim's own mouse buttons, mouse camera and
  gyro.
- **The keyboard** has no key for L3 in OpenRAC's controls, so Wrench Throw's default button is a
  controller's. On the keyboard, Crouch + Square throws the wrench, or Wrench Throw can be set on
  another button.
- **The camera close in**: on development builds with the follow camera's stick hook
  (`rac2.camera.follow.read_stick`), the Modern camera's view looks straight along its line even
  pressed against a wall or a platform. The 1.1.0 release has no such hook; there the view can turn
  a few degrees when the camera is right up against something, as in 0.2.0.

## Game discs

| Disc | OpenRAC name | Supported |
|---|---|:---:|
| USA v1.01 | `ntsc` | Yes |
| USA v2.00 (Greatest Hits) | `ntsc2` | Yes |
| PAL (Europe) | `pal` | Yes |
| Japan | | No |

Every supported disc gets every feature, the drawn menu page included. Most of the automated testing
ran on v1.01; Auto Gadgets and the wrench toss have been checked less on v2.00 and PAL.

- **PAL runs at 50 fps** (the USA discs at 60), as the disc shipped. Dead Aim's camera,
  stick turning, eases and timings are scaled to match, so they feel the same in real time on
  every disc. The game's own speeds and timings are PAL's.
- **Languages**: on development builds (mod interface 1.35 and later tells a mod which language the
  game is in), the page follows the PAL disc's language: English, French, German, Spanish or Italian.
  The text pages of older builds, and the launcher's settings list, stay English. In English on the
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
  under Wine with a DualSense, the macOS build's not at all. Android's has none, and no Gyro tab:
  there Dead Aim uses the turn of the OpenRAC app's own gyro, where it has one (not tested).
- **On Android** OpenRAC gives screen touches as the mouse, so Dead Aim leaves the mouse to
  OpenRAC's touch buttons and camera: no Mouse tab, and a touch is never a click.
- **OpenRAC's mouse and gyro settings** changed mid-game reach Dead Aim within a second: it reads
  them from OpenRAC's settings file, in OpenRAC's data folder (checked on Linux).

## Controllers and gyro

OpenRAC does not pass the gyro to mods, and rests its own while the right stick is pushed. So Dead
Aim reads the controller itself, stick and gyro together, with the same
[SDL](https://github.com/libsdl-org/SDL) OpenRAC is built with (3.4.18) and a port of OpenRAC's own
gyro filter. Any controller whose gyro OpenRAC reads on a desktop should work, on Windows, macOS and
Linux, development builds and the 1.1.0 release alike.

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
  reports on: reading the calibration does, as OpenRAC's own gyro setting does on development
  builds and Linux's drivers do on every one (Bluetooth has not been tested).
- **On Linux**, read access to the controller's device is needed; Steam's controller rules
  (`steam-devices`) give it.
- **Steam Deck:** its gyro (and its rumble) reach the game directly only with Steam fully closed.
  Started through Steam (Game Mode), or with Steam running in the background, Steam Input holds the
  controller and passes on a desktop mapping instead: there the gyro works through Steam Input's
  "gyro as mouse", which Dead Aim turns the camera with too.
- **On development builds**, OpenRAC's own gyro turns the game's own cameras (Standard, the Glider,
  vehicles). Dead Aim's reading covers the Modern camera.

## Other mods

| Mod | With Dead Aim |
|---|---|
| Auto Gadgets (Joebannerlord) | Works. Dead Aim's own Auto Gadgets turns itself off, so his handles the gadgets; Dead Aim's menu shows its row dimmed. Auto Gadgets asks to be first in the mod list. |
| Contextual Wrench and Fire (Joebannerlord) | Works (0.2.2 on). Dead Aim leaves L2 and R2 to it, as pressed, and its menu shows those two dimmed with what they do there; the other buttons stay Dead Aim's. |
| Steam Deck Pack (Moritz Wallinger) | Works (0.2.2 on). It turns Steam Input's gyro and trackpad into the right stick, which the Modern camera follows; Dead Aim's own mouse and gyro turning stands down. |
| RAC-Board (Mateusz Kłysz) | A Ratchet & Clank (2002) mod: never loaded with Going Commando's. |
| Any other Going Commando mod | Works. None of the others change the controls or the camera. |

Dead Aim declares no conflicts: where another mod wants the same buttons or camera, Dead Aim steps
aside, and it loads after Contextual Wrench and Fire and Steam Deck Pack so they see the pad as
pressed.

Checked on 30 November 2026 against every Going Commando mod in OpenRAC's mod index: Accessibility
Pack, Auto Gadgets, Challenge Bolt Streak, Challenge Environment Bolts, Challenge Minigame Skip,
Charge Boots, Contextual Wrench and Fire, Cutscene Manager, Difficulty, HD Achievements, Item
Randomizer, Multiplayer, NG++, Platinum Weapons, Seeker Fix, Showroom Star Explorer, Stadia button
icons, Steam Deck Pack, Wrench Swap and Xbox button icons. Auto Gadgets and Contextual Wrench and
Fire were played alongside Dead Aim on the OpenRAC 1.1.0 release, the only build they load on for
now.

## Multiplayer

Dead Aim is each player's own: other players in a party don't need it, and everyone keeps their own
layout and camera settings. Party play has not been tested yet.

## Reporting a problem

[Open an issue](https://github.com/gytdoo/rac2-dead-aim/issues) with the OpenRAC version, the disc
(USA v1.01, v2.00 or PAL), the system, the controller, and any settings changed from their defaults. The game log helps
too: `openrac-rac2-ntsc.log` (`-ntsc2.log` for v2.00, `-pal.log` for PAL) in the game's data folder, which on Linux
is `~/OpenRAC/active/rac2/data/`.

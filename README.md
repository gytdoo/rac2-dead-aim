<div align="center">

<img src="https://raw.githubusercontent.com/gytdoo/rac2-dead-aim/main/docs/images/logo.png" width="520" alt="Dead Aim">

### Deadlocked-style controls and camera for Ratchet & Clank: Going Commando

[![OpenRAC mod](https://img.shields.io/badge/OpenRAC-mod-1d63bd)](https://openrac.dev/)
[![Going Commando](https://img.shields.io/badge/game-Going%20Commando-5fb0ea)](#compatibility)
[![Platforms](https://img.shields.io/badge/platforms-Linux%20%C2%B7%20Windows%20%C2%B7%20macOS%20%C2%B7%20Android-0b2a5c)](docs/versions.md#platforms)
[![GPL-3.0-or-later](https://img.shields.io/badge/license-GPL--3.0--or--later-2f8fe0)](LICENSE)

<a href="https://www.youtube.com/watch?v=_hLd2oR6oQk"><img src="https://raw.githubusercontent.com/gytdoo/rac2-dead-aim/main/docs/images/showcase.jpg" width="80%" alt="Watch the Dead Aim showcase on YouTube"></a>

</div>

An [OpenRAC](https://openrac.dev/) mod that brings Going Commando's controls and camera in line with
Up Your Arsenal and Deadlocked. All settings are in **Pause → Options → Dead Aim** and in the
launcher.

<p align="center">
<img src="https://raw.githubusercontent.com/gytdoo/rac2-dead-aim/main/docs/images/buttons-tab.png" width="49%" alt="The Buttons tab"> <img src="https://raw.githubusercontent.com/gytdoo/rac2-dead-aim/main/docs/images/camera-tab.png" width="49%" alt="The Camera tab: Aim Assist previewed">
</p>

## Install

1. In the OpenRAC launcher, select **Going Commando**.
2. Open **Mods → Add from a link** and paste `https://github.com/gytdoo/rac2-dead-aim`
3. Install, enable it and play.

Or download the ZIP from [Releases](https://github.com/gytdoo/rac2-dead-aim/releases) and add it with
**Mods → Add a mod**.

## Features

| Feature | What it does |
|---|---|
| Modern camera | A free camera for the stick, mouse and gyro. It stays where it is pointed and is kept out of walls with a swept sphere, as in Up Your Arsenal, and like Deadlocked's it hangs from Ratchet and holds level through a jump. **Position** frames Ratchet as Deadlocked and Up Your Arsenal do (6 behind, level) or as Going Commando does (closer in, tilted down to see further ahead). The **Standard** camera style keeps the game's own camera. |
| Aiming | Shots go where the crosshair points. Each weapon shows its own reticle; **Crosshair** sets their size, or turns them off in third person (first person keeps the game's own, as it shipped) or altogether. |
| Aim Movement | **On**: Aim becomes first person mode, with full movement (with the game's first-person option on, it switches to third person). **Off**: Going Commando's original stand-still aim. |
| Lock-strafe | Ratchet keeps his back to the camera while a weapon is out, always, or never. |
| Buttons | L1, L2, R1, R2 and L3 can each Jump, Fire, Crouch, Wrench, Wrench Throw, Quick Select, or Hold or Toggle the aim and the strafe: Hold to Aim and Hold to Strafe work while the button is held, Toggle switches on with a press and off with the next. |
| Wrench/Crouch | **Deadlocked**: crouching and the wrench throw don't stop a run, so Crouch + Jump long jumps and Crouch + Square throws the wrench without stopping, running or standing; wrench throws go where Ratchet aims while strafing. **Joe Wrench** also throws it in the air, high and long jumps included. **Going Commando** is the game's own crouch. |
| Wrench Throw | A button of its own for the throw, L3 by default. With Wrench/Crouch on Deadlocked or Joe Wrench it throws at once wherever Crouch + Square does; with a weapon out, the wrench comes out for the throw and the weapon goes back in hand after the catch. While strafing with the Modern camera, the wrench flies at the crosshair. On Going Commando it presses the game's own crouch throw, on the ground. |
| Auto Gadgets | Fire at a gadget's target (a Swingshot node, a Dynamo socket, something the Tractor Beam can carry, water or ice for the Thermanator, a Receiver Bot) equips and uses that gadget, then switches back to the weapon. |
| Turn speed | A slider for the stick's turning speed, 20–150%, with Deadlocked's five speeds marked on it. Holding the stick fully sideways turns faster, as in Deadlocked. With the Standard camera style it sets the game's own rotation speed. |
| Vertical sensitivity | A slider for how fast the camera tilts against how fast it turns, shown in percent, with Deadlocked's and Up Your Arsenal's marked on it. |
| Invert settings | Up/Down and Left/Right, set together with the game's own camera options. New games start with up looking up and left looking left. |
| Aim assist | Near an enemy, the stick slows down and the camera follows the target. A slider for its strength: Off, or 30% up to Deadlocked's own, with Up Your Arsenal's (75%) marked. The mouse and gyro are not affected. |
| Tight spaces | With little room behind Ratchet, the camera moves in close and Ratchet fades out. |
| Turrets and remotes | Fire shoots turrets, and with the Modern camera style the right stick, mouse and gyro aim them. Fire detonates Visibombs. |
| Spiderbot and Tankbot | A thrown bot gets the Modern camera: the stick turns it, Aim zooms in, and the bot walks where the view points; with Lock Strafe it strafes, facing the view. The Tankbot's Fire shoots (at the crosshair while strafing, straight ahead otherwise) and Crouch charges its shot; Jump, the wrench's buttons and Triangle blow a bot up, and so do the Spiderbot's Fire and Crouch. |
| Hypnomatic robot | The robot uses the same button layout and the Modern camera: Fire shoots, Wrench and Crouch fire the beam, the strafe buttons strafe, and Triangle blows it up, as the game shipped. Its shots fly at the crosshair, it shows the same crosshair, and Aim zooms in over its shoulder while it keeps walking. |
| Arenas | The Modern camera stays on in Maktar's and Joba's arenas, up the walls of Joba's drum too. |
| Curved gravity | On the Jamming Array's planetoids and in Joba's arena drum, shots land on the crosshair round the curve (the game bends a shot to follow the ground, so Dead Aim aims along that bend), and the camera turns with the gravity. First person stays level with the ground all the way round, where the game's own tips over. |
| Mouse and gyro | Uses OpenRAC's mouse and gyro settings where the build has them. The gyro works together with the right stick, on Windows, macOS and Linux, with the controllers OpenRAC supports (tested with a DualSense on Linux). On the Steam Deck, the gyro reaches the game directly only with Steam closed; started through Steam (or with Steam running), Steam Input holds the controller, so the gyro has to be mapped to the mouse there. |
| The menu | On current OpenRAC development builds, a page in Going Commando's own look (its font, icons and menu shapes, read from the running game) under an animated logo, with live previews of each camera setting in a training room under the level's sky. It fills any screen shape, 4:3 to 32:9, the left stick moves through it and changes values as the game's own menus do, its button icons follow the controller in use (PlayStation, or a letter pad's: Xbox, Switch, Steam Deck), and it speaks the game's language (English, French, German, Spanish or Italian on the PAL disc). Older builds, the 1.1.0 release included, show the same settings as text pages. |

<p align="center">
<img src="https://raw.githubusercontent.com/gytdoo/rac2-dead-aim/main/docs/images/modern-and-standard.jpg" width="70%" alt="The Modern and the Standard camera side by side"><br>
<sub>The Modern camera beside the Standard one, from the showcase video.</sub>
</p>

<p align="center">
<img src="https://raw.githubusercontent.com/gytdoo/rac2-dead-aim/main/docs/images/tankbot.jpg" width="70%" alt="Steering a Tankbot with the Modern camera"><br>
<sub>A thrown Tankbot under the Modern camera, firing at the crosshair.</sub>
</p>

<p align="center">
<img src="https://raw.githubusercontent.com/gytdoo/rac2-dead-aim/main/docs/images/planetoid-first-person.jpg" width="70%" alt="First person on a planetoid, firing upward"><br>
<sub>First person on the Jamming Array's planetoids: level with the ground, firing where the crosshair points.</sub>
</p>

<details>
<summary><b>All settings</b></summary>

Set them in **Pause → Options → Dead Aim** (on the drawn page, L1 and R1 switch tabs) or in the
launcher. The launcher shows Crosshair as a size from 0 to 1.5 with a First-person crosshair switch
(the page's two Offs), and Vertical sensitivity as a choice with a Custom sensitivity number.

**Buttons**

| Setting | Choices | Default |
|---|---|---|
| Lock Strafe | Off · With Weapon · Always | With Weapon |
| Wrench/Crouch | Going Commando · Deadlocked · Joe Wrench | Deadlocked |
| L1 · L2 · R1 · R2 | Hold to Strafe · Toggle Strafe · Jump · Fire · Crouch · Hold to Aim · Toggle Aim · Wrench · Wrench Throw · Quick Select | Jump · Hold to Aim · Crouch · Fire |
| L3 | The same, or Nothing | Wrench Throw |
| Auto Gadgets | Off · Swingshot · All | All |

**Camera**: with the **Standard** camera style, the Modern camera's rows are dimmed. Invert Settings and Turn Speed stay, both set on the game's own Options → Camera page.

| Setting | Choices | Default |
|---|---|---|
| Style | Modern · Standard | Modern |
| Position | Deadlocked/UYA · Going Commando | Deadlocked/UYA |
| Aim Movement | On · Off | On |
| Crosshair | Off · Off in Third Person · 10–150% | 30% |
| Turn Speed | 20–150%, Deadlocked's Slowest · Slower · Slow · Normal · Fast marked (Standard style: the game's Slow · Medium · Fast) | Normal (Standard style: Medium) |
| Vertical Sensitivity | 30–200%, with Deadlocked's and Up Your Arsenal's marked | Deadlocked |
| Invert Settings | Off · Vertical · Horizontal · Both | Both (for a new game) |
| Aim Assist | Off, 30–100% of Deadlocked's, with Up Your Arsenal's (75%) and Deadlocked's marked | Deadlocked |

**Invert Settings** is the game's own Options → Camera rows (Up/Down and Left/Right movement), so
changing either place changes both. Off is the game as it shipped, where pushing the stick down looks
up and left looks right. A new game starts on Both (up looks up, left looks left); a loaded save keeps
what it had.

**Mouse** and **Gyro** tabs appear only on OpenRAC builds without OpenRAC's own mouse and gyro
support (the 1.1.0 release), and set Dead Aim's own. The gyro is off there until Gyro Camera is
switched on.

| Setting (Mouse tab) | Choices | Default |
|---|---|---|
| Mouse Camera | Off · On | On |
| Sensitivity | 0.25x–4x | 1x |
| Invert Y | Off · On | Off |
| Left Click · Right Click · Middle Click | The buttons' actions, or Nothing | Fire · Wrench · Nothing |

| Setting (Gyro tab) | Choices | Default |
|---|---|---|
| Gyro Camera | Off · On | Off |
| Sensitivity | 0.25x–4x | 2x |
| Turn With | Player · Yaw · Roll · Local | Player |
| Invert X · Invert Y | Off · On | Off |

</details>

<details>
<summary><b>Auto Gadgets, gadget by gadget</b></summary>

- **Swingshot** (with **Swingshot** or **All**): the node the camera faces, standing, jumping or
  hovering. It stays out while another node is in reach.
- With **All**, also the **Dynamo** at its sockets, **Tractor Beam** at what it can carry (hold Fire to carry, let go to
  drop), **Thermanator** at water and ice (hold Fire; it stays out a few seconds so its meter can be
  read), **Hypnomatic** at Receiver Bots (hold Fire until the beam takes the bot).

A gadget only comes out where the game itself would find a target for it. With two in reach, or
the gadget already in hand, Fire does what the game's Circle does.

</details>

<details>
<summary><b>Mouse and gyro, in detail</b></summary>

- **OpenRAC builds with their own keyboard, mouse and gyro**: the mod uses OpenRAC's bindings and
  settings (change them with **`** or **Start + Select**), and applies them where the Modern camera
  turns itself.
- **The gyro**: OpenRAC doesn't share its gyro with mods, so the mod reads the controller itself,
  with the same SDL as OpenRAC and a port of OpenRAC's own gyro filter. With several controllers, it
  follows the one in use. On Linux it needs read access to it (Steam's `steam-devices` rules give it).
- **The 1.1.0 release** (and other builds without OpenRAC's own): the mod's own mouse buttons, mouse
  camera and gyro, in the Mouse and Gyro tabs.
- **Which controllers** have been tested is in [docs/versions.md](docs/versions.md#controllers-and-gyro).
  On Android the gyro is the OpenRAC app's own, where it has one (not tested).
- **On Android** the mod leaves the mouse alone, as OpenRAC's touch controls use it: no Mouse tab.

</details>

<details>
<summary><b>Where the layout applies</b></summary>

The layout applies on foot, in moves started on foot (jumps, ledges, the hover, grinding, the
Swingshot, Charge Boots, the Levitator) and as the Hypnomatic's robot. The game's own buttons come
back while swimming, at cranks, vendors and scenes, in vehicles, the Glider and the ship, and as
Clank or Giant Clank.

The Modern camera steps aside wherever the game frames the shot itself: other cameras (cranks,
turrets, scripted shots), grinding, bosses that set the camera, the Glider and Clank. In
Maktar's and Joba's arenas it stays on, stepping aside only for a set piece such as Joba's moving
platform.

</details>

## Compatibility

Going Commando USA v1.01 and v2.00, and PAL. Dead Aim supports the **latest OpenRAC release (1.1.0)** and
the **latest development builds**; development builds in between should work but aren't tested, and
the 1.0 releases can't load it. Built for Linux, Windows, macOS and Android; tested on Linux
(earlier versions on Android too). See [Versions and support](docs/versions.md) for what each OpenRAC build, disc, platform
and controller gets.

> [!NOTE]
> Dead Aim runs alongside every Going Commando mod in OpenRAC's index. Where another mod wants the
> same buttons or camera, Dead Aim steps aside: **Contextual Wrench and Fire** keeps L2 and R2,
> **Steam Deck Pack**'s gyro and trackpad turn the camera through the right stick, and with
> Joebannerlord's **Auto Gadgets** installed, Dead Aim's own Auto Gadgets turns itself off. Dead
> Aim's menu shows what another mod has taken, dimmed. See
> [Other mods](docs/versions.md#other-mods).

## Status

Tested by hand on Linux over its versions, mostly on USA v1.01: the camera, aiming, crosshairs,
menus, Auto Gadgets, grinding, cranks, swimming, the Glider, the Levitator, the Charge Boots with
Deadlocked crouch, Giant Clank, the planetoids in first and third person, Maktar's arena and Joba's
arena drum, Oozla's tractor-beam platforms, the wrench throw (standing, running and in the air, with
a weapon out and on Gravity Boots surfaces), the thrown bots, the mouse and the DualSense gyro.
Earlier versions were played on Android too, with OpenRAC's touch controls.

0.3.0 was played by hand on the USA v1.01 and PAL discs on a development build, and on the 1.1.0
release. On v2.00 it has had automated runs only. 0.3.1's changes have had automated runs on all
three discs, on the 1.1.0 release and a development build.

Not yet verified: the wrench toss and Auto Gadgets on v2.00, gyro on controllers other than the
DualSense, the mod's own mouse, multiplayer parties, and Windows and macOS.
[Reports are welcome.](https://github.com/gytdoo/rac2-dead-aim/issues)

<details>
<summary><b>Building from source</b></summary>

Needs Python 3, CMake 3.20+, Ninja and a C and C++17 compiler, and on Linux libudev's header
(`libudev-dev`). `tools/fetch_sdk.py` and `tools/fetch_sdl.py` download and verify the OpenRAC mod
SDK pinned in [sdk.lock](sdk.lock) and the SDL source pinned in [sdl.lock](sdl.lock).

```sh
python3 tools/fetch_sdk.py
python3 tools/fetch_sdl.py
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
python3 .sdk/openrac-mod-sdk-*/tools/package_mod.py build/package/rac2_dead_aim -o dist
```

The mod is `src/mod.cpp` and its parts in [src/parts](src/parts), one per subject (the camera,
aiming, Auto Gadgets, the menu and so on), with the controls, gyro and wrench toss logic as
self-contained headers beside them, tested in `tests/`.

To try a build, add the folder `build/package/rac2_dead_aim` with **Mods → Add a mod**, or link it as
`rac2-dead-aim` in the game's `plugins` folder (`~/OpenRAC/active/rac2/data/plugins/` on Linux). Pushing a tag
`v<version>` publishes a release the launcher can install. The controller drawing comes from
`tools/make_art.py` (needs Pillow), the logo from `tools/make_logo.py` (needs rsvg-convert and
shapely), the menu's title art and its animation's layers from `tools/make_header.py` (needs Pillow, plus
make_logo's shapely and rsvg-convert), and [docs/notes](docs/notes) holds the research behind the
mod.

</details>

## Credits

- **gytdoo** made Dead Aim, with Claude (Anthropic) writing much of the code.
- **[OpenRAC](https://openrac.dev/)** made the native port, the mod SDK and the
  [Going Commando](https://github.com/OpenRAC/rac2-decomp),
  [Up Your Arsenal](https://github.com/OpenRAC/rac3-decomp) and
  [Deadlocked](https://github.com/OpenRAC/rac4-decomp) decompilations the research relies on. The
  gyro filter is a port of OpenRAC's own (GPL-3.0-or-later), and the mouse's and gyro's turn of the
  game's own cameras follows its Keyboard and mouse mod in
  [openrac-mods](https://github.com/OpenRAC/openrac-mods) (GPL-3.0).
- **Joebannerlord**: Auto Gadgets is adapted from his
  [Auto Gadgets](https://github.com/Joebannerlord/openRAC-RC2-AutoGadget), and the wrench toss, the
  on-foot check and the weapon list come from his
  [Contextual Wrench and Fire](https://github.com/Joebannerlord/openRAC-RC2-contextual-wrench-throw)
  (both GPL-3.0-or-later).
- **glawks**: the Swingshot's temporary equip comes from
  [Auto Swingshot](https://github.com/glawks/auto-swingshot) (MIT, [notice](LICENSE-AUTO-SWINGSHOT)).
- **Christian**: the wrench toss's arm pose and timing come from his
  [wrench throw](https://github.com/chistianh/wrench-throw) for Ratchet & Clank (GPL-3.0).
- **Insomniac Games**: Up Your Arsenal and Deadlocked inspired the controls, the camera and the menu,
  and Deadlocked's DreadZone emblem the logo (drawn for this mod).
- **Sam Lantinga** and the SDL contributors: [SDL](https://github.com/libsdl-org/SDL) reads the
  controllers' gyro (zlib, [notice](LICENSE-SDL)).
- **Sean Barrett**: [stb_image](https://github.com/nothings/stb) decodes the menu's pictures (MIT,
  [notice](LICENSE-STB-IMAGE)).

Licensed under [GPL-3.0-or-later](LICENSE). The SDK's build files and workflow carry the
[OpenRAC Mod SDK MIT notice](LICENSE-OPENRAC-SDK), stb_image its
[MIT notice](LICENSE-STB-IMAGE), and SDL its [zlib notice](LICENSE-SDL).

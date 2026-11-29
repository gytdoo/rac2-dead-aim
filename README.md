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
| Modern camera | A free camera for the stick, mouse and gyro. It stays where you point it and is kept out of walls with a swept sphere, as in Up Your Arsenal. **Camera Position** frames Ratchet as Deadlocked and Up Your Arsenal do (6 behind, level) or as Going Commando does (closer in, looking a little down). The **Standard** camera style keeps the game's own camera. |
| Aiming | Shots go where the crosshair points. Each weapon shows its own reticle, and **Crosshair** sets their size. |
| Aim Control | **Free Movement**: holding Aim switches to first person and you can keep walking (with the game's first-person option on, it switches to third person). **Standard**: the game's stand-still aim. |
| Lock-strafe | Ratchet keeps his back to the camera while a weapon is out, always, or never. |
| Buttons | L1, L2, R1, R2 and L3 can each Jump, Fire, Crouch, Wrench, or Hold or Toggle the aim and the strafe: Hold works while the button is held, Toggle switches on with a press and off with the next. |
| Crouch Behavior | **Deadlocked**: holding Crouch doesn't stop a run, so Crouch + Jump long jumps and Crouch + Square throws the wrench while running, swapping to it first if a weapon is out. **Joe Wrench** also throws it in the air. **Standard** is the game's crouch. |
| Auto Gadgets | Fire at a gadget's target (a Swingshot node, a Dynamo socket, something the Tractor Beam can carry, water or ice for the Thermanator, a Receiver Bot) equips and uses that gadget, then switches back to your weapon. |
| Camera speed | Deadlocked's five stick speeds. Holding the stick fully sideways turns faster, as in Deadlocked. |
| Vertical sensitivity | A slider for how fast the camera tilts against how fast it turns, with Deadlocked's and Up Your Arsenal's marked on it. |
| Invert camera | Up/Down and Left/Right, set together with the game's own camera options. New games start with up looking up and left looking left. |
| Aim assist | Near an enemy, the stick slows down and the camera follows the target, with Deadlocked's or Up Your Arsenal's values. The mouse and gyro are not affected. |
| Tight spaces | With little room behind Ratchet, the camera moves in close and Ratchet fades out. |
| Turrets and remotes | Fire shoots turrets, and the right stick, mouse and gyro aim them. Fire detonates Spiderbots and Visibombs. |
| Hypnomatic robot | The robot uses your button layout: Fire shoots, Wrench fires the beam, and Crouch toggles the strafe. |
| Arenas | The Modern camera stays on in Maktar's and Joba's arenas, up the walls of Joba's drum too. |
| Curved gravity | On the Jamming Array's planetoids and in Joba's arena drum, shots land on the crosshair round the curve (the game bends a shot to follow the ground, so Dead Aim aims along that bend), and the camera turns with the gravity. First person stays level with the ground as you walk round, where the game's own tips over. |
| Mouse and gyro | Uses OpenRAC's mouse and gyro settings where the build has them. On Linux, the gyro works with the DualSense, DualShock 4, Switch Pro Controller, Joy-Cons and Steam Deck. |
| The menu | On current OpenRAC development builds, a page in Going Commando's own look (its font, icons and menu shapes, read from the running game), with live previews of each camera setting in a training room under the level's sky. It fills any screen shape, 4:3 to 32:9. Older builds, the 1.1.0 release included, show the same settings as text pages. |

<p align="center">
<img src="https://raw.githubusercontent.com/gytdoo/rac2-dead-aim/main/docs/images/planetoid-first-person.jpg" width="70%" alt="First person on a planetoid, firing upward"><br>
<sub>First person on the Jamming Array's planetoids: level with the ground, firing where you aim.</sub>
</p>

<details>
<summary><b>All settings</b></summary>

Set them in **Pause → Options → Dead Aim** (L1 and R1 switch tabs) or in the launcher.

**Buttons**

| Setting | Choices | Default |
|---|---|---|
| Lock Strafe | Off · With weapon · Always | With weapon |
| Crouch Behavior | Standard · Deadlocked · Joe Wrench | Deadlocked |
| L1 · L2 · R1 · R2 | Hold Strafe · Toggle Strafe · Jump · Fire · Crouch · Hold Aim · Toggle Aim · Wrench | Jump · Hold Aim · Crouch · Fire |
| L3 | The same, or Nothing | Nothing |
| Auto Gadgets | Off · Swingshot · All | All |

**Camera**: with the **Standard** camera style, only the Camera Style row shows.

| Setting | Choices | Default |
|---|---|---|
| Camera Style | Modern · Standard | Modern |
| Camera Position | Deadlocked · Standard | Deadlocked |
| Aim Control | Free Movement · Standard | Free Movement |
| Crosshair | Off, 10–150% | 30% |
| Camera Speed | Slowest · Slower · Slow · Normal · Fast | Normal |
| Vertical Sensitivity | 30–200%, with Deadlocked's and Up Your Arsenal's marked | Deadlocked |
| Invert Camera | Off · Vertical · Horizontal · Both | Both (for a new game) |
| Aim Assist | Off · Deadlocked · Up Your Arsenal | Deadlocked |

**Invert Camera** is the game's own Options → Camera rows (Up/Down and Left/Right movement), so
changing either place changes both. Off is the game as it comes, where pushing the stick down looks
up and left looks right. A new game starts on Both (up looks up, left looks left); a loaded save keeps
what it had.

**Mouse** and **Gyro** tabs appear only on OpenRAC builds without OpenRAC's own mouse and gyro
support.

</details>

<details>
<summary><b>Auto Gadgets, gadget by gadget</b></summary>

- **Swingshot** (with **Swingshot** or **All**): the node you look at, standing, jumping or
  hovering. It stays out while another node is in reach.
- With **All**, also the **Dynamo** at its sockets, **Tractor Beam** at what it can carry (hold Fire to carry, let go to
  drop), **Thermanator** at water and ice (hold Fire; it stays out a few seconds so you can read its
  meter), **Hypnomatic** at Receiver Bots (hold Fire until the beam takes the bot).

A gadget only comes out where the game itself would find a target for it. With two in reach, or
the gadget already in hand, Fire does what the game's Circle does.

</details>

<details>
<summary><b>Mouse and gyro, in detail</b></summary>

- **OpenRAC builds with their own keyboard, mouse and gyro**: the mod uses OpenRAC's bindings and
  settings (change them with **`** or **Start + Select**), and applies them where the Modern camera
  turns itself.
- **The gyro**: OpenRAC doesn't share its gyro with mods, so the mod reads the controller the way
  OpenRAC does, with SDL's report layouts and a port of OpenRAC's own gyro filter. It sends the
  controller no commands, follows the controller you're using, and needs read access to it (Steam's
  `steam-devices` rules give it).
- **Older builds** (the 1.1.0 release): the mod's own mouse buttons, mouse camera and gyro, in the
  Mouse and Gyro tabs. There, third-party Switch pads send no motion.
- **Outside Linux** the mod can't read the controller's gyro, so there is no Gyro tab. On Windows
  and macOS development builds OpenRAC's own gyro still turns the game's cameras; OpenRAC's Android
  app has no gyro yet.
- **On Android** the mod leaves the mouse alone, as OpenRAC's touch controls use it: no Mouse tab.

</details>

<details>
<summary><b>Where your layout applies</b></summary>

Your layout applies on foot, in moves started on foot (jumps, ledges, the hover, grinding, the
Swingshot, Charge Boots, the Levitator) and as the Hypnomatic's robot. The game's own buttons come
back while swimming, at cranks, vendors and scenes, in vehicles, the Glider and the ship, and as
Clank or Giant Clank.

The Modern camera steps aside wherever the game frames the shot itself: other cameras (cranks,
turrets, scripted shots), grinding, bosses that set the camera, the Glider, Clank and the robot. In
Maktar's and Joba's arenas it stays on, stepping aside only for a set piece such as Joba's moving
platform.

</details>

## Compatibility

Going Commando USA v1.01 and v2.00. Dead Aim supports the **latest OpenRAC release (1.1.0)** and
the **latest development builds**; development builds in between should work but aren't tested, and
the 1.0 releases can't load it. Built for Linux, Windows, macOS and Android; tested on Linux and
Android. See [Versions and support](docs/versions.md) for what each OpenRAC build, disc, platform
and controller gets.

> [!IMPORTANT]
> Dead Aim can't run alongside **Contextual Wrench and Fire**, **Steam Deck Pack**, **RAC-Board** or
> **Shoulder Camera**: the launcher marks the pair, and the game won't load them together. With
> Joebannerlord's **Auto Gadgets** installed, Dead Aim's own Auto Gadgets turns itself off. Every
> other Going Commando mod works alongside it.

## Status

Tested by hand on Linux, on the 1.1.0 release and the latest development build: the camera, aiming,
crosshairs, menus, Auto Gadgets, grinding, cranks, swimming, the Glider, the Levitator, the Charge
Boots with Deadlocked crouch, Giant Clank, the planetoids in first and third person, Maktar's arena
and Joba's arena drum, the mouse and the DualSense gyro. Automated runs cover a pass through every level, the planetoids, turrets, the
Hypnomatic's robot and Crouch Behavior.
Played on Android too, with OpenRAC's touch controls.

Not yet verified: the wrench toss and Auto Gadgets on v2.00, gyro on controllers other than the
DualSense, the mod's own mouse, multiplayer parties, and Windows and macOS.
[Reports are welcome.](https://github.com/gytdoo/rac2-dead-aim/issues)

> [!NOTE]
> The new menu page reads the game's font and menu art from the running game, so it needs a
> development build with mod interface 1.41 or later. Its previews use the current level's sky from
> your OpenRAC data, with a plain sky where there is none.

<details>
<summary><b>Building from source</b></summary>

Needs Python 3, CMake 3.20+, Ninja and a C++17 compiler. `tools/fetch_sdk.py` downloads and
verifies the OpenRAC mod SDK pinned in [sdk.lock](sdk.lock).

```sh
python3 tools/fetch_sdk.py
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
python3 .sdk/openrac-mod-sdk-*/tools/package_mod.py build/package/rac2_dead_aim -o dist
```

The mod is `src/mod.cpp` and its parts in [src/parts](src/parts), one per subject (the camera,
aiming, Auto Gadgets, the menu and so on), with the controls, gyro and wrench toss logic as
self-contained headers beside them, tested in `tests/`.

Link `build/package/rac2_dead_aim` into OpenRAC's plugin folder to try a build. Pushing a tag
`v<version>` publishes a release the launcher can install. The controller drawing comes from
`tools/make_art.py` (needs Pillow), the logo from `tools/make_logo.py` (needs rsvg-convert and
shapely), the menu's title art from `tools/make_header.py`, and [docs/notes](docs/notes) holds the
research behind the mod.

</details>

## Credits

- **gytdoo** made Dead Aim, with Claude (Anthropic) writing much of the code.
- **[OpenRAC](https://openrac.dev/)** made the native port, the mod SDK and the
  [Going Commando](https://github.com/OpenRAC/rac2-decomp),
  [Up Your Arsenal](https://github.com/OpenRAC/rac3-decomp) and
  [Deadlocked](https://github.com/OpenRAC/rac4-decomp) decompilations the research relies on. The
  gyro filter is a port of OpenRAC's own (GPL-3.0-or-later), and controller reports follow
  [SDL](https://github.com/libsdl-org/SDL)'s layouts.
- **Joebannerlord**: Auto Gadgets is adapted from his
  [Auto Gadgets](https://github.com/Joebannerlord/openRAC-RC2-AutoGadget), and the wrench toss, the
  on-foot check and the weapon list come from his
  [Contextual Wrench and Fire](https://github.com/Joebannerlord/openRAC-RC2-contextual-wrench-throw)
  (both GPL-3.0-or-later).
- **glawks**: the Swingshot's temporary equip comes from
  [Auto Swingshot](https://github.com/glawks/auto-swingshot) (MIT, [notice](LICENSE-AUTO-SWINGSHOT)).
- **Christian**: the wrench toss's arm pose and timing come from his
  [wrench throw](https://github.com/chistianh/wrench-throw) for Ratchet & Clank.
- **Insomniac Games**: Up Your Arsenal and Deadlocked inspired the controls, the camera and the menu,
  and Deadlocked's DreadZone emblem the logo (drawn for this mod).
- **Sean Barrett**: [stb_image](https://github.com/nothings/stb) decodes the menu's pictures (MIT,
  [notice](LICENSE-STB-IMAGE)).

Licensed under [GPL-3.0-or-later](LICENSE). The SDK's build files and workflow carry the
[OpenRAC Mod SDK MIT notice](LICENSE-OPENRAC-SDK), and stb_image its
[MIT notice](LICENSE-STB-IMAGE).

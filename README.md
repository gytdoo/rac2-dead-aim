<div align="center">

<img src="https://raw.githubusercontent.com/gytdoo/rac2-dead-aim/main/docs/images/logo.png" width="520" alt="Dead Aim">

### Deadlocked-style controls and camera for Ratchet & Clank: Going Commando

[![OpenRAC mod](https://img.shields.io/badge/OpenRAC-mod-1d63bd)](https://openrac.dev/)
[![Going Commando](https://img.shields.io/badge/game-Going%20Commando-5fb0ea)](#compatibility)
[![Platforms](https://img.shields.io/badge/platforms-Linux%20%C2%B7%20Windows%20%C2%B7%20macOS%20%C2%B7%20Android-0b2a5c)](docs/versions.md#platforms)
[![GPL-3.0-or-later](https://img.shields.io/badge/license-GPL--3.0--or--later-2f8fe0)](LICENSE)

<a href="https://www.youtube.com/watch?v=5DZlJHExz6g"><img src="https://raw.githubusercontent.com/gytdoo/rac2-dead-aim/main/docs/images/showcase.jpg" width="80%" alt="Watch the Dead Aim 0.4 showcase on YouTube"></a>

</div>

An [OpenRAC](https://openrac.dev/) mod that brings Going Commando's controls and camera in line with
Up Your Arsenal and Deadlocked. All settings are in **Pause → Options → Dead Aim** and in the
launcher.

<p align="center">
<img src="https://raw.githubusercontent.com/gytdoo/rac2-dead-aim/main/docs/images/buttons-tab.png" width="49%" alt="The Buttons tab: a hologram of the controller, turned to the button being set"> <img src="https://raw.githubusercontent.com/gytdoo/rac2-dead-aim/main/docs/images/camera-tab.png" width="49%" alt="The Camera tab: the Hybrid style previewed">
</p>

<p align="center">
<img src="https://raw.githubusercontent.com/gytdoo/rac2-dead-aim/main/docs/images/controllers.jpg" width="70%" alt="The Buttons tab with an Xbox pad, a Switch Pro Controller, a Steam Deck, and a keyboard and mouse"><br>
<sub>The Buttons tab shows the controller in use: here an Xbox pad, a Switch Pro Controller, a Steam Deck, and a keyboard and mouse.</sub>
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
| Modern camera | A free camera for the stick, mouse and gyro. It stays where it is pointed and is kept out of walls with a swept sphere, as in Up Your Arsenal, and like Deadlocked's it hangs from Ratchet and holds level through a jump. **Position** frames Ratchet as Deadlocked and Up Your Arsenal do (6 behind, level) or as Going Commando does (closer in, tilted down to see further ahead). The **Standard** camera style keeps the game's own camera, and **Hybrid**, the default, switches between the two: the Modern camera while Ratchet strafes or aims or steers a bot, the game's own otherwise. |
| Aiming | Shots go where the crosshair points (running toward the camera without strafing, where Ratchet faces, as the game shipped). Each weapon shows its own reticle; **Crosshair** sets their size, or turns them off in third person (first person keeps the game's own, as it shipped, and the RYNO II's with Auto Target Off) or altogether. |
| Aim Movement | **On**: Aim becomes first person mode, with full movement (with the game's first-person option on, it switches to third person). **Off**: Going Commando's original stand-still aim. |
| Rifle scopes | Aiming the Pulse Rifle or the Vaporizer, d-pad Up zooms in and Down zooms out. Crouch zooms in too, and R2 zooms out where it is set to Hold to Strafe, as the game shipped. The closer the view, the slower the stick turns it, as in Up Your Arsenal and Deadlocked. |
| First Person Mode | The game's own first-person option works with the Modern and Hybrid camera styles as Dead Aim's first-person aim does: the stick at Turn Speed, the way Invert Settings has it, with the mouse and gyro. With Standard it is the game's own, but up looks up where Invert Settings has it so. |
| Auto Target | **Standard**: the Lancer, Chopper, Minirocket Tube, Plasma Coil, Bomb Glove and Gravity Bomb, their upgrades, and the RYNO II lock on to a target near the crosshair, as the game shipped. **On**: the Lancer and the Chopper, and their upgrades, keep that lock in first person too, where the game drops it. **Off**: none of them lock on, and every shot goes where the crosshair points; the RYNO II, which has no crosshair of its own, gets the rocket launchers' one. Weapons that find their own targets by design (a Seeker Gun's rocket, the Sheepinator) are left alone, and the wrench still turns Ratchet to what he swings at. |
| Lock-strafe | Ratchet keeps his back to the camera while a weapon is out, always, or never. |
| Buttons | L1, L2, R1, R2 and L3 can each Jump, Fire, Crouch, Wrench, Wrench Throw, Quick Select, or Hold or Toggle the aim and the strafe: Hold to Aim and Hold to Strafe work while the button is held, Toggle switches on with a press and off with the next. |
| Wrench/Crouch | **Deadlocked**: crouching and the wrench throw don't stop a run, so Crouch + Jump long jumps and Crouch + Square throws the wrench without stopping, running or standing; wrench throws go where Ratchet aims while strafing. **Joe Wrench** also throws it in the air, high and long jumps included. **Going Commando** is the game's own crouch. |
| Strafe Jump | **Deadlocked**: a jump while strafing is always a jump, with the double jump after it, firing or not, as in Deadlocked. **Going Commando**: with the stick pushed sideways or backward it is a side flip or back flip, with no double jump, as the game shipped. |
| Wrench Throw | A button of its own for the throw, L3 by default. With Wrench/Crouch on Deadlocked or Joe Wrench it throws at once wherever Crouch + Square does; with a weapon out, the wrench comes out for the throw and the weapon goes back in hand after the catch. While strafing with the Modern camera, and in first person, the wrench flies at the crosshair. On Going Commando it presses the game's own throw, on the ground: Crouch + Square, or Square alone in first person. |
| Gadgets | **All Auto**: Fire at a gadget's target (a Swingshot node, a Dynamo socket, something the Tractor Beam can carry, water or ice for the Thermanator, a Receiver Bot) equips and uses that gadget, then switches back to the weapon. **Auto Swing** does it for the Swingshot only, **Auto No-Swing** for every gadget but the Swingshot. **Manual** leaves gadgets as the game shipped. **D-Pad**: on foot, the d-pad equips gadgets instead of walking (Up the Dynamo, Right the Tractor Beam, Down the Swingshot, Left the Thermanator); the same direction again brings back the weapon or wrench held last. |
| Turn speed | A slider for the stick's turning speed, 20–150%, with Deadlocked's five speeds marked on it. Holding the stick fully sideways turns faster, as in Deadlocked. With the Standard camera style it sets the game's own rotation speed. |
| Vertical sensitivity | A slider for how fast the camera tilts against how fast it turns, shown in percent, with Deadlocked's and Up Your Arsenal's marked on it. |
| Invert settings | Up/Down and Left/Right, set together with the game's own camera options. New games start with up looking up and left looking left. |
| Aim assist | Near an enemy, the stick slows down and the camera follows the target; the mouse and gyro are not slowed or pulled. A slider for its strength: Off, or 30% up to Deadlocked's own, with Up Your Arsenal's (75%) marked. With Modern and Hybrid, Off also turns off the game's own pull in first person. |
| Tight spaces | With little room behind Ratchet, the camera moves in close and Ratchet fades out. |
| Turrets and remotes | Fire shoots turrets. With the Modern or Hybrid camera style the right stick, mouse and gyro aim them together, in place of the left stick. Fire detonates Visibombs. |
| Spiderbot and Tankbot | A thrown bot gets the Modern camera (Modern and Hybrid styles): the stick turns it, Aim zooms in, and the bot walks where the view points; with Lock Strafe it strafes, facing the view. The Tankbot's Fire shoots (at the crosshair while strafing, straight ahead otherwise), and Crouch, Wrench and Square charge its shot; Jump, Wrench Throw and Triangle blow a bot up, and so do the Spiderbot's Fire, Crouch and Wrench. |
| Hypnomatic robot | The robot uses the same button layout and the Modern camera: Fire shoots, Wrench and Crouch fire the beam, the strafe buttons strafe, and Triangle blows it up, as the game shipped. Its shots fly at the crosshair, it shows the same crosshair, and Aim zooms in over its shoulder while it keeps walking. |
| Arenas, group fights and bosses | The Modern camera stays on in Maktar's and Joba's arenas, up the walls of Joba's drum too, and wherever the game only pulls its camera back for a fight: the group fights (Barlow's, one of Snivelak's) and the boss fights (Oozla's two, Endako's, Siberius's). |
| Curved gravity | On the Jamming Array's planetoids and in Joba's arena drum, shots land on the crosshair around the curve (the game bends a shot to follow the ground, so Dead Aim aims along that bend), a Tankbot's too. With the crosshair over a planetoid's curve, meeting nothing, a Tankbot's shots and the Meteor Gun's meteors go to the horizon under it. The camera turns with the gravity, a steered bot's too, and first person stays level with the ground all the way around, where the game's own tips over. |
| Mouse and gyro | Uses OpenRAC's own keyboard, mouse and gyro bindings and settings. The gyro works together with the right stick, on Windows, macOS and Linux, with the controllers OpenRAC supports (tested with a DualSense on Linux). On the Steam Deck, the gyro reaches the game directly only with Steam closed; started through Steam (or with Steam running), Steam Input holds the controller, so the gyro has to be mapped to the mouse there. |
| The menu | A page in Going Commando's own look (its font, icons and menu shapes, read from the running game) under an animated logo, with live previews of each camera and aim setting in a training room under the level's sky, and a hologram of the controller in use (a DualSense, DualShock 4 or DualShock 3, an Xbox Series or Xbox 360 pad, a Switch Pro Controller, a Steam Controller or a Steam Deck; with a keyboard and mouse, the keys that are bound and the mouse) that turns to each button as it is set while Ratchet acts out what the button does. Ratchet in the previews is the game's own, drawn as a hologram: his model from OpenRAC's data, extracted from the player's disc, and his animations read from the running game. It fills any screen shape, 4:3 to 32:9, the left stick moves through it and changes values as the game's own menus do, its button icons follow the controller in use (PlayStation, or a letter pad's: Xbox, Switch, Steam Deck), and it speaks the game's language (English, French, German, Spanish or Italian on the PAL disc). Where the game's art can't be read, the same settings show as text pages. |

<p align="center">
<img src="https://raw.githubusercontent.com/gytdoo/rac2-dead-aim/main/docs/images/camera-styles.jpg" width="70%" alt="The Modern, Hybrid and Standard camera styles side by side"><br>
<sub>The three camera styles side by side, from the showcase video.</sub>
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
launcher. That Options page has room for one mod's row beside OpenRAC's own Keyboard and Mouse:
when another mod's is there first (Steam Deck Pack's), Dead Aim's is on the title menu instead,
under Options, as text pages. The launcher shows Crosshair as a size from 0 to 1.5 with a First-person crosshair switch
(the page's two Offs), and Vertical sensitivity as a choice with a Custom sensitivity number.

**Buttons**

| Setting | Choices | Default |
|---|---|---|
| L1 · L2 · R1 · R2 | Hold to Strafe · Toggle Strafe · Jump · Fire · Crouch · Hold to Aim · Toggle Aim · Wrench · Wrench Throw · Quick Select | Jump · Hold to Aim · Crouch · Fire |
| L3 | The same, or Nothing | Wrench Throw |
| Gadgets | All Auto · Auto Swing · Auto No-Swing · Manual · D-Pad | All Auto |

**Camera**: with the **Standard** camera style, the Modern camera's rows are dimmed. Invert Settings and Turn Speed stay, both set on the game's own Options → Camera page. With **Hybrid**, Turn Speed turns both cameras.

| Setting | Choices | Default |
|---|---|---|
| Style | Modern · Standard · Hybrid | Hybrid |
| Position | Deadlocked/UYA · Going Commando | Deadlocked/UYA |
| Crosshair | Off · Off in Third Person · 10–150% | 30% |
| Turn Speed | 20–150%, Deadlocked's Slowest · Slower · Slow · Normal · Fast marked (Standard style: the game's Slow · Medium · Fast) | Normal (Standard style: Medium) |
| Vertical Sensitivity | 30–200%, with Deadlocked's and Up Your Arsenal's marked | Deadlocked |
| Invert Settings | Off · Vertical · Horizontal · Both | Both (for a new game) |

**Gameplay**: the aim rows are the Modern camera's, dimmed with the Standard style.

| Setting | Choices | Default |
|---|---|---|
| Lock Strafe | Off · With Weapon · Always | With Weapon |
| Wrench/Crouch | Going Commando · Deadlocked · Joe Wrench | Deadlocked |
| Strafe Jump | Going Commando · Deadlocked | Deadlocked |
| Aim Movement | On · Off | On |
| Aim Assist | Off, 30–100% of Deadlocked's, with Up Your Arsenal's (75%) and Deadlocked's marked | Deadlocked |
| Auto Target | Off · Standard · On | Standard |

**Invert Settings** is the game's own Options → Camera rows (Up/Down and Left/Right movement), so
changing either place changes both. Off is the game as it shipped, where pushing the stick down looks
up and left looks right. A new game starts on Both (up looks up, left looks left); a loaded save keeps
what it had.

</details>

<details>
<summary><b>Gadgets, gadget by gadget</b></summary>

- **Swingshot** (with **All Auto** or **Auto Swing**): the node the camera faces, standing, jumping or
  hovering. It stays out while another node is in reach.
- With **All Auto** or **Auto No-Swing**, the **Dynamo** at its sockets, **Tractor Beam** at what it can carry (hold Fire to carry, let go to
  drop), **Thermanator** at water and ice (hold Fire; it stays out a few seconds so its meter can be
  read), **Hypnomatic** at Receiver Bots (hold Fire until the beam takes the bot).

A gadget only comes out where the game itself would find a target for it. With two gadgets' targets
in reach, or the gadget already in hand, Fire does what the game's Circle does.

With **D-Pad**, no gadget comes out by itself. On foot, Up equips the Dynamo, Right the Tractor
Beam, Down the Swingshot and Left the Thermanator, and pressing the direction of the gadget in hand
brings back the weapon or wrench held last (the wrench if none). The Hypnomatic stays on Quick
Select. In a rifle's scope Up and Down are the zoom's while Ratchet is on the ground. In menus,
vehicles and as Clank, the d-pad is the game's own.

</details>

<details>
<summary><b>Mouse and gyro, in detail</b></summary>

- **OpenRAC's keyboard, mouse and gyro**: the mod uses OpenRAC's bindings and settings (change them
  with **`** or **Start + Select**), and applies them where the Modern camera turns itself.
- **The gyro**: OpenRAC doesn't share its gyro with mods, so the mod reads the controller itself,
  with the same SDL as OpenRAC and a port of OpenRAC's own gyro filter. With several controllers, it
  follows the one in use. On Linux it needs read access to it (Steam's `steam-devices` rules give it).
- **Which controllers** have been tested is in [docs/versions.md](docs/versions.md#controllers-and-gyro).
  On Android the gyro is the OpenRAC app's own, where it has one (not tested).

</details>

<details>
<summary><b>Where the layout applies</b></summary>

The layout applies on foot, in moves started on foot (jumps, ledges, the hover, grinding, the
Swingshot, Charge Boots, the Levitator) and as the Hypnomatic's robot. The game's own buttons come
back while swimming, at cranks, vendors and scenes, in vehicles, the Glider and the ship, and as
Clank or Giant Clank.

The Modern camera steps aside wherever the game frames the shot itself: other cameras (cranks,
turrets, scripted shots), grinding, the Glider and Clank. Where the game only pulls its camera back
for a fight it stays on: Maktar's and Joba's arenas, the group fights (Barlow's, one of Snivelak's),
the boss fights of Oozla, Endako and Siberius, and Tabora's and Grelbin's leviathans. There it steps
aside only for a set piece such as Joba's moving platform or the side views of Aranos's prison and
Snivelak's other two fights.

</details>

## Compatibility

Going Commando USA v1.01 and v2.00, and PAL. Dead Aim needs **OpenRAC 1.2.0** or newer: it supports
the latest release (1.2.0) and the latest development builds, and older releases can't load it.
Built for Linux, Windows, macOS and Android; tested on Linux (earlier versions on Android too). See
[Versions and support](docs/versions.md) for what each OpenRAC build, disc, platform and controller
gets.

> [!NOTE]
> Dead Aim declares no conflicts with other mods. Where one it knows wants the same buttons or
> camera, Dead Aim steps aside: **Contextual Wrench and Fire** keeps L2 and R2, **Steam Deck
> Pack**'s gyro and trackpad turn the camera through the right stick, and with Joebannerlord's
> **Auto Gadgets** installed, Dead Aim's own Gadgets setting turns itself off. Dead Aim's menu shows
> what another mod has taken, dimmed. Other mods change on their own schedule:
> [Other mods](docs/versions.md#other-mods) has what was checked, and when.

## Status

Tested by hand on Linux over its versions, mostly on USA v1.01: the camera, aiming, crosshairs,
menus, Auto Gadgets, grinding, cranks, swimming, the Glider, the Levitator, the Charge Boots with
Deadlocked crouch, Giant Clank, the planetoids in first and third person, Maktar's arena, Joba's
arena drum and Barlow's group fight, Oozla's tractor-beam platforms, the wrench throw (standing,
running and in the air, with a weapon out and on Gravity Boots surfaces), the thrown bots,
the mouse and the DualSense gyro.
Earlier versions were played on Android too, with OpenRAC's touch controls.

0.4.0 was played by hand on the USA v1.01 disc on OpenRAC 1.2.0, with a DualSense and its gyro:
the Hybrid camera, Tabora's and Grelbin's leviathans, Siberius's convoy, Maktar's arena, Snivelak's
turrets, the gadgets on All Auto, Auto No-Swing and D-Pad, the Hypnomatic's robot, the wrench throw,
first-person Aim Movement, and the new menu. On v2.00 and PAL it has had automated runs only, the menu in
each of the PAL disc's languages included.

0.4.1's mouse fix was measured in automated runs on all three discs (mouse motion fed to the game,
the turn of the picture read back tick by tick), then played by hand on the USA v1.01 disc with the
stick, the mouse and the DualSense's gyro.

0.4.2 was measured in automated runs on all three discs: the moves, the cameras (every Swingshot target
the runs could reach among them), every Turn Speed and Vertical Sensitivity, the mouse and the gyro (the
game's First Person Mode included), Aim, Aim Assist, the crosshairs, Auto Gadgets (at the Dynamo's,
Tractor Beam's, Thermanator's and Hypnomatic's targets on twelve levels, with a gun or the wrench in
hand), the bots and turrets, the weapon wheel and the pause menu; random play with random settings,
judged against rules of play; and random play with every option set as the game shipped, identical
tick for tick to the game without the mod. It was then played by hand on the USA v1.01 disc on
OpenRAC 1.2.0, with a DualSense and its gyro: Joba, its arena drum, and Barlow's first path with the
group fight at its end.

0.4.3's fixes were measured in the same runs, with a check added for each. The runs were then
repeated with Dead Aim's own settings changed (Lock Strafe, the camera styles, the moves and aiming)
and with OpenRAC's (screen shapes and field of view, frame rate, draw distance, the console fixes,
cutscenes, keyboard and mouse), and beside each of the other Going Commando mods. It was then played
by hand on the USA v1.01 disc on OpenRAC 1.2.0, with a DualSense and its gyro, a different mix of
settings at each stop: Joba (Modern, Lock Strafe Always, Joe Wrench, a hoverbike race; the game's
First Person Mode with Aim's third person; the double jump with Fire held on the Bomb Glove, Decoy
Glove and Synthenoids; the Visibomb Gun with Aim Movement off, the wrench throw in first person, the
RYNO II and its crosshair with Auto Target Off), all of Endako (Lock Strafe Off, Aim Movement off,
Auto Target On, its boss included), Siberius in Standard and again in Modern (Gadgets on the D-Pad,
the convoy), Oozla's first visit with both boss fights (Lock Strafe Off; the crosshair off in third
person, the camera's Going Commando position, Aim Assist off), and the Jamming Array's planetoids
(the Visibomb Gun with Aim Movement on, the Meteor Gun, the Tankbot's camera and shots all the way
around).

Not yet verified: the gyro and the menu's hologram with controllers other than the DualSense (the other
models were checked by telling the game which controller it has), multiplayer parties, and Windows and
macOS.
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
aiming, Auto Gadgets, the menu and so on). Beside them are self-contained headers: the controls, gyro,
wrench toss, texture pack names and sharp font, tested in `tests/`, and the game model reader,
controller models and title art the menu draws with.

To try a build, add the folder `build/package/rac2_dead_aim` with **Mods → Add a mod**, or link it as
`rac2-dead-aim` in the game's `plugins` folder (`~/OpenRAC/active/rac2/data/plugins/` on Linux). Pushing a tag
`v<version>` publishes a release the launcher can install. The controller holograms' models come from
`tools/make_pads.py` (needs numpy and shapely), the logo from `tools/make_logo.py` (needs rsvg-convert and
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
  gyro filter and the menu's sharp text are ports of OpenRAC's own (GPL-3.0-or-later), and the mouse's
  and gyro's turn of the game's own cameras follows its Keyboard and mouse mod in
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
- **chalk3422**: for finding and reporting issues.
- **prototype6006-hash**: for finding and reporting issues.
- **Insomniac Games**: Up Your Arsenal and Deadlocked inspired the controls, the camera and the menu,
  and Deadlocked's DreadZone emblem the logo (drawn for this mod).
- **Sam Lantinga** and the SDL contributors: [SDL](https://github.com/libsdl-org/SDL) reads the
  controllers' gyro (zlib, [notice](LICENSE-SDL)).
- **Sean Barrett**: [stb_image](https://github.com/nothings/stb) decodes the menu's pictures (MIT,
  [notice](LICENSE-STB-IMAGE)).
- **Yann Collet**: the menu finds a PCSX2 texture pack's pictures by the
  [xxHash](https://github.com/Cyan4973/xxHash) names PCSX2 gives them (BSD 2-Clause,
  [notice](LICENSE-XXHASH)).

Licensed under [GPL-3.0-or-later](LICENSE). The SDK's build files and workflow carry the
[OpenRAC Mod SDK MIT notice](LICENSE-OPENRAC-SDK), stb_image its
[MIT notice](LICENSE-STB-IMAGE), SDL its [zlib notice](LICENSE-SDL), and the xxHash code its
[BSD notice](LICENSE-XXHASH).

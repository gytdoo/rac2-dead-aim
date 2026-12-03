# Changelog

## 0.3.1

A pass over the whole mod after 0.3.0: fixes for aiming, the toggle buttons, the wrench throw and the
menu, and a library half the size that holds only what the mod uses. It also answers the review
that held 0.3.0 on OpenRAC's mod index.

### Why 0.3.0 was held

- **What happened**: OpenRAC's mod index reads what each new version's libraries are able to call,
  without running them. In 0.3.0 it found `RegisterRawInputDevices`, a Windows function that can be
  used to watch the keyboard, so it held the version for a person to look at. It also listed
  functions that start programs, which do not hold a version.
- **Where it came from**: SDL, the library 0.3.0 began using to read controllers' gyros. SDL's raw
  input driver, for Xbox controllers, is what calls that function, and it asks Windows for gamepads
  only, not the keyboard. Dead Aim had the driver turned off, since those controllers have no gyro,
  but its code was still in the file. The functions that start programs are general ones of SDL's
  that Dead Aim never calls.
- **What it means for 0.3.0**: it does not watch the keyboard or the screen, and starts no programs.
  It was withdrawn from the index all the same, on 2026-12-03, so that this version is checked on
  its own.
- **The fix**: the raw input driver is no longer built in, and neither is SDL's table of all its
  functions, which had kept the unused ones in the file. Windows' other ways to a controller that
  give no gyro (XInput, Windows Gaming Input, GameInput) are left out as well, and so is SDL's video
  side. The gyro is read as before.
- **What remains**: the index still lists the mod as loading code at run time. That is SDL opening the
  system's own controller libraries, which the gyro needs.
- **So that it stays fixed**: every build's libraries are now read the way the index reads them
  (`tools/check_imports.py`), and one that would be held fails the build before a version is tagged.

### The library and the gyro's reader

- **Half the size**: Linux's library is 1.2 MB, from 2.6 MB in 0.3.0.
- **It rests while no gyro is wanted**: it looks at the controllers every 50 ms instead of every 2,
  and its turn is not read at all under the Standard camera on development builds (OpenRAC turns
  that one itself) or beside Steam Deck Pack.
- **More controllers without a gyro are left to OpenRAC alone** (Stadia, Shield, Luna and the
  Nintendo Classic pads), and SDL's environment variables can no longer switch them back on.
- **Closing the game** stops the reader for good; it could be started again by a late call.

### Aiming and the camera

- **Aim Assist in first person** (Aim Movement: On) slows and follows at the enemy under the
  crosshair. It measured from the third-person camera, which stays behind while Aim is held, so it
  took hold of little there. The same view now decides when the Pulse Rifle's and Vaporizer's
  crosshair blinks on a target.
- **A fast flick of the mouse or gyro** on development builds is no longer taken for one of the
  game's own camera cuts, which gave the camera the turn twice.
- **A cutscene that starts while the camera is in close** shows Ratchet whole, not faded.
- **Leaving first-person aim on a planetoid** sets the camera by the ground Ratchet stands on then,
  not the ground where the aim began.
- **OpenRAC's own mouse and gyro settings** (development builds) are read from wherever OpenRAC
  keeps its data, on every system. 0.3.0 looked in one Linux folder, and went by the settings as
  they were when the game started where the file was elsewhere. To find the file, Dead Aim asks
  OpenRAC for its own data folder, so an empty `mod-data/rac2-dead-aim` folder appears there.

### Buttons

- **Toggle Strafe and Toggle Aim**: a button held through a menu, or pressed in the pause menu and
  still down when play is back, no longer counts as a new press.
- **A toggle left on when its button is given another action** switches off; nothing could have
  switched it back.
- **Leaving the pause menu while steering a bot** no longer blows the bot up with the Cross or
  Triangle that closed the menu.

### The wrench throw and Auto Gadgets

- **Wrench Throw on a Gravity Boots surface**, with Wrench/Crouch on Deadlocked, throws with the
  game's own throw. It did nothing there, or put the weapon away and brought it back.
- **A throw given up before the wrench is out** no longer brings the wrench out afterward.
- **A throw asked for where Ratchet cannot throw** is dropped. It could go off when he next could.
- **Wrench Throw with an Auto Gadget in hand** gives back the weapon held before the gadget.
- **Picking the weapon held before in the Quick Select while an Auto Gadget is out** is taken as the
  player's choice: Auto Gadgets leaves it in hand.
- **Pausing in the middle of a Wrench Throw press** (Wrench/Crouch on Going Commando) no longer
  carries the press into the menu.

### The menu

- **Sliders stop at their ends** on the drawn page: one step past Aim Assist's highest went round to
  Off. Cross still steps a slider round.
- **Restore Defaults** asks "Restore every Dead Aim setting?", which is what it does.
- **The launcher's settings page** uses the menu's names (Style, Position), and its mouse and gyro
  sections say which OpenRAC they are for: the 1.1.0 release. Newer builds use OpenRAC's own.
- **The controller drawing** no longer draws 746 invisible rectangles each frame.
- **The previews keep their smoothness** however long the game has been open; their clock lost
  precision by the hour.
- **The page reads the game's font and shapes more carefully**: it waits for both to be in memory,
  and checks that each piece lies inside the game's memory before reading it.

### Under the hood

- Removed: two tables of addresses the mod never reached (checked in every level of all three
  discs), an unused gyro helper, a setting's leftover switch, and the help lines of pages that show
  none.
- The build fails if the version in the manifest and the one the menu shows differ, and the tests
  check that every text of the menu has its line in each language.

## 0.3.0

The PAL disc, the Spiderbot and Tankbot under the Modern camera, a clearer menu, sliders for Turn
Speed and Aim Assist, and a Quick Select button.

### The PAL disc

- **Going Commando's PAL disc** is supported, on the 1.1.0 release and development builds alike.
  Every feature works on it, the menu page included (on builds that draw it).
- **PAL runs at 50 fps**, the USA discs at 60. Dead Aim's camera, stick turning,
  eases and timings are scaled to match, so they feel the same in real time on every disc.

### The gyro

- **The gyro on Windows and macOS** turns the Modern camera, together with the right stick, as on
  Linux (not yet tested on either).
- **More controllers**: the mod reads them with the same SDL as OpenRAC now, instead of its own
  reading of a few. Third-party PlayStation, Switch and 8BitDo pads with a gyro are new.

### The Spiderbot, the Tankbot and the robot

- **The Modern camera follows a thrown bot**: the right stick, mouse and gyro turn it, Aim zooms in,
  and the bot walks where the view points. With Lock Strafe on it strafes, facing the view.
- **The Tankbot's Fire shoots** (at the crosshair while strafing, straight ahead otherwise) and
  **Crouch charges** its shot. Jump, Square, the Wrench and Wrench Throw buttons and Triangle blow a
  bot up; the Spiderbot, which has no gun, blows up on Fire and Crouch too.
- **The Hypnomatic's robot**: Crouch fires its beam (as Square does), instead of switching the strafe;
  Triangle still blows it up, as the game shipped.

### The menu

- **Clearer names and descriptions** for every setting: Wrench/Crouch (its Standard now Going
  Commando), Style, Position (Deadlocked/UYA, Going Commando), Aim Movement (On, Off), Turn Speed and
  Invert Settings. Crouch's description names the player's own buttons for its throws and jumps.
- **Turn Speed** is a slider, 20 to 150 percent, with Deadlocked's five speeds marked on it.
- **Aim Assist** is a slider: Off, or 30 percent up to Deadlocked's own, with Up Your Arsenal's (75)
  marked.
- **Crosshair** turns off in two steps: in third person only (first person keeps the game's own, as
  it shipped), or altogether.
- **Vertical Sensitivity**, Turn Speed and Aim Assist name a game's own value (Deadlocked, Up Your
  Arsenal, Normal) and show the percent between them.
- **Quick Select** is a new button choice (the game's Triangle).
- **The left stick** changes a setting with left and right, as the d-pad does.
- **Restore Defaults** asks in the page's own panel instead of the game's question.
- **The page speaks the game's language**: English, French, German, Spanish or Italian, as the PAL
  disc is set, in the game's own font (its accented letters too). Its weapons, gadgets and options
  go by the game's own names in each language, and the other games by the names they had in Europe
  (Ratchet: Gladiator, Ratchet and Clank 3); on the PAL disc the English page uses them too.
- **The previews**: Ratchet is a hologram at his size in play, switching on as each preview comes
  up. Crosshair shows the game's own reticles weapon by weapon, behind him and in first person, so
  both Offs show what each view keeps. Aim Movement shows both sticks and the camera's glide into
  first person. The sticks are a DualShock 2's, pushed the way the player's Invert Settings have it.
- **The previews keep playing while a setting changes.** Each one turns the view between fixed
  points, at the Turn Speed and Vertical Sensitivity set and from the Position set, so a new value
  shows at once in the middle of it, and every loop ends where it began. With the Standard style they
  turn at the game's own rotation speeds.
- **The frames stay whole at any window size**: in a smaller window, rows could lose their border or
  a side of it.
- **Button icons on letter pads** (Xbox, Switch, the Steam Deck) are drawn on the game's own button
  shapes, at their size, the letters centered and in color: Xbox's own, and on a Nintendo controller
  the Super Famicom's.

### Fixes

- **Pausing in the middle of a wrench throw or an Auto Gadget** no longer runs out its waits, which
  could leave Ratchet without the weapon he had in hand.
- **Changing Wrench/Crouch to Going Commando in the middle of a throw** gives the weapon back.
- **The game's own camera keeps its smoothing** after Ratchet sinks in deadly liquid with the Modern
  camera on.

Saved settings carry over: Turn Speed's and Aim Assist's old choices are steps on their sliders.

## 0.2.2

Room for other mods, and shorter help.

- **Other mods first.** Where another mod wants the same thing, its way is kept and Dead Aim's
  steps aside, so they can be on together (no more conflicts declared):
  - **Contextual Wrench and Fire** keeps L2 and R2: Dead Aim leaves those two buttons as pressed,
    and its menu shows them dimmed, with what they do there.
  - **Steam Deck Pack** turns Steam Input's gyro and trackpad into the right stick, which the
    Modern camera follows: Dead Aim's own mouse and gyro turning stands down, so the camera never
    turns twice.
  - **Auto Gadgets** (Joebannerlord's): Dead Aim's own Auto Gadgets already stayed off with it;
    the menu now shows the row dimmed, saying so.
  - Dead Aim loads after Contextual Wrench and Fire and Steam Deck Pack, so they see the buttons
    as pressed.
- **Help text** under each setting no longer repeats the choice shown above it.
- **The version** shows beside the logo on the menu page, small: the laser that draws the wordmark's
  line runs on to bring it in, and the logo's glint flows over it too.

## 0.2.1

A Wrench Throw button, throws that never stop Ratchet, the Hypnomatic's robots aiming like
Ratchet does, a camera that keeps clear of Oozla's platforms and Joba's drum, and a tidier menu.

### The wrench

- **Wrench Throw** (new): a button of its own for the throw, on **L3 by default**. With Crouch
  Behavior on Deadlocked or Joe Wrench it throws at once wherever Crouch + Square throws; with
  Standard, it presses the game's own throw on the ground.
- **No more stops.** Standing or crouched, Crouch + Square and Wrench Throw now toss the wrench at
  once, as on the run, instead of the game's crouch-throw that held Ratchet for a second.
- **With a weapon out**, the wrench comes out for the throw and the weapon goes back in hand after
  the catch, standing, running or (Joe Wrench) in the air, where Square used to become the Hyper
  Strike.
- **At the crosshair.** A throw made while strafing (lock-strafe with a weapon, or a held strafe)
  flies at what the crosshair is on, as shots do, with the Modern camera. Lock-strafe holds through
  the throw.
- **Joe Wrench** throws on Gravity Boots surfaces too (magnetic strips, Joba's drum walls), and in
  every jump, high and long ones included.
- A second press while the wrench is out counts only in the moment before the catch; one made
  early in the flight no longer throws by itself when the wrench comes back.

### The Hypnomatic's robots

- **The Modern camera follows them**, instead of the game's camera.
- **Their shots fly at the crosshair**, up, down and sideways, as Ratchet's weapons do, and they
  show the same crosshair, at the Crosshair setting's size.
- **Aim** zooms the camera in over the robot's shoulder instead of the game's stand-still look, so
  the robot keeps walking and strafing while aiming.
- **Taking one over** cuts cleanly to the camera behind it, crosshair centered from the start.

### Buttons

- **Hold to Strafe** and **Hold to Aim** are the new names of Hold Strafe and Hold Aim. Saved
  settings carry over.
- The Hypnomatic's robots: Hold to Strafe and Toggle Strafe strafe as on foot, with Crouch toggling
  the strafe only for a layout that has no strafe button.

### Camera

Much of the Modern camera was rebuilt this release, following how Up Your Arsenal's and Deadlocked's
cameras work in their decompilations: where it hangs from, what may pull it in, and how its view is
aimed. Where that shows:

- **Deadlocked's eye.** The Modern camera hangs from Ratchet himself, as Deadlocked's does, and
  holds level through a jump: all the way through a single jump, and through a double jump until it
  would drop below his feet. Landing on something higher, it rises into place at the length it
  keeps, with no dive in first.
- **Oozla's tractor-beam platforms**: no sudden zoom when looking up on one (its top counts as a
  floor past its edge), no dive when flipping onto one, and no catching inside one.
- **Joba's drum**: the camera no longer dips through the curved floor.
- **Objects** (crates, enemies, a platform drifting past) no longer pull the camera in by crossing
  its line, only by touching it, as in Deadlocked.
- **Close in**, pressed against a wall or a platform, the view looks straight along the camera's
  line instead of flicking from side to side (on OpenRAC development builds; the 1.1.0 release
  keeps 0.2's view there).
- After a camera switch, the Modern camera's view is its own from the first moment; the game used
  to ease it in from the shot before over about a second.

### The menu

- **The logo comes alive.** On opening the page, the emblem settles in and its crosshair fires: a
  bolt races along the wordmark's scan line, drawing it, and the letters open out of the line. Then
  the crosshair and the V breathe with a slow pulse of light, and a glint runs along the line every
  7 to 10 seconds.
- **The Standard camera style** keeps every Camera row in place: the Modern camera's settings are
  dimmed and skipped, while **Invert Camera** and **Camera Speed** stay, Camera Speed then setting
  the game's own camera rotation speed (Slow, Medium, Fast) from its Options → Camera page.
- **The left stick** moves through the page's rows, as on the game's own menus.
- **On the keyboard** the L3 row shows a controller's L3: OpenRAC's keyboard has no key for it (it
  showed the movement keys, WASD).
- The controller drawing on the Buttons tab holds still while moving through the rows and changing
  them, and the rows keep their height.
- Clearer wording here and there.

## 0.2.0

A new menu, more camera settings, the Modern camera in the arenas, true aim on curved gravity
(Joba's drum, the planetoids) and a new logo.

### The menu

- On current OpenRAC development builds (mod interface 1.41 and later), **Pause → Options → Dead
  Aim** is a new page drawn in Going Commando's own look: the game's font, button icons and menu
  shapes, read from the running game (nothing of the game's is shipped with the mod). Options on
  the right, a picture of what they do on the left, and what the chosen value does under them.
- **Live previews** on the Camera tab play each setting as it is set, in a little training room
  under the current level's own sky (taken from the OpenRAC data): Camera Style, Camera Position,
  Camera Speed, Vertical Sensitivity, Invert Camera, Aim Assist and Aim Control run on the mod's
  real numbers, and Crosshair shows the crosshair at the size it has in play.
- The Buttons tab's controller is larger and redrawn (its sticks, bumpers and triggers), and it
  lights everything a row touches: Crouch Behavior lights the crouch button with Square for
  Deadlocked, and Square and Cross for Joe Wrench, along with any shoulder or L3 doing the same.
- Help texts show the device's own button icons (the game's own on a PlayStation pad).
- The page fills the screen at any shape, from 4:3 to 32:9: on a narrower one the preview gives way
  first, and the controller's face-button labels move under it.
- Every build before interface 1.41, the 1.1.0 release among them, shows the settings as text
  pages, with Dead Aim's Mouse and Gyro tabs where the build needs them. The previous drawn page is
  gone.

### Settings

- **Camera Style** is the Camera row's new name, and its **Classic** choice is now **Standard**
  (saved settings carry over).
- **Camera Position** (was Camera Distance): **Deadlocked**, the default, puts the camera 6 behind
  his eye and level, as Deadlocked and Up Your Arsenal do; **Standard** is now Going Commando's own
  framing, closer in (about 4.7) and looking 6.3 degrees down at the ground ahead.
- **Invert Camera** (new): Off, Vertical, Horizontal or Both. It reads and sets the game's own
  Options → Camera rows (Up/Down and Left/Right movement), so the two always agree. A new game
  starts on **Both** (up looks up, left looks left: as the game shipped, both are the other way); a
  loaded save keeps its own. The Modern camera, and the mouse and gyro turning the game's cameras,
  read Left/Right as the game's own camera does.
- **Vertical Sensitivity** is one slider, 30 to 200 percent of the turning speed, with Deadlocked's
  and Up Your Arsenal's marked on it. The separate Custom row is gone; saved settings carry over.
- **L3** (the left stick pressed in, which the game doesn't use) can now be given an action.
  Nothing by default.
- **Hold and Toggle actions**: Toggle strafe is now **Hold Strafe** and Aim is **Hold Aim** (each
  works while held), and the new **Toggle Strafe** and **Toggle Aim** switch on with a press and off
  with the next. Toggle Aim lets go in menus and scenes. Every button lists each Hold beside its
  Toggle.

### Camera

- The Modern camera's eye sits 2.0 over his feet, as Deadlocked's and the game's do: a ceiling test
  meant for roofs had lowered it to about 1.7 everywhere.
- In close quarters the camera closes in on Ratchet's head instead of hovering over it, and he
  stays visible until it is really close.
- No more jerk jumping up a ledge into a doorway (Barlow's): the ceiling test started from the
  ground he had left, took the ledge for a ceiling and dropped the eye a unit or more.
- No more shake pressed against a wall: the game's own camera, still running underneath, tugged the
  eye a new way each tick; its springs are stilled while Modern holds the camera.
- Backing into a wall, the camera comes in smoothly instead of in steps.
- Wedged into a corner looking up, the view no longer shudders harder and harder.
- **The arenas** (Maktar's and Joba's) now have the Modern camera too. It used to stand aside for
  the arena's own camera there. Set pieces, such as Joba's moving platform, are still the game's.
- **Joba's drum and the planetoids**: jumping onto a wall, the camera turns with the gravity and
  stays behind Ratchet. Looking up from low, it presses in over the drum's floor, never through it
  to the far side.

### Aiming

- **On curved gravity** (Joba's arena drum, the planetoids), shots land on the crosshair. The game
  turns a flying shot to keep its angle to the ground, so a shot sent straight at an enemy round the
  curve climbed away over it. Dead Aim now sends it along the curve the game carries it on.
- The aim assist finds an enemy's middle by his own up under custom gravity, not the world's.

## 0.1.3

- Crouch Behavior: Crouch + Square on the run with a weapon out swaps to the wrench and throws it
  without stopping (it stopped him in the game's crouch). Fire then brings the weapon back, as
  after the game's own Square.
- The Hypnomatic's robot: on Yeedil's Receiver Bots, Fire shoots (it fired the Hypnomatic's beam,
  which stays on the Wrench button).
- The menu's crosshair preview stays round in widescreen (it stretched with the picture; the game's
  own crosshair was round all along).

## 0.1.2

- Auto Gadgets: the Tractor Beam keeps hold of what it carries through a jump (it let go at once),
  and when it does let go with Fire held, the weapon comes back without firing.
- Fixed: with the game's first-person option on, L1 and L2 were held back in menus and scenes too.
- Planetoids: first person stays level through a vendor or a lift too, and a respawn no longer turns
  the view. The Classic camera leaves the game's own first person as it is there.

## 0.1.1

Planetoids and first person.

- Planetoids: first person (holding Aim, or with the game's first-person option on) stays level with
  the planetoid's surface as Ratchet walks round. The game's own keeps its view fixed and tips toward the
  ground, then off into space. Holding Aim there now goes into first person, as everywhere else.
- Planetoids: shots go where the crosshair points, up and down included, instead of always along the
  ground. In flight they keep their angle to the surface, as the game's own first-person shots do.
- Fixed: with the game's first-person option on and a weapon out, lock-strafe fired the weapon by
  itself (the game's strafe button fires in first person).

## 0.1.0

The first pre-release, for testing. Every setting is in **Pause → Options → Dead Aim** and in the
launcher.

### Controls

- Lock-strafe: Ratchet keeps his back to the camera while a weapon is out, always, or never.
- L1, L2, R1 and R2 can each be Jump, Fire, Crouch, Aim, Wrench or Toggle strafe. Defaults: L1 Jump,
  L2 Aim, R1 Crouch, R2 Fire.
- Crouch Behavior: **Deadlocked** (holding Crouch doesn't stop a run, so Crouch + Jump long jumps
  and Crouch + Square throws the wrench while running), **Joe Wrench** (the throw in the air too),
  or **Standard** (the game's crouch).
- Auto Gadgets: Fire at a gadget's target uses the Swingshot, Dynamo, Tractor Beam, Thermanator or
  Hypnomatic, then switches back to the weapon.
- Fire also shoots turrets and detonates a thrown Spiderbot or Visibomb, and the Hypnomatic's robot
  uses the same layout.
- The game's own controls stay in water, at cranks and vendors, in vehicles, and as Clank or Giant
  Clank.

### Camera and aiming

- Modern camera: a free camera for the stick, mouse and gyro, kept out of walls with a swept sphere
  as in Up Your Arsenal, and working on the Jamming Array's planetoids. **Classic** leaves every
  camera to the game.
- Shots go where the crosshair points. Each weapon shows its own reticle, and Crosshair sets their
  size.
- Aim Control: **Free Movement** (hold Aim for first person and keep walking; with the game's
  first-person option on, Aim switches to third person instead) or **Standard**.
- Deadlocked's five stick speeds. Holding the stick fully sideways turns faster.
- Vertical sensitivity: Deadlocked's, Up Your Arsenal's, or a custom one.
- Aim assist with Deadlocked's or Up Your Arsenal's values. The mouse and gyro are not affected.
- In tight spaces the camera moves in close and Ratchet fades out.

### Mouse and gyro

- Uses OpenRAC's own mouse and gyro settings where the build has them. On the 1.1.0 release, the
  mod's own Mouse and Gyro tabs.
- On Linux, the gyro works with the DualSense, DualShock 4, Switch Pro Controller, Joy-Cons and
  Steam Deck, through a port of OpenRAC's own gyro filter.
- On Android, touches stay with OpenRAC's touch buttons and camera.

### Compatibility

- OpenRAC 1.1.0 or a development build, with Going Commando USA v1.01 or v2.00.
- Built for Linux, Windows, macOS and Android. Linux and Android have been tested; Windows and macOS
  not yet.
- Joebannerlord's Auto Gadgets takes over from Dead Aim's own. Contextual Wrench and Fire, Steam
  Deck Pack, RAC-Board and Shoulder Camera are declared conflicts.

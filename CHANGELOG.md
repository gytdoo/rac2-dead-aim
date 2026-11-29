# Changelog

## 0.2.0

A new menu, more camera settings, the Modern camera in the arenas, true aim on curved gravity
(Joba's drum, the planetoids) and a new logo.

### The menu

- On current OpenRAC development builds (mod interface 1.41 and later), **Pause → Options → Dead
  Aim** is a new page drawn in Going Commando's own look: the game's font, button icons and menu
  shapes, read from the running game (nothing of the game's is shipped with the mod). Options on
  the right, a picture of what they do on the left, and what the chosen value does under them.
- **Live previews** on the Camera tab play each setting as it is set, in a little training room
  under the current level's own sky (taken from your OpenRAC data): Camera Style, Camera Position,
  Camera Speed, Vertical Sensitivity, Invert Camera, Aim Assist and Aim Control run on the mod's
  real numbers, and Crosshair shows the crosshair at the size it has in play.
- The Buttons tab's controller is larger and redrawn (its sticks, bumpers and triggers), and it
  lights everything a row touches: Crouch Behavior lights the crouch button with Square for
  Deadlocked, and Square and Cross for Joe Wrench, along with any shoulder or L3 doing the same.
- Help texts show your device's button icons (the game's own on a PlayStation pad).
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
  starts on **Both** (up looks up, left looks left: the game as it comes has both the other way); a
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
  without stopping (it stopped him in the game's crouch). Fire then brings your weapon back, as
  after the game's own Square.
- The Hypnomatic's robot: on Yeedil's Receiver Bots, Fire shoots (it fired the Hypnomatic's beam,
  which stays on the Wrench button).
- The menu's crosshair preview stays round in widescreen (it stretched with the picture; the game's
  own crosshair was round all along).

## 0.1.2

- Auto Gadgets: the Tractor Beam keeps hold of what it carries through a jump (it let go at once),
  and when it does let go with Fire held, your weapon comes back without firing.
- Fixed: with the game's first-person option on, L1 and L2 were held back in menus and scenes too.
- Planetoids: first person stays level through a vendor or a lift too, and a respawn no longer turns
  the view. The Classic camera leaves the game's own first person as it is there.

## 0.1.1

Planetoids and first person.

- Planetoids: first person (holding Aim, or with the game's first-person option on) stays level with
  the planetoid's surface as you walk round. The game's own keeps its view fixed and tips toward the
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
  Hypnomatic, then switches back to your weapon.
- Fire also shoots turrets and detonates a thrown Spiderbot or Visibomb, and the Hypnomatic's robot
  uses your layout.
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
- Vertical sensitivity: Deadlocked's, Up Your Arsenal's, or your own.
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

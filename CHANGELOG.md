# Changelog

## 0.4.3

Fixes for what was reported on 0.4.2, and for more found in testing.

Thanks to chalk3422 for finding and reporting issues.

- **Bosses**: in the boss fights where the game only pulls its camera back (Oozla's two, Endako's,
  Siberius's), Dead Aim's camera and aim stay on, as in the arenas, where they stepped aside for the
  whole fight.
- **Moves**: the double jump comes with Fire held on the Bomb Glove, the Decoy Glove and the
  Synthenoids too. A strafing jump turned about in the air (jump left, double jump right) no longer
  stops Ratchet at the landing, and on Gravity Boots surfaces and planetoids a strafing Ratchet no
  longer slows down with the view tilted down or up. With Strafe Jump on Deadlocked, Jump held while
  strafing through a Visibomb's flight no longer comes out as a flip.
- **Shots on planetoids, Joba's arena drum and Gravity Boots surfaces**: every weapon's shot lands
  on the crosshair, as the Lancer's did; the others went over or under a point far off, most in the
  drum. On a planetoid with the crosshair over the curve, meeting nothing, the Meteor Gun's meteors
  go to the horizon under it, where they were thrown high over it. In first person, leaving a
  Gravity Boots surface levels the view, where it kept the surface's tilt and the camera took that
  tilt once Aim was let go.
- **Auto Target**: Off holds for the RYNO II too: its rockets go where the crosshair points, and it
  now has a crosshair.
- **Auto Gadgets**: on PAL discs, the Thermanator brought out for a pool no longer goes back unused
  now and then.
- **Spiderbot and Tankbot**: with OpenRAC's Low-latency mouse camera on, turning their camera with
  the mouse no longer stutters. On planetoids their camera follows the curve under the bot, where it
  kept Ratchet's up, tilting into the ground and turning upside down the farther the bot went, and
  the Tankbot's shots there reach the crosshair, where most went into the ground short of it.
- **Wrench Throw**: in first person the wrench flies at the crosshair, where with a weapon out it
  went up to 30 degrees off, and with Wrench/Crouch on Going Commando the button no longer ducks the
  view. On Gravity Boots surfaces with a weapon out, Fire right after the throw no longer cancels
  it, a throw pressed in a jump no longer goes off on landing, one pressed stepping off an edge is
  thrown on the run, and one pressed in a Charge Boots dash gives the weapon straight back. A throw
  pressed while another is under way no longer goes off by itself a second or more later.
- **Hybrid**: handing the camera back to the game no longer jumps the view in when something comes
  up close behind Ratchet, swings it up to 30 degrees at the top of a Thruster high jump or as the
  Gravity Boots catch him, or rocks it side to side as the camera moves back out from close behind
  him.
- **Camera**: the Modern camera no longer turns a quarter circle away when the game resets its own
  camera under it (landing in a crouch on a lift as it starts), or jumps up in one frame when it
  takes the view as Ratchet lands on a ledge above. With Aim Movement off, letting Aim go with the
  camera pressed in close no longer leaves it over his head looking 70 degrees down, or under him;
  pressing Aim at a wall no longer turns the view away for a frame; the end of a Visibomb's flight
  no longer leaves the camera past a wall or jumps it in; and a jump toward a camera held close by a
  wall just after Aim no longer launches Ratchet upward (the cause of the Siberius truck launch
  fixed in 0.4.2, reached another way).
- **Aim**: hit while aiming in first person, the view goes to the close camera in one step, where it
  cut to the far camera first. A Visibomb fired in first person launches from the aim's view, as
  with Aim Movement off, where it cut to a view from behind Ratchet for two frames. Where the game
  frames a shot itself (the side-view group fights, some lifts and moving platforms), Aim with Aim
  Movement on is the game's own aim, easing in and out as the game shipped, where it cut into first
  person and back out in a single frame.

## 0.4.2

A round of fixes and polish: every move, camera and aim setting gone through against the game as it
shipped, on all three discs.

Thanks to chalk3422 and prototype6006-hash for finding and reporting issues.

- **Moves**: with Crouch held on the run (Wrench/Crouch on Deadlocked), every jump is a long jump
  however Jump is mashed, and only a double tap of Crouch starts the Charge Boots (its second tap as
  Ratchet lands on a slope too, where it stopped him in a crouch). Strafing jumps (Strafe Jump on
  Deadlocked) no longer flip by mistake, lose speed landing backward or refuse the double jump with
  Fire held, and a stop while strafing no longer hops Ratchet forward.
- **Wrench Throw**: a press a moment early waits for its turn, where it was lost or only crouched
  Ratchet, and once asked for, a throw always comes, unless the Wrench button is pressed after it, or
  he jumps first on a Gravity Boots surface. Ratchet is no longer left holding the wrench instead of
  his weapon after a weapon is picked during a throw, a swing at the catch, a fall, a throw on a
  Gravity Boots surface, or a hit or a dash with the Wrench button held since the throw. Jump
  pressed around a throw no longer makes a flip or a high jump, and a throw cut short no longer
  crouches Ratchet again.
- **Buttons held** through a menu, a scene, a turret or a bot no longer count as pressed again when
  play goes on, nor does an action's second button pressed while its first is held (with Crouch,
  after a swim, that could start the Charge Boots).
- **Camera**: it no longer shakes coming in at a wall (by up to 10 degrees in Boldan's streets), goes
  in and out under a stair or a low overhang, is pulled all the way in by something reaching over
  Ratchet, or dives into his head under his ship. The eye follows slams, glides and ledges without a
  bounce, the Swingshot's camera no longer sticks behind a pillar or cuts back on landing, and close
  in, everything Ratchet wears or holds fades with him. With the camera in close, a fall into water no
  longer flashes the view another way for a moment: the camera eases out, Ratchet faded as it goes
  (Notak).
- **Group fights**: where the game pulls its camera back for a group fight (Barlow's at the end of its
  first path, one of Snivelak's), Dead Aim's camera and aim stay on, as in the arenas, where they
  stepped aside until the last enemy fell.
- **Checkpoints, falls and scenes**: after a death, a fall out of a level or a level's own scene, the
  camera goes on from the level's own camera or the scene's last view, where it could show the old
  place, start in Ratchet's head, or cut, turn or flash a moment later (Dobbo, Endako, Notak, Oozla).
- **Taking the view** from the game's camera (Hybrid's switch, or back from a camera of the game's
  own): the picture goes on as it was, where it could turn by up to 40 degrees (looking down out of a
  slam too), flip, jump, drop under a ledge or tilt by up to 60 degrees at once. Back from a level's
  own camera, a tilt it left up to 10 degrees off the player's eases back, where it stayed off
  (Aranos).
- **Hybrid**: turning the game's camera by a wall no longer shakes or jumps the view, a jump back
  toward the camera no longer swings it around, and after Aim, in a fast slam, or on the move looking
  steeply down, the game's camera takes the view back only once it has settled, where it whipped
  around or jumped.
- **Aim**: in Hybrid, Aim glides in from the game's camera, and let go, the view keeps its tilt.
  The stand-still aim (Aim Movement Off) comes back smoothly, with no flash on a tap and no tip up
  at the sky with Ratchet's back to a wall. With Modern and Hybrid, the game's First Person Mode
  turns by Turn Speed and Invert Settings, with the mouse and gyro too; with Standard, up looks up
  there where Invert Settings has it so. On Oozla's Gravity Boots walkway, first person no longer
  shakes in a jump between its surfaces, and letting go of Aim there keeps the view's tilt.
- **Mouse, keyboard and gyro**: the gyro no longer shows each third-person turn twice (as 0.4.1 fixed
  for the mouse) or loses its up and down in a stutter. OpenRAC's Aim sensitivity and Reset camera
  key work with Dead Aim on, and the gyro's "Only while aiming" goes by Dead Aim's Aim and Strafe.
- **Aim Assist**: the view follows a moving enemy near the crosshair, where it turned the other way,
  and in third person looking down too. A movement stick resting just off center no longer counts as
  pushed, and a mouse or gyro player is left alone. Set to Off with Modern or Hybrid, it also turns
  off the game's own pull in first person.
- **Weapons**: the Pulse Rifle and Vaporizer fire as soon as Aim's view is in, and their scope zooms
  in with d-pad Up and out with Down, the look slowing as it zooms in. The Minirocket Tube,
  Megarocket and Plasma Coil have their crosshair in first person. Shots fired running at the camera
  go where Ratchet faces, and after a strafe in first person his body and dashes follow the view.
- **Weapon wheel and pause menu**: opening either, or swapping with Triangle, no longer drops Aim
  (Toggle Aim stays on too) or slips the camera, and a menu that pauses the game (the wheel does
  unless Quick Select Pause is off) no longer cancels a throw or an Auto Gadget.
- **Bots, Visibomb and turrets**: the view keeps the player's look as a bot is thrown or done and as a
  missile ends, a bot thrown in a jump with the wrench in hand has its own view and buttons, a button
  pressed as one blows up no longer acts on Ratchet, and the left stick no longer turns a turret the
  right stick aims.
- **Auto Gadgets**: Fire during a throw or just after the catch no longer brings out a gadget and
  leaves Ratchet holding the wrench. With the wrench in hand, the Dynamo works at two sockets side by
  side and the Thermanator freezes a pool, where they came out and went away with nothing done.
- **Solid air**: the game's invisible object at its camera no longer blocks or launches Ratchet once
  the Modern camera is close behind him.
- **Invert Settings**: a loaded save keeps its own, where each load set them back.
- **A crash of the original game** no longer happens with Dead Aim on: after a shot fired in a jump
  at a wall, a weapon change just as Ratchet stopped running could end the game.
- **Menu previews** show the crosshair play shows, Toggle Aim as two presses, Strafe Jump with
  Strafe held where Lock Strafe is off, and the mouse moving the way the view turns.

## 0.4.1

A small fix for the camera snapping back when the mouse stops suddenly.

- **Snap back**: on the Dead Aim camera in third person (Modern, and Hybrid while strafing), each
  turn of the mouse was shown twice for a moment: the view ran a step ahead of the mouse and
  snapped back when the mouse stopped, by about 9 degrees after a hard flick that ended at once.
  The view now turns with the mouse exactly. A controller's stick or gyro that reaches OpenRAC as a
  mouse (through Steam Input, for one) took the same path and is fixed with it. First-person aim
  and Going Commando's own camera were not affected.

## 0.4.0

A Hybrid camera, now the default, a Buttons tab rebuilt around a hologram of the controller in use,
a Gameplay tab with Strafe Jump and Auto Target, and gadgets on the d-pad. Dead Aim now needs
OpenRAC 1.2.0 or newer; 0.3.1 remains the version for older releases.

Thanks to chalk3422 for finding and reporting issues.

### New

- **Hybrid camera**, the new default style: the Modern camera while Ratchet strafes or aims, on a
  turret or steering a bot, and Going Commando's own otherwise. Each switch starts from the view as
  it was, and Turn Speed turns both cameras. A Modern or Standard choice already made is kept.
- **Strafe Jump** (Gameplay tab): on Deadlocked, the default, a jump while strafing is always a
  jump, with the double jump after it (with Lock Strafe on, that is most jumps with a weapon out).
  Going Commando keeps the side flip and back flip, as the game shipped.
- **Auto Target** (Gameplay tab): Standard, the default, is the game as it shipped. On keeps the
  Lancer's and the Chopper's lock in first person too, where the game drops it. Off stops the
  Lancer, Chopper, Minirocket Tube, Plasma Coil, Bomb Glove and Gravity Bomb from locking on, so
  every shot goes where the crosshair points.
- **Gadgets**: Auto Gadgets is now Gadgets, with a new Auto No-Swing (every gadget but the
  Swingshot) and a new D-Pad: on foot, the d-pad equips the Dynamo, Tractor Beam, Swingshot and
  Thermanator instead of walking, and the same direction again brings back the weapon or wrench
  held last.

### The menu

- **Buttons tab**: a hologram of the controller in use (a DualSense, DualShock 4, DualShock 3, Xbox
  Series or Xbox 360 pad, Switch Pro Controller, Steam Controller or Steam Deck) turns to the button
  being set and presses it, beside a small scene of Ratchet doing what the button is set to. With a
  keyboard and mouse, the tab shows the keys that are bound and the mouse.
- **Previews**: Ratchet in the previews is the game's own model and animations, read from the
  running game and drawn as a hologram, and a small controller works its stick and buttons along
  with each scene.
- **Gameplay tab**: Lock Strafe, Wrench/Crouch, Aim Movement and Aim Assist move there, beside
  Strafe Jump and Auto Target.
- **Sharper text**: the page's text and button icons are as sharp as the game's own HUD text at any
  window size, and the page follows a texture pack's fonts and crosshairs (OpenRAC's own packs and
  PCSX2's).
- **Mouse and gyro**: with OpenRAC's own keyboard, mouse and gyro on every supported build, Dead
  Aim's Mouse and Gyro tabs are gone.

### Fixes

- **Turrets**: with OpenRAC's mouse or gyro, a turret no longer keeps pitching up or down by itself
  (reported on 0.3.1). The gyro and the right stick aim together, and the left stick follows Invert
  Settings as the right stick does.
- **Leviathans**: the Modern camera and its crosshair stay on when Tabora's and Grelbin's leviathans
  come up, where the game's camera took over.
- **Moving ground**: the camera turns with a turning platform under Ratchet, and a ship or platform
  under him is as solid to it as the level (on Siberius's convoy it no longer goes out through the
  ships' walls and floors).
- **Beside Steam Deck Pack**: when another mod's page takes the pause menu's one free row, Dead
  Aim's page is on the title menu, under Options, rather than missing.

## 0.3.1

Fixes for aiming, the buttons, the wrench throw and the menu, a charged shot on Square for the
Tankbot, and a library half the size. It also answers the review that held 0.3.0 on OpenRAC's mod
index.

### Why 0.3.0 was held

OpenRAC's mod index reads what each new version's libraries are able to call. In 0.3.0 it found
`RegisterRawInputDevices`, a Windows function that can be used to watch the keyboard, and held the
version for review. The function came with SDL, the library 0.3.0 began using to read controllers'
gyros: SDL's driver for Xbox controllers calls it, for gamepads only. Dead Aim had that driver
switched off, but its code was still in the file. 0.3.0 never watched the keyboard or the screen,
and has been withdrawn in favor of this version.

0.3.1 builds in only the parts of SDL the gyro needs, and every build is now checked against the
index's rules before release. The index still notes that the mod loads code at run time: that is
SDL opening the system's own controller libraries.

### Changes and fixes

- **Tankbot**: Square and the Wrench button now charge its shot, as Crouch does. Jump, Wrench Throw
  and Triangle still blow a bot up.
- **Aiming**: Aim Assist now works in first person (Aim Movement: On), and a fast flick of the
  mouse or gyro no longer turns the camera twice on development builds.
- **Camera**: a cutscene that starts with the camera in close shows Ratchet whole, and leaving
  first-person aim on a planetoid follows the ground he stands on.
- **Buttons**: Toggle Strafe and Toggle Aim no longer flip when their button is held through a
  menu, and switch off if the button is given another action. Leaving the pause menu while
  steering a bot no longer blows it up.
- **Wrench throw**: Wrench Throw works on Gravity Boots surfaces with Wrench/Crouch on Deadlocked.
  A throw that cannot start is dropped instead of going off later, and with an Auto Gadget in hand
  the weapon held before comes back.
- **Menu**: sliders stop at their ends (one step past Aim Assist's highest went round to Off), and
  Restore Defaults asks "Restore every Dead Aim setting?", which is what it does.
- **OpenRAC's own mouse and gyro settings** (development builds) are found wherever OpenRAC keeps
  its data, on every system.

### Lighter

- The library is half the size: 1.2 MB on Linux, from 2.6 MB.
- The gyro's reader rests while no gyro is in use.
- The Buttons tab no longer draws 746 invisible rectangles each frame.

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

# Planetoids: gravity, first person and shots

How Going Commando handles its sphere worlds (the Jamming Array's planetoids), and what Dead Aim
changes there. Offsets are from the hero block at 0x189E20 (the mod's `kHero`). Paths are in the
[rac2 decompilation](https://github.com/OpenRAC/rac2-decomp), under `src/` (a bare file name under
`src/levels/shared/`). Confidence: H read in the code, M inferred, L a guess.

## 1. The gravity

- A level header can carry a sphere entry: an int flag, then the center's x, y, z
  (`levels/shared/L00_002FC7A0-00300618-g8.c:391-399`). Its w is forced to 1.0, so gravity points
  at the center and he walks on the outside. No radius is stored. H.
- At hero init the center is copied to hero+0xB0, which stays put while the level's own global
  moves between levels: read it from the hero (`L00_002A3B80.c:146-147`). H.
- The mode byte hero+0x22C3 is written each tick: 0 down, 1 a strip's axis, 2 about the center.
  Mode 2 is set exactly when the sphere flag is on and the axis flag off (`L00_002D3400.c:79-89`). H.
- Hero+0x2C0 is his gravity, downward: (0, 0, -1) on level ground. His matrix's third row,
  hero+0x20, is his up, and in mode 2 it leans with the gravity (`hero_update_lean_reference`,
  `L00_002B91C0.c:144-159`). M.
- Measured on the Jamming Array (level 26, USA v1.01): the center is (500, 200, 500), the radius
  about 30, and Ratchet starts about 31 degrees off its top, at (499.9, 215.4, 526.0).

## 2. The game's first person

- It is allowed there: neither `hero_is_action_allowed` nor the menu toggle checks the gravity. H.
- The view (`UpdateHeroAimAndTransitions`, `L00_002D3798-aim-g8.c:72-152`): when the gravity's z
  (hero+0x2C8) is above -0.99, the look vector hero+0x14E0 is taken into his frame (the matrix at
  +0x40), its yaw and pitch clamped to 85 degrees there, and put back (the matrix at +0x00). Within
  8 degrees of straight up it uses the world's frame instead. H.
- The camera (`hero_update_camera_block`, `L00_002D64B8.c:36-56`): the eye is his position plus
  1.5 along hero+0x20, it looks along +0x14E0, and its right is the look crossed with hero+0x20, so
  its roll follows his up. H.
- **The flaw:** the look vector is kept in the world. As he walks round, his up turns under it, so
  a level look ends up pointing at the ground and then off into space. Seen in game with the mod
  off: walking from the start, the view went to open sky within four seconds. H.

## 3. Shots

- `part_steer_effect_direction` (`game/002FEE70.c:42-100`) runs while the sphere flag is on. Each
  tick it turns a shot's velocity as the local up turned since the last tick, keeping its speed. So
  a shot keeps its angle to the surface: a level one follows the curve and one fired upward keeps
  climbing. H.
- It steers the Lancer and Heavy Lancer, the Gravity Bomb (which also falls toward the center), the
  Seeker, Hoverbomb, Mini-Nuke, Visibomb, Lava Gun, mini-turrets and others. The Vaporizer's bolt is
  not steered and flies straight. H.
- The first shot's direction: in first person a ray from the camera, pitch included, clamped to 20
  degrees of +0x760. In third person the game fires along +0x760, his facing, with no pitch. No
  path drops the pitch for a straight shot. H.
- Measured with the mod (level 26): a Lancer bolt fired 38 degrees up left at about 32 degrees to
  the surface and held 32 degrees for its 20 units.

## 4. What Dead Aim does

- **First person is the game's own, kept level:** each tick `first_person_carry` turns +0x14E0 by
  the turn the follow camera's up made since the last tick. That up follows his hero+0x20
  smoothly, so over a walk round it is the turn the game gives its shots. It is used under any
  custom gravity, so crossing the game's 8-degree switch near the top does not jolt the look, and
  neither does a Gravity Boots jump on Oozla's walkway, where his own up flips 5 degrees each tick
  (until 0.4.2 the carry used his up, and the look shook there). And under the world's gravity,
  where that up springs back to straight over about half a second after a custom gravity ends
  (section 3a of rac2-special-situations.md): until 0.4.3 the carry took straight up the moment
  his gravity switched, so a tilt under 10 degrees came back in one tick and a bigger one (the
  walkway's curve, 45) was never taken back, the look kept tilted. It runs with the Modern camera
  while the first-person option is on (or he aims), and with Hybrid while he aims. A turn of more
  than 10 degrees in a tick (a respawn, a level) is taken as it is; walking
  round a planetoid turns his up about half a degree a tick. The mod's own first-person turning
  (stick, mouse, gyro) and its hand-off into first person (`view_from_camera`) work about the same
  up the game uses.
- **Shots go at the crosshair's point** in third person too, pitch included, as the game's first
  person aims them. In flight the game's steering keeps them at that angle to the surface, so each
  is sent the way that steering carries to the point (`curved_aim`, a log spiral).
- **Over the curve, meeting nothing** (0.4.3, `over_the_curve` in `src/parts/aim.ipp`): the
  crosshair's point 30 units on is then out in the air past the ball's edge, and a shot turned
  with the ground to it climbs away the whole way: a Tankbot's 12 degrees over the crosshair in
  the picture, the Meteor Gun's meteors 9 to 12 (thrown 36 degrees up). A Tankbot's shots and a
  lobbed weapon's throw go to the point where the view passes nearest the ball's center, its
  horizon; looking up off the ball, out along the view (the meteors then 2 degrees under the
  crosshair at most). Ratchet's shots still go through the point 30 units on, bowing up to 6
  degrees over the crosshair on the way: sent to the horizon or along the view they went 8 under,
  and in one view 25 over (left for 0.5). What is left of the Meteor Gun's rise is the game's own
  third-person lob (3 to 5 degrees over the crosshair where it meets the ground; its first person
  fires nearly flat, 4 to 7 under). Checked on the bench (curve_shots, tank_shot_planet).
- **Lock-strafe in first person:** the game's L1 and L2 fire there, so in play the mod never holds
  them while the game's first person shows (the game strafes there itself).
- **Tried and dropped:** the Modern camera brought into his eyes as a stand-in first person. It
  showed a faded Ratchet and lagged his jumps, and the carried first person needs neither.

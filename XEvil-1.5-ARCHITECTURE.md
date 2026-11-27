# XEvil 1.5: source archaeology

All source locations below refer to `original/source/`, never the patched copy.
Recovered and inspected on 2026-10-16. This is Steve Hardt's June 1996 **1.5**,
not 1.5.1e, the mutant fork, or 2.x. See `notes/PROVENANCE.json` for acquisition
records and `BUILD-MODERN.md` for the compatibility work and test boundaries.

## Provenance and historical environment

The SunSITE snapshot `xevil-1.5.src.tgz` and the GWDG X.org mirror's
`xevil1.5.tar.Z` decompress to the **same tar byte stream** (SHA-256
`aa23e61c2c15eae1ad70853f8a080287d49666d3ee80a4a4728804b4d301645e`).
All 886 extracted regular files match. A second download from ibiblio's current
arcade directory also matches the snapshot's compressed bytes.

The README is signed Steve Hardt, 6/1/96; source file mtimes are June 3;
the LSM says version 1.5, entered 17JUN96. These support an early June 1996
release, rather than treating a mirror's July upload or 2002 snapshot-copy date
as the release date. `game.C:58` independently defines `VERSION "1.5"`.
`xevil1.5.README` describes its changes from 1.4, including smarter, noncolliding
Doppelgangers, cloaking, doors, and Walkers. The author's addresses include
hardts@mit.edu, hardts@netscape.com, and hardts@alum.mit.edu. Source notices
license the program under GPL version 1 or later.

`README1.5.compiling` requires a C++ compiler and Xlib. The author used g++ and
SGI C++/cfront, chiefly developing on SGI, DEC 5000, and Sun 4 machines. The
Makefile also supports i386 Linux, FreeBSD, DEC Alpha, HP700, and AIX. Alpha
support matters: this was already intended to be more portable than a strictly
32-bit x86 game. Typical link libraries are just `-lX11 -lm`; some historical
platforms add socket or vendor libraries. There is **no Xpm dependency in 1.5**.

## Architecture map

```text
main.C:61 main
  X event draining -> Game::process_event (game.h forwards to Ui)
  Game::clock (game.C:672)
    Ui::clock (ui.C:694) -> viewport/status redraw and messages
    World::clock (world.h:228) -> empty hook in 1.5
    Locator::clock (locator.C:439)
      collision_checks -> Physical::avoid/collide
      Physical::intelligence -> Intel::clock
      Physical::act -> derive next state
      die phase -> Physical/Creature::die
      Physical::update -> commit state
      spatial-grid maintenance -> add pending objects -> delete dead objects
    scenario progression / reincarnation / object refill

World + Blueprints (world.C/h) <-> Area / Pos / Vel / Loc (area.*, coord.*)
Locator (locator.C/h) owns Physical bodies and Human/Enemy/Neutral controllers
Physical -> Moving -> Creature -> behavior mixins -> concrete actors (actual.*)
Intel -> Human | Machine -> Enemy | Neutral -> LemmingIntel
Item -> Weapon -> Gun/Cutter; Shot -> concrete projectiles
Ui + Panel subclasses (ui.C/h) -> Xvars (utils.h) -> Xlib
actual.C includes bitmaps/*/*.bitmaps -> static contexts + compiled sprite bits
```

This is one process, one thread, with a tick simulation and polymorphic actors.
`main.C:74` runs forever, polls each X display, advances the game, and sleeps
with `select()`. The default quantum is 40 ms (`game.C:73`). Timing subtracts
process CPU time measured by `clock()`, not elapsed monotonic time, so stalls
and remote X latency do not produce a modern real-time catch-up simulation.

`Game` owns `World`, `Locator`, `Ui`, and `GameObjects` by value (`game.C:575`).
It manages levels, training, duels, scenarios, title/demo scenes, lives, and
refill policies. This orchestration is separate from low-level actor updates.
The UI opens the display during construction, **before** normal argument
parsing; even `-help` requires a usable display.

### Simulation, geometry, and entity lifecycle

`World` stores a fixed-capacity `char map[][]` of 16×16-pixel tiles
(`world.h:290`, `coord.h:40`). Tile codes include walls, ladders, and an up/down code; posters and doors
use auxiliary square data. `World::clock` is an empty hook in this release. `Blueprints` generates room connections and platform layouts;
`World::reset` starts at `world.C:856`. Auxiliary tagged-union squares represent
posters and paired doors. This is procedural generation, not an external map
format or asset database.

`Area` is the collision/visibility geometry abstraction; `Pos`, `Vel`, `Acc`,
`Size`, `Loc`, `Dim`, and ordered direction constants provide the math vocabulary.
`Moving::act` (`physical.C:875`) integrates velocity and calls `update_next`
(`:1227`); `World::open_offset` and its helpers resolve penetration against tiles.
`Creature::update` (`:2338`) recomputes touching surfaces, hanging corners, and
ladder availability after movement.

`Locator` is both object registry and spatial index. Bodies get an `Id`; brains
get an `IntelId`. `Identifier` (`id.h:31`) holds an array index and unique generation
value, reducing stale-handle errors after slot reuse. This predates the modern
arena/generational-handle pattern. `Locator::add` (`locator.C:191`) reserves an ID
immediately but queues insertion; insertion is committed near the end of `clock`
(`:537`). Its header describes this as the beginning of the next tick; executable
ordering is more precise. New bodies do not act during the tick that created them.

A grid cell covers 4×4 world tiles (64×64 pixels). Collision candidates come from
neighboring cells (`locator.C:840`). Alive/mapped/collidable filters and the
`dontCollide` exclusion apply before overlap tests. The lighter actor gets
`avoid`; both get `collide`; an actor participates in at most one collision pair
per tick. This ordering is gameplay behavior a rewrite must preserve.

Most mutable values have current and `Next` forms: position, health, velocity,
stance, visibility, etc. `act` derives state; `update` commits it. Death is a
separate phase between them. Side effects and a few exceptions mean this is not
a fully immutable or order-independent simulation. Health **zero is alive**;
negative health means dead (`physical.h:111`). Corpses can persist, then be
removed by timer or damage (`physical.C:2338`).

### Actors, weapons, AI, rendering, and configuration

`Physical` supplies identity, health/mass, controller linkage, damage, visibility,
and lifecycle. `Moving` adds graphics, velocity, collision geometry, and animation.
`Creature` adds stance, ladder/door handling, biological properties, and corpses.
`Sticky`, `Walking`, `Flying`, `Fighter`, `User`, etc. are virtual-`Creature`
behavior mixins. `actual.h` defines concrete actor/item types; `actual.C`
implements them. The historical `CLASSES` file is a useful inheritance map but
contains old spellings and should not override executable declarations.

`Item` is a falling body with held/unheld state. `User` holds fixed arrays of
item/weapon IDs and selected indices. `Weapon` supplies inventory lifecycle;
`Gun` (`actual.C:1546`) launches concrete `Shot` objects and manages ammo/timers;
`Cutter` implements contact weapons. Examples include pistol/machine gun shells,
lances, laser, fireballs, missiles, stars, and special swap/frog projectiles.
`Shot::collide` (`physical.C:1427`) and `Shot::act` (`:1449`) apply damage and
wall/lifetime behavior; grenades and bombs use their own falling/timed paths.

Human and AI controllers are separate from bodies. `Human::clock`
(`intel.C:420`) transfers one queued command into the actor and resets it.
`Machine::clock` (`:505`) runs a timer-based strategy machine: wander to a
position, pursue/flee a target, or return to master. It searches nearby actors
and items, chooses attacks, and navigates using stance/capability tests. It is
heuristic steering, not A* pathfinding or a behavior-tree framework.

`Ui` uses straight Xlib and a custom `Panel` hierarchy for buttons, text,
toggles, editable fields, and control learning. `Ui::process_event` (`ui.C:620`)
dispatches X events; `viewport_key_press` (`:1936`) maps keys into `ITcommand`;
`Ui::dispatch` (`:1263`) queues a human command. Key repeat depends on X keyboard
events; the old per-tick repeat block is disabled. Rendering uses server-side
pixmaps, XBM bitmaps, per-sprite clip masks, and small offscreen redraw buffers.
`Ui::draw` (`:1025`) draws world/actors; `Locator::draw_area` (`locator.C:922`)
repaints dirty regions, including previous-position shadows. `Moving::draw`
uses `XCopyArea` and clip origin/mask (`physical.C:964`). No OpenGL is involved.

Resources are compiled into the binary: `.bitmaps` files contain not only bitmap
includes but contexts, constants, and method definitions (`actual.C:41`). X
pixmaps are initialized lazily on first draw. The server supplies named colors
and the fixed `9x15` font. There is no runtime image-directory requirement.

Multiplayer is one simulation opening multiple local/remote X displays, up to
six displays and human colors; this is not a separate client/server game protocol.
Two keyboard sets also exist. Configuration is command-line options, X resources
(`Game::process_x_resources`, `game.C:1694`), and in-session control learning.
`app-defaults` contains samples. No savegame serialization was found. No audio
engine, audio device access, or sound-library link dependency was found in 1.5.
`xshow` is an optional sprite-development utility, not part of the game build.

## Ninja

The class is `Ninja` (`actual.h:1027`), class ID `A_Ninja` (`actual.h:57`):

```cpp
class Ninja: public virtual Creature, public Sticky, public Fighter,
public User {
```

`Creature -> Moving -> Physical` is the body chain; `Sticky`, `Fighter`, and
`User` also virtually inherit `Creature`. The most-derived constructor explicitly
constructs the single shared `Creature` (`actual.C:2312`). Ninja's explicit
forwarders resolve competing inherited methods. `is_sticky`, `is_fighter`, and
`is_user` all return true.

`Ninja::act` (`actual.C:2413`) deliberately calls:

```cpp
Sticky::_act();
Fighter::_act();
Creature::act();
User::_act();
```

The underscore routines contribute behavior without recursively calling the
shared base twice. `Creature::act` must precede `User::_act` so held items/weapons
follow the computed next position. `Ninja::update` (`:2424`) commits fighter
state then creature state. Collision dispatch is Fighter, then User, then
Creature (`:2447`); death drops inventory before creature corpse handling (`:2434`).

Wall/ceiling behavior is **shared Sticky code**, also used by Alien and Huggers,
not a large Ninja-specific movement routine. `Sticky::_act`
(`physical.C:4125`) gets current command/touching/stance, disables gravity when
attached, sets wall (`CO_r/CO_l`), ceiling (`CO_up`), ground, ladder, or air stance,
then interprets commands. On a right wall, `IT_UP` accelerates along `CO_r_UP`
(`:4370`); on the ceiling, left/right accelerate along `CO_up_L/CO_up_R`.
Jump/push-off commands detach. `want_corner`, `cornered_stance`
(`:4409`, `:4417`), and `Creature::corner` (`:2473`) rotate around outside corners.
`canClimb` specifically concerns ladder tiles; wall adhesion comes from touching
and Sticky stance logic. Dead Ninjas stop adhering to walls.

`bitmaps/ninja/ninja.bitmaps` contains active sprite/mask includes (lines 1–99),
size at `:102`, creature context at `:117`, fighter context at `:250`, and user
context at `:333`. There are directional/crawling/climbing frames, attack frames,
and corpse art. Backup/test bitmap files are preserved but are not the active
resource tables. Maximum size is 25×27; health 100; mass 120; crawl/center/air/
ladder speed limits 3/7/14/5; jump 12; acceleration 2. Fighter settings include
slide 3, horizontal/vertical jump 9/12, stuck/free damage 25/50. Physics also uses
`GRAVITY=2`, `PUSH_OFF=3`, `FIGHTER_SLIDE_TIME=4` (`physical.C:52`).

Ninja can fight unarmed and use items/weapons. The special throwing-star spread
is genuinely Ninja-specific: `Stars::fire` (`actual.C:1922`) sets delta 2 for
Ninja, 1 otherwise, yielding five versus three directions when firing a spread.
These are collected weapons, not copied default equipment.

Execution path for a human:

```text
main.C XNextEvent -> Game::process_event -> Ui::process_event
 -> Ui::viewport_key_press -> Ui::dispatch -> Human::set_command
 -> Locator::clock -> Physical::intelligence -> Human::clock
 -> Ninja::act -> Sticky::_act / Fighter::_act
 -> Creature::act -> Moving::act -> Moving::update_next -> World::open_offset
 -> Ninja::update -> Creature::update -> Moving::update
```

For AI the beginning is `Machine::clock -> move_pos/move_target -> move_dir`
(`intel.C:864–1114`) or `attack_target` (`:739`); it emits the same commands and
checks `is_sticky()` to handle walls. There is no separate Ninja brain.
Human spawning is `Game::human_physical` (`game.C:1116`, Ninja branch `:1144`);
`-human_class ninja` is parsed at `:1802`. AI spawning also uses `new Ninja`
(`game.C:1247`).

## Doppelganger

The source type is **`Doppel`**, not `Doppelganger`: `actual.h:208`, construction
`actual.C:486`, use `:492`, factory `:523`. Its actual chain is
`Doppel -> AutoUse -> Item -> Falling -> Moving -> Physical`. The comment
claiming it is not AutoUse is stale; the declaration and bitmap context agree.
Class ID `A_Doppel` is in `actual.h:52`. The active resource/context is
`bitmaps/doppel/doppel.bitmaps:14`: humansOnly true, persistent when held,
11×12 animated purple/cyan art, health/mass 10, name `doppelganger`.

Spawn registration is explicit, not reflection: `GameObjects::level_reset`
sets the density-derived maximum (`game.C:397`), or one with
`-one_item doppelganger` (`:437`). `GameObjects::refill` invokes
`REFILL_HELPER(Doppel,DOPPELS)` (`:529`); the macro at `:473` chooses an empty
rectangle, constructs the item, adds it to Locator, and stores its ID.
The ordinary maximum density is `DOPPELS_PERCENT .00002` (`game.C:114`);
level selection/refill policy means this is not a guarantee on every level.

For Ninja, collision does **not** activate it immediately. `User::_collide`
(`physical.C:3334`) invokes `Item::taken` (`:1627`), hides it in inventory, and
retains its ID. Selection plus `IT_ITEM_USE` reaches `User::_act` (`:3219`).
`AutoUse::collide` (`:1741`) is a separate path: non-User creatures with an Intel
can use on contact, subject to humansOnly. An AI-controlled ordinary non-User
cannot auto-trigger this humans-only item; a human-controlled non-User can.

```text
Locator::collision_checks
 -> Ninja::collide -> User::_collide -> Item::taken (inventory ID)
 -> human selects item and sends IT_ITEM_USE
 -> Human::clock -> Ninja::act -> User::_act -> Doppel::use
 -> Doppel::create_physical(area, classId) -> new Ninja/Hero/... at player center
 -> new Neutral(..., "Slave", options, player's Intel)
 -> Locator::register_neutral
 -> Locator::add(body) -> body->set_intel(neutral)
 -> body->set_dont_collide(player)
 -> item->kill_self(); Item::use(player)
 -> normal Locator clock phases update body and remove consumed item
```

Supported exact types are Ninja, Hero, ChopperBoy, Walker, Alien, and RedHugger.
Unsupported types randomly become Ninja/Hero/ChopperBoy/Walker (`actual.C:556`).
GreenHugger and FireDemon therefore do not duplicate their precise class.
The centered placement uses each type's maximum bounding size.

| Property | Actual behavior |
|---|---|
| Body type | Fresh supported-class constructor; fallback above |
| Health | Constructor default/full health, not player's current health |
| Position | Centered on original actor's current area |
| Weapons/ammo | Fresh defaults; Ninja starts empty |
| Inventory | Not copied |
| Velocity/stance/corpse state | Fresh constructor state |
| AI state | Fresh Machine strategy/timers, not copied |
| Allegiance | Master `IntelId`, not a copied team structure |
| Control | `Neutral : Machine`; same Machine AI engine as Enemy |
| Options | psychotic=true, classFriends=false, ignoreItems=true, ignoreLemmings=true |
| Lifetime | No clone timeout; ordinary health/death, or game/level reset |

`Machine` stores the master ID (`intel.C:430`), excludes the master and sibling
slaves from targets (`:1209`), returns toward a distant master (`:597`, max distance
600), and credits kills to the master (`:464`, `:481`). `Neutral::is_enemy`
(`:1281`) returns false, so a slave is not an enemy counted for level completion.
`ignoreItems` prevents seeking items; it does **not** disable collision pickup.
Ninja copies can still pick up something they happen to touch. The master
relationship is target-selection/score behavior, not blanket friendly-fire
immunity. `dontCollide` suppresses body collision with the creator; projectiles
retain their normal rules. Clones receive the human master's outline color via
master-ID lookup (`physical.C:989`, `:1098`).

Locator separately owns the clone body and registered Neutral. `Physical` holds
a non-owning controller pointer; AI holds a master handle; `dontCollide` is a raw
non-owning body pointer. `Creature::die` calls the inherited lifecycle, eventually
marking Intel dead and detaching it; corpses expire after 140 turns or sufficient
damage (`physical.C:68`, `:2338`). Locator deletes body and spatial entries; dead
Neutral slots are reclaimed on later registration (`locator.C:638`) or reset
(`:395`). Master death does not automatically kill the clone; failed lookups are
handled by ordinary AI. Raw exclusion pointers and finite controller arrays
remain maintenance concerns.

## Old C++ idioms and preservation risks

* Virtual inheritance and manual `_act/_die/_collide` composition implement
  behavior reuse without an ECS. Call order is significant.
* Per-type static nested Context structures hold immutable gameplay/graphics
  data; Xdata caches mutable per-display resources. Resource files contain C++.
* Boolean is `char`; many runtime `is_*` methods and numeric ClassIds replace
  RTTI/dynamic_cast. C-style casts rely on predicates to establish type safety.
* Fixed arrays, custom linked grids, raw allocation, and explicit contracts
  (`REQUIRES`, `MODIFIES`, assertions) replace STL containers and RAII.
* GNU `#pragma interface/implementation` controls old template/vtable emission.
  The modern build disables it with the existing NO_PRAGMAS switch.
* Stream classes predate standard namespaces. `ostrstream::str()` freezes a
  heap buffer; callers or the message queue own it. Strict ASan found scalar
  deletes for these arrays; the compatibility copy uses `delete []`.
* Several stale comments survive, including Doppel's base-class comment and
  `Machine::is_slave()` returning `!masterSet` despite its name. The latter has
  no callers in this game and was left unchanged.

The biggest rewrite risk is behavioral drift, not drawing triangles: the
one-collision-per-tick rule, phased state commits, directional sprite geometry,
AI timers, and deletion/insert ordering all affect play. The original Xlib build
and headless integration harness are useful reference points for any port.

## Optional SDL3 / Rust direction

The user subsequently authorized a **separate C++ + SDL3 port**. It is optional
modernization, not part of the compatibility patch or recovered source. Its
status and limitations belong in `ports/sdl3/README.md`.

Rust officially lists `aarch64-apple-darwin` as Tier 1 with host tools
([platform support](https://doc.rust-lang.org/rustc/platform-support.html)); SDL3
supports macOS ARM64 and universal builds
([macOS documentation](https://wiki.libsdl.org/SDL3/README-macos)). Those platform
guarantees do not establish game fidelity. A Rust arena with generational body
and controller handles could replace many raw ownership relations. It would
still need to reproduce the original ordered tick phases and capability mixins.
Establishing the original first, then separating the platform layer, reduces the
number of changes being debugged at once. A Rust rewrite is a further project,
not required to compile the recovered game on Apple Silicon.

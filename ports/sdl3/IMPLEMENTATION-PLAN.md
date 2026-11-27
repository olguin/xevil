# XEvil 1.5 SDL3 implementation plan

Restore the original menus, six game styles, scenarios, lives, and multiplayer by
compiling the recovered `Game` and `Ui` orchestration against the SDL3 platform
adapter. Keep `original/source/` untouched and retain `modern/` as the Xlib
reference. The existing experimental arena remains a separate executable.

## Architecture and scope

`Game` already implements the requested gameplay in `original/source/game.C`.
`Ui` already implements the original panels, callbacks, settings masks, control
learning, and per-player viewports in `ui.C`. Extend the small local drawing
adapter with only the window, text, color, event, and keyboard operations these
modules use. These are SDL objects and surfaces; no X server or X protocol is
introduced. This preserves more behavior than reproducing the menu and scenario
state machines independently.

Build `game.C` and `ui.C` from the compatibility source. If a test/host inspection
bridge or graceful shutdown hook is needed, generate the narrowly changed
`game.C/h` inside the SDL build directory, record the exact transformation in
CMake, and leave the reference sources unchanged. Gameplay decisions stay in
original code. SDL rendering, input dispatch, and networking stay in the port.

The main dependencies are:

| Component | Responsibility |
|---|---|
| Original Game and GameObjects | Styles, scenarios, spawning, refill, progression, victory, demos |
| Original Intel and Locator | Lives, incarnation, body/controller IDs, scoring and lifecycle |
| Original Ui and panels | Menus, settings, controls, HUD, per-player camera and callbacks |
| SDL platform adapter | Surface composition, native windows, fonts, event queues and keyboard mappings |
| SDL runtime | Tick scheduling, application startup and shutdown, CLI integration |
| Remote display transport | Authoritative host, rendered windows and client input |

Original multiplayer is one authoritative simulation driving multiple local or
remote X displays. Local SDL windows preserve the first part. Remote SDL clients
will replace remote displays using compressed rendered frames and input events;
clients will not simulate entities. This avoids introducing rollback, lockstep,
or a new entity serialization scheme. Remote multiplayer is part of this plan,
not implied complete when local multiplayer works.

Target macOS ARM64 and Linux. Windows networking and Internet matchmaking are
outside this implementation. Remote transport targets trusted LAN/direct
connections, with version checks, pairing tokens, bounded messages, and clear
disconnect handling. SDL3 and zlib are the platform dependencies.

## Phase 1 Restore the original UI platform contract

Implement the additional operations called by `Ui`: top-level/child windows,
map/unmap/destroy, event selection and dispatch, text, GC stippling, keyboard
symbols, window titles, and control dialogs. Composite child surfaces into SDL
windows and translate pointer coordinates after window scaling. Preserve the
original 9 by 15 font metrics and bundle an appropriate bitmap font with its
provenance/license. Keep sprite masks and original resource colors.

Compile the original `Ui` with the extended adapter. Support mouse and keyboard
focus for editable fields, key release, repeat, and focus-loss cleanup. Keep the
adapter bounded to the APIs used by XEvil; fail explicitly for unsupported
operations rather than silently reporting success.

Acceptance: original panels render; New Game and all style toggles respond;
Humans, Machines, Regenerate machines, and Speed fields work; Show controls and
Set controls open, accept bindings, and close; keyboard focus never leaves a
movement/weapon key stuck. Native resize/hit-testing and text require manual QA.

## Phase 2 Restore Game orchestration and settings

Replace the arena-only Session in the main executable with the original `Game`.
Retain the arena target for regression tests. Use Game's configured quantum
(default 40 ms), keep tick-count timers and the original simulation/update order,
and separate rendering/input polling from gameplay mutation.

Preserve current versus next-reset settings (`style/styleNext`, human/machine
counts, refill). Menu values can change immediately while game settings take
effect according to original reset rules. Port command-line gameplay options;
replace X display names with SDL logical displays and legacy key resources with
adapter defaults/control learning. Do not invent persistent settings as part of
this change; the original control changes were in-session.

Restore all styles: Scenarios, Levels, Kill Kill Kill, Duel, Extended Duel, and
Training; plus title/demo, pause/resume, end-game messages, and restart debounce.
Keep original mode-specific sensitivity of menu controls. Route Quit through a
normal runtime shutdown instead of bypassing transport/resource cleanup.

Acceptance: each style starts through the original callback path; pending
settings apply on New Game; pause freezes gameplay timers; title/demo/game-over
transitions work; speed changes the tick duration without rewriting timer counts;
no test loadout appears in normal games. The application links no libX11.

## Phase 3 Restore lives and controller tracking

Use `Intel::reincarnate_me`, `Locator::reincarnate_clock`, `Incarnator`, and
`Game::reincarnations_check` directly. A viewport follows its persistent Human
controller, not the ID of a corpse. Body replacement, soul swapping, and death
must resolve the controller's current body on each update.

Preserve three total lives in normal styles, ten in Scenarios, and infinite lives
in Extended Duel. Intel construction consumes the initial life; the HUD displays
extra lives. Respawning uses the original 70-turn timer and preserves controller
scores. Do not silently fix historical class-selection quirks while porting.

Acceptance: kill a player repeatedly and verify extra lives, respawn timing, new
body IDs, retained scores, exhausted-life behavior, and game-over conditions;
Extended Duel survives repeated deaths. Pausing does not advance reincarnation.
Ninja/Doppel ownership and score attribution remain correct across deaths.

## Phase 4 Restore scenarios and transition policies

Reuse `choose_scenario`, `new_level`, `new_level_check`, `refill_check`, the
scenario-specific refill methods, and `off_clock_kill` from `game.C`.

| Scenario | Completion and regression checks |
|---|---|
| Exterminate | Kill counted enemies; preserve delay and increasing enemy population |
| Bonus | Twelve frogs, original timed limit, completion when all are dead, no normal item refill |
| Hive | Exit touch, eggs, alien refill and original map dimensions |
| Flag | Fifteen collectible flags, counter updates, removal and completion ordering |
| Lemmings | Home/trapdoor creation, controller-based counts, save fifteen, failure/retry of the same level |
| Fire Demon | Original boss creation and completion when enemies are cleared |

Verify Levels and timed arena-style transitions as well. Scenario transitions
preserve/relocate human-controlled bodies and human-owned slaves as the original
code does, and preserve only the inventory the original rules retain. Do not
replace the transition path with a complete Locator reset.

Acceptance: each scenario is directly selectable for tests and completes through
its real predicate. Test timeout, failure and retry paths, delayed transitions,
item/enemy refill, human inventory, and a living Doppel across a scenario change.
Historical quirks are documented separately from compatibility fixes.

## Phase 5 Restore local multiplayer

Keep a single Game/World/Locator and independent Ui viewports. Support the
original two keyboard sets on a shared logical display; support separate SDL
logical displays/windows for independent input streams. Preserve the original
six-human limit rather than treating ten viewport slots as ten players.

Translate SDL window IDs to logical displays and child event targets. Register
input to the intended player/display and retain per-display control learning.
Track each player's Human across incarnation; cameras and HUDs follow independently.
Initialize all logical displays before lazy sprite caches are populated.

Acceptance: two local humans play and fight, learn distinct controls, and see
independent HUD/cameras; Duel ends with the correct winner; Extended Duel keeps
scores and respawns. Exercise six player/controller slots with synthetic isolated
input streams. Verify window focus changes, closing auxiliary dialogs, resets,
and multiple player deaths without invalid pointers.

## Phase 6 Replace remote X displays with SDL clients

Add host/client modes. The host reserves remote Human/display slots at startup;
each paired client receives only its assigned display's windows and submits
keyboard/pointer events for those windows. Host Game owns all simulation state,
menus, scoring, life counters, and scenario transitions.

Use a versioned, length-prefixed protocol over a reliable TCP stream with
explicit integer encoding. Compress window pixel buffers with zlib. Bound frame
sizes, input messages, and output queues; handle partial reads/writes and drop
obsolete queued frames under backpressure. Never deserialize pointers or C++
struct memory. Preserve window title/map/unmap changes and route all incoming
inputs through the simulation thread's event queues.

Pair using a token; reject incompatible versions, invalid window/display IDs,
malformed lengths, and excess clients. A disconnect releases held input and
notifies the host without manufacturing a gameplay death. Reconnect to the
reserved controller slot; use a connection generation so old queued input cannot
reach a later connection. Keep network polling independent of the game quantum.

Acceptance: a host and two client processes complete a Duel and survive repeated
respawns/scenario changes. Check input isolation, wrong token/version, malformed
packets, disconnect/reconnect, slow clients, and clean shutdown. Run automated
loopback tests, then manual LAN tests on macOS/Linux. Measure bandwidth/latency;
raw 640 by 256 ARGB at 25 ticks per second is about 16.4 MB/s per viewport before
compression, so queue bounds and compression are required.

## Phase 7 Verify and package the completed port

Add focused integration tests for menu callbacks, each style/scenario, life
boundaries, transition preservation, multiplayer routing, and transport errors.
Use deterministic seeds and direct test setup to reach predicates quickly; retain
normal gameplay update order. Keep tests in separate processes when static
resource caches make multiple independent Game instances unsafe.

Run the existing bitmap/Ninja/Doppel tests, full-game tests, and ASan/UBSan with
allocation mismatch detection. Compare gameplay traces against the Xlib reference
where practical; verify selected screenshots and original text/menu layout.
Recheck original archive/source integrity and the absence of X11 linkage.

Provide reproducible CMake build/run commands, a macOS launcher/package with its
SDL dependency, Linux instructions, local-player controls, host/client examples,
known differences, and manual QA results. Automated software-rendering tests do
not establish native-window or physical-keyboard success. Remote acceptance also
requires a real LAN session; report environmental blockers explicitly.

## Delivery order

Each phase should be a reviewable change with its acceptance evidence. Implement
Phases 1 and 2 first, then lives, scenarios, local multiplayer, remote clients,
and the final validation/package pass. Tests grow with each phase rather than
being postponed to the end. No Rust migration, renderer redesign, new gameplay,
or later-version XEvil behavior is included.

Primary source anchors: `game.C:672` (clock), `:746` (settings), `:836`
(reincarnation), `:855` (game over), `:882` (completion), `:1060` (refill),
`:1365` (new level), `:1638` (reset), `:2035` (humans); `ui.C:1514` (menus),
`:1842` (status); `intel.C:139` and `:282` (lives); `locator.C:973` (respawn).

# XEvil 1.5 SDL3 implementation status

Updated 2026-10-18. The implementation plan has been carried through code and
available automated validation. Native interactive and real-network acceptance
remain pending because the execution sandbox denies display/socket access.

| Plan phase | Implemented | Evidence and remaining acceptance |
|---|---|---|
| Original UI | Original Ui/panels, window composition, font, hit testing, fields, controls/dialogs, keyboard routing and focus cleanup | Menu/control-learning fixtures pass; captured frame inspected. Physical keyboard, native scaling and visible windows still need manual QA. |
| Game orchestration | Original Game/GameObjects, all six styles, pending settings, pause, speed, title/demo/game-over, normal Quit | Mode, demo, refill, callback and shutdown tests pass. |
| Lives | Original finite/infinite life counters, controller tracking, 70-turn reincarnation and exhaustion | Timing/pause/body-ID/score tests pass; repeated Extended Duel deaths pass. |
| Scenarios | All six original scenarios, original transitions and refill policies | Completion, Bonus timeout, Lemmings success/failure retry, human/Doppel/inventory retention fixtures pass. |
| Local multiplayer | Original two keyboard sets; separate logical displays; six Human slots; independent views and input | Two/six-player routing and Duel victory tests pass. Simultaneous physical input still needs manual playtesting. |
| Remote multiplayer | Authoritative host, SDL clients, TCP framing, token/version checks, zlib RGBA frames, per-display input, queue bounds, slow-client frame replacement, reconnect and cleanup | Codec/authentication/malformed-packet/ownership/focus tests pass without sockets. Host bind attempt fails with Operation not permitted. Real loopback and LAN play remain unverified. |
| Delivery | CMake, 21 normal and sanitizer tests, native app bundle with SDL, Linux build instructions, reproduction scripts and documentation | Packaged mode tests pass. Native Linux build, visible macOS launch, and real LAN session still require accessible environments. |

## Preservation

`original/source/` and both archives are unchanged; `scripts/verify-original.py`
confirms all 886 source files. `modern/` remains the reference compatibility tree.
Only generated Game files acquire the explicit port inspection friend and the
SDL Quit hook. A separate `xevil-sdl3-arena` target preserves the first experiment.

The full port reuses original gameplay rather than reimplementing scenario rules.
X resource lookup is replaced by default SDL mappings and in-session learning.
The pointer remains visible; ellipse edge pixels have not been compared exactly
against Xlib. Controller behavior, timers and tick ordering are retained. Native
SDL scheduling uses elapsed time rather than the old process-CPU-time sleep.

## Evidence

* `notes/logs/full-tests.log`: twenty-one passing functional tests.
* `notes/logs/full-sanitizer-tests.log`: twenty-one passing ASan/UBSan tests with
  `alloc_dealloc_mismatch=1`.
* `notes/logs/packaged-modes.log`: original modes run from the self-contained app.
* `notes/full-game.png`: original UI and game capture.
* `notes/logs/network-loopback.log`: attempted host/client run; socket setup denied.
* `notes/logs/sdl3-native-video-attempt.log`: native display-service restriction
  observed during the initial port. `full-native-video-attempt.log` records the
  same restriction for the full packaged game.

The network test parses real protocol messages and dispatches inputs to isolated
logical displays, but it is not evidence that the OS socket path works. Run
`python3 ports/sdl3/tests/loopback.py` outside the sandbox, then test a real LAN
session with respawns, Duel completion, scenario changes, and disconnect/reconnect.

No full leak audit, network security audit, native Linux execution, or native
macOS physical-input verification is claimed. Internet transport encryption,
matchmaking, gamepads, and Windows transport were outside the implementation plan.

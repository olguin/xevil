# XEvil 1.5 with SDL3

The SDL executable now runs the original XEvil 1.5 `Game` and `Ui`: menus,
Scenarios, Levels, Kill Kill Kill, Duel, Extended Duel, Training, lives,
reincarnation, demos, item refill, and per-player viewports. The recovered source
and Xlib compatibility build remain unchanged.

[Implementation plan](IMPLEMENTATION-PLAN.md) ·
[Implementation and verification status](IMPLEMENTATION-STATUS.md) ·
[Remote protocol](PROTOCOL.md)

## Run on this Mac

```sh
./ports/sdl3/build/xevil-sdl3
```

Or open the self-contained app bundle:

```sh
open ports/sdl3/dist/XEvil.app
```

Click **New Game** to start. Select a game style in the original menu; pending
style/player/machine settings take effect on the next New Game. **Set controls**
teaches your keyboard; **Show controls** lists the active bindings. No XQuartz,
external font server, or runtime bitmap directory is required.

A Ninja training game:

```sh
./ports/sdl3/build/xevil-sdl3 -human_class ninja -training -one_item doppelganger
```

Ninja collects Doppel into inventory; activate it with the item-use binding.
The default right-hand preset maps movement to arrows plus Home/Page Up/End/Page
Down for diagonals, Space to the weapon modifier, Tab/Backspace to weapon
change/drop, and F/G/H to item use/change/drop. Hold the weapon modifier and press
a direction to attack; releasing it repeats the last attack direction. Numeric
keypad bindings are represented by these modern navigation keys. **0** pauses;
another key or click resumes. Historical presets whose physical keys do not
exist on a current keyboard can be replaced through Set controls.

The original left-hand set uses I/O/P, K/L/semicolon, and M/period/slash for its
nine movement directions, A/S/D for weapon modifier/change/drop, and Z/X/C for
item use/change/drop. Hardware keyboard rollover can limit simultaneous keys.

The former experimental shell remains available separately:

```sh
./ports/sdl3/build/xevil-sdl3-arena --training --doppel-test
```

Its WASD/Space/E controls and test loadout are specific to that arena executable.
The main executable uses the recovered game's controls and spawn rules.

## Local multiplayer

Two players share the original right and left keyboard sets, with separate game
windows and camera/status views:

```sh
./ports/sdl3/build/xevil-sdl3 --local-players 2 -duel
./ports/sdl3/build/xevil-sdl3 --local-players 2 -extended
```

The core supports six humans. With more than two local players, the adapter uses
separate logical displays/windows and right-side controls on each. A normal
single keyboard has only one focused window; remote clients provide independent
simultaneous input for additional machines. Synthetic tests exercise all six
controller slots and verify input isolation. Player views follow the persistent
Human controller across body replacement and reincarnation.

## Remote multiplayer

The host owns the single simulation. Remote clients display compressed rendered
windows and return keyboard/mouse events. This replaces the original game's
remote X displays; it is not a second simulation or lockstep game protocol.

Host with one local player and two reserved remote players:

```sh
./ports/sdl3/build/xevil-sdl3 \
  --local-players 1 --remote-players 2 \
  --listen 0.0.0.0:19876 --token my-pairing-token -duel
```

Each remote machine connects using the host's LAN address:

```sh
./ports/sdl3/build/xevil-sdl3 --connect 192.168.1.20:19876 --token my-pairing-token --remote-slot 0
```

Use `127.0.0.1` for a same-machine test. An omitted host token is generated and
printed. Slots are reserved before resource initialization; change the remote
slot count by restarting the host. The host's New Game menu controls the round.
Remote clients receive their assigned display's controls/dialogs and game view.
Closing a remote game window disconnects that client; closing an auxiliary dialog
closes only the dialog. Use `--remote-slot 0`, `--remote-slot 1`, and so on to reconnect to the same
reserved controller; omit it to use any available slot. The client receives the
current windows/state. Disconnection releases input; the player's
body remains subject to ordinary gameplay rules.

The transport uses IPv4/hostnames, TCP, version/token checks, explicit integer
encoding, canonical RGBA pixels, zlib compression, bounded packets and queues,
and replacement of obsolete unsent frames. Frames are capped at 2,097,152 pixels
and packets at 9 MiB. Slow clients do not block the simulation thread. It targets
trusted LAN/direct connections; transport encryption, Internet matchmaking, and
NAT traversal are not implemented.

**Real TCP/LAN operation is unverified in this environment.** Socket setup fails
with `Operation not permitted` inside the sandbox. Tests cover the actual packet
parser, authentication/version rejection, lossless frame conversion, malformed
messages, queue replacement, display ownership checks, and disconnect input
cleanup without sockets. Run the included loopback script and a real LAN session
before relying on remote play:

```sh
python3 ports/sdl3/tests/loopback.py
```

## Build

Requirements: a C++98/C++17 compiler, CMake 3.20+, SDL3 3.2+, and zlib development
files. Tested here with Apple Clang 21, SDL 3.4.18, and the macOS zlib SDK library.
Networking currently targets POSIX macOS/Linux; Windows is outside this port's
implemented transport scope.

With dependencies installed:

```sh
cmake -S ports/sdl3 -B ports/sdl3/build -DCMAKE_BUILD_TYPE=Debug
cmake --build ports/sdl3/build -j4
ctest --test-dir ports/sdl3/build --output-on-failure
```

macOS dependency example: `brew install cmake sdl3 zlib`. Linux distributions
with SDL3 packages need their SDL3 and zlib development packages plus a C++
compiler/CMake. On distributions without SDL3, build its pinned source below.
Native Linux builds of the full SDL frontend remain unverified here.

For isolated dependencies from the workspace root:

```sh
mkdir -p .deps
curl -L --fail https://github.com/libsdl-org/SDL/releases/download/release-3.4.18/SDL3-3.4.18.tar.gz -o .deps/SDL3.tar.gz
tar -xzf .deps/SDL3.tar.gz -C .deps
cmake -S .deps/SDL3-3.4.18 -B .deps/sdl-build \
  -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PWD/.deps/sdl-install"
cmake --build .deps/sdl-build -j6
cmake --install .deps/sdl-build
cmake -S ports/sdl3 -B ports/sdl3/build -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_PREFIX_PATH="$PWD/.deps/sdl-install"
cmake --build ports/sdl3/build -j4
```

On macOS, add `-DCMAKE_OSX_DEPLOYMENT_TARGET=11.0` to both configure commands for
an Apple Silicon deployment floor of 11.0. The current app is ARM64; Intel and
universal packaging are not tested. Local CMake is available at
`.deps/cmake-4.1.2-macos-universal/CMake.app/Contents/bin/cmake` when no system
CMake exists; sibling `ctest` runs tests.

The original code relies on assertions, including some calls with side effects.
CMake explicitly keeps assertions enabled for the recovered core and Game/Ui
even in Release builds. Modernize those assertions only as a separately tested
change, not by compiling them out.

## Code organization and preservation

* `main.cpp`: full application startup, original CLI integration, SDL scheduling,
  local/remote logical-display setup, and shutdown.
* `native.cpp`, `keyboard.cpp`: SDL windows, child composition, bitmap text,
  event queues, panel hit testing, focus, and keyboard-symbol translation.
* `drawing.cpp`: original bitmap/mask operations implemented on SDL surfaces.
* `network.cpp`: bounded remote-display protocol, host, and client.
* `arena.cpp`: retained initial experimental shell.
* `game_access.h`, `game_tests.cpp`: explicit inspection/integration fixture bridge.
* `include/X11/`: the bounded vocabulary needed by XEvil, implemented locally.
  These are not X11 headers or an X protocol implementation.

The build compiles the original compatibility modules from `modern/`, including
`ui.C`. It generates `game.C/h` in the build directory with exactly two changes:
a friend declaration for `SdlGameAccess`, and routing the UI Quit action back to
SDL shutdown. Gameplay rules remain in original Game code. All original game
styles, scenarios, counters, level dimensions, spawning/refill, inventory,
Doppel AI, and life rules are reused.

The 9 by 15 bitmap font comes from X.Org `font-misc-misc-1.1.3/9x15.bdf`; its
license is in `assets/FONT-LICENSE.txt`. Regenerate with
`python3 ports/sdl3/tools/generate_font.py PATH/TO/9x15.bdf`. `colors.inc` preserves
the X.Org named colors used by original resources. SDL's license is included
for packaging. Original game notices remain GPL v1 or later.

## Tests and packaging

Twenty-one tests cover the drawing adapter, retained arena, original menus and
control learning, pending settings, all six styles, demos, graceful Quit, timed
item refill, finite/infinite lives and respawn timing, pause, scenario completion,
Bonus timeout, Lemmings success/failure retry, human/Doppel/inventory preservation,
two/six-player input isolation and Duel victory, and the remote protocol.
Fixtures drive real callbacks and predicates; they are not complete play sessions.

```sh
cmake -S ports/sdl3 -B ports/sdl3/build-sanitized \
  -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH="$PWD/.deps/sdl-install" \
  -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
cmake --build ports/sdl3/build-sanitized -j4
ASAN_OPTIONS=alloc_dealloc_mismatch=1 \
  ctest --test-dir ports/sdl3/build-sanitized --output-on-failure
```

The twenty-one normal and sanitizer tests passed. Logs are
`notes/logs/full-tests.log` and `full-sanitizer-tests.log`. A captured original UI
frame is in `notes/full-game.png`. Visible Cocoa windows and physical keyboard
input remain unverified because this sandbox cannot access display services.
Ellipse edge rasterization has not been compared pixel-for-pixel with Xlib.
X resource files are replaced by in-session SDL control learning; they are not
read automatically. Settings are not persisted across launches.

Build a self-contained macOS bundle after compiling:

```sh
ports/sdl3/scripts/package-macos.sh
open ports/sdl3/dist/XEvil.app
```

The script accepts build directory, SDL dylib, and output directory arguments.
It bundles SDL, fixes its load path, includes license notices, and signs locally
with an ad hoc signature. It does not notarize a distribution. The packaged
executable passed automated mode checks with the bundled library. The original
Xlib binary remains available as `modern/xevil`.

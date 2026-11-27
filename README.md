# XEvil 1.5 archaeology workspace

The original June 1996 source has been recovered and preserved. The separate
compatibility copy builds on Apple Silicon and cross-builds to Linux x86-64.
The C++ / SDL3 port now includes the original menus, modes, scenarios, lives,
and local multiplayer, plus a remote-display host/client implementation.

* [Build instructions and validation limits](BUILD-MODERN.md)
* [Architecture, Ninja, and Doppelganger traces](XEvil-1.5-ARCHITECTURE.md)
* [Concise 14-point recovery report](notes/REPORT.md)
* [Optional SDL3 port: run/build/status](ports/sdl3/README.md)
* [Archive provenance](notes/PROVENANCE.json)
* [Complete compatibility patch](notes/compatibility.patch)

Try the SDL3 port from a normal macOS Terminal (no XQuartz required):

```sh
./ports/sdl3/build/xevil-sdl3 -human_class ninja -training -one_item doppelganger
```

Click New Game; use Set controls or Show controls for the original keyboard
bindings. The original modes and lives are now available. Remote TCP play and
physical/native input remain unverified in the sandbox.
The original Xlib game needs XQuartz and is available as `modern/xevil`.
Twenty-one normal and sanitizer tests passed. The app bundle is available at
`ports/sdl3/dist/XEvil.app`; real network/native-window acceptance is still pending.

`original/source/` is never a build directory. Verify preservation with:

```sh
python3 scripts/verify-original.py
```

`.deps/` and generated binaries are local build artifacts, excluded by
`.gitignore`. Original game/source license notices are GPL v1 or later.

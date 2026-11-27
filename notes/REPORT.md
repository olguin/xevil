# XEvil 1.5 recovery and build report

1. **Exact recovery:** Steve Hardt's XEvil **1.5**, early June 1996. No later
   release or rewrite substituted. README June 1, source mtimes June 3, LSM
   entered June 17. Both historical archives and all original bytes preserved.
2. **Provenance/checksum:** ibiblio/SunSITE `xevil-1.5.src.tgz`, SHA-256
   `1d217acd9ce33c458208172b06a2231afb5e5d7e5e9d4c9c65ac5ab608176b12`.
   GWDG's X.org `xevil1.5.tar.Z`, SHA-256
   `c834c3ea22f279c3b61990aa38dcab58bfa2d02de985695093466366fd1ce708`.
   Decompressed tar streams are byte-identical; all 886 extracted regular files
   match. URLs and sizes are in `PROVENANCE.json`.
3. **Original environment:** g++/SGI CC/cfront, Unix/X11 workstations and i386
   Linux; handcrafted architecture Makefile; Xlib and libm. No Xpm dependency.
4. **Architecture:** single process/tick loop; Game orchestration; World tile
   geometry; Locator registry/spatial grid; body/controller split; phased
   collision, intelligence, action, death, update, insertion/deletion; custom Xlib
   UI and compiled bitmap resources. Multiplayer opens multiple X displays.
5. **Ninja:** `original/source/actual.h:1027`, implementation `actual.C:2312`;
   Sticky movement `physical.C:4125`; active resource/context
   `bitmaps/ninja/ninja.bitmaps:117`. Virtual Creature + Sticky/Fighter/User.
6. **Doppelganger:** source class `Doppel`, `actual.h:208`; activation
   `actual.C:492`; body factory `:523`; registration/spawn `game.C:529`;
   AI `intel.C:505`, `:1186`; context `bitmaps/doppel/doppel.bitmaps:14`.
7. **Interesting findings:** clone is a fresh supported-class body with default
   health and inventory, controlled by Neutral/Machine named Slave, with a master
   IntelId and no lifetime timeout. It excludes its creator from body collision.
   Ninja gets five-direction star spreads versus the usual three. Resource files
   contain C++ contexts/methods as well as bitmaps.
8. **Modern compilation problems:** obsolete stream headers and global names,
   implicit-int main, historical pragma/math linkage conventions, old build
   paths, missing X11 SDK/font/server, deprecated string/strstream idioms.
   Strict ASan reproduced scalar delete of new[] stream buffers.
9. **Changes:** minimal compatibility header/name/main fixes; existing feature
   switches; matching delete[] corrections; separate build wrapper and headless
   integration checks. `compatibility.patch` applies cleanly and reproduces
   `modern/`. No gameplay redesign or asset replacement in this patch.
10. **Linux status:** full x86-64 ELF cross-build succeeds with Zig/Clang and
    Debian X11 headers/library. Native GCC/Linux execution is untested: Docker's
    socket is inaccessible. Transitive dynamic libraries require a Linux install.
11. **macOS status:** native Apple Silicon ARM64 compilation/link succeeds with
    Apple Clang 21 and extracted XQuartz 2.8.6 SDK. Standard XQuartz installation
    instructions are in `../BUILD-MODERN.md`. No Rosetta or 32-bit mode needed.
12. **Actual execution:** reference core integration checks and strict ASan/UBSan
    pass, including 250 Ninja/clone turns, inventory activation, master linkage,
    death/corpse expiry, and reset. Full Xlib graphical initialization/rendering/
    keyboard input remain unobserved because local X connection is sandbox-denied.
13. **Remaining issues:** manual native playtesting; X fonts/display setup;
    untested scenarios and multiplayer; deprecated strstream; raw ownership,
    fixed capacities, and stale comments. Sanitizers cover tested paths, not a
    complete memory-safety/leak audit. No required endian/32-bit fix found, but
    runtime portability is not exhaustively proven.
14. **Long-term assessment:** keeping the exact source buildable is manageable
    with preserved archives, a small patch, C++98, and Linux/XQuartz checks.
    Native platform deployment and ownership debt need continued attention.
    A full Rust rewrite is substantially larger and risks changing gameplay.

## Subsequently authorized SDL3 port

The SDL3 port was expanded on October 17 and 18 to compile the original Game and
Ui against SDL-backed windows, events and bitmap text. It includes original
menus, all six styles/scenarios, lives and reincarnation, demos, refill, local
multiplayer, and a compressed remote-display host/client implementation.

Twenty-one functional and ASan/UBSan tests pass. The packaged ARM64 macOS app
bundles SDL3 and targets macOS 11.0. Native-window/physical-keyboard acceptance and
real TCP/LAN sessions remain unverified because the sandbox denies those services.
The network codec, authentication, input isolation and cleanup are tested without
sockets. See `../ports/sdl3/IMPLEMENTATION-STATUS.md` for precise completion limits.

```sh
./ports/sdl3/build/xevil-sdl3 -human_class ninja -training -one_item doppelganger
```

The earlier arena experiment remains `xevil-sdl3-arena --training --doppel-test`.

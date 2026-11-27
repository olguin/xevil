# Building the recovered XEvil 1.5

## What is preserved

This workspace contains Steve Hardt's original June 1996 XEvil 1.5. The archives
and `original/source/` are untouched; build only `modern/` or the separately
requested optional `ports/sdl3/` port. The latter is documented in its own README.
No code from a later XEvil release was copied.

| Archive | Source | SHA-256 |
|---|---|---|
| `xevil-1.5.src.tgz` (244,466 bytes) | [ibiblio/SunSITE September 1996 snapshot](https://www.ibiblio.org/pub/historic-linux/ftp-archives/sunsite.unc.edu/Sep-29-1996/games/x11/video/xevil-1.5.src.tgz) | `1d217acd9ce33c458208172b06a2231afb5e5d7e5e9d4c9c65ac5ab608176b12` |
| `xevil1.5.tar.Z` (453,590 bytes) | [GWDG X.org contrib mirror](https://ftp.gwdg.de/pub/x11/x.org/contrib/games/xevil1.5/xevil1.5.tar.Z) | `c834c3ea22f279c3b61990aa38dcab58bfa2d02de985695093466366fd1ce708` |

Both decompress to byte-identical tar streams, including all 886 regular files.
The [current ibiblio arcade copy](https://www.ibiblio.org/pub/Linux/games/arcade/xevil-1.5.src.tgz)
also matches the compressed SunSITE snapshot bytes. The README is dated June 1,
source mtimes June 3, and [LSM](https://www.ibiblio.org/pub/historic-linux/ftp-archives/sunsite.unc.edu/Sep-29-1996/games/x11/video/xevil-1.5.lsm)
entered June 17, 1996. The source says version 1.5 and copyright 1994–1996 Steve
Hardt, GPL v1 or later. Mirror-copy dates are not release dates.

`notes/PROVENANCE.json` records URLs, sizes, and checksums.
`notes/original-source.sha256` is the per-file preservation manifest.

```sh
python3 scripts/verify-original.py
```

This verifies both archive checksums, all original extracted bytes, and absence
of extra files. It does not modify the preserved tree.

## Required dependencies

The original game needs a C++ compiler with C++98 support, make, libc/libm,
**Xlib**, an X server, and the X server's `9x15` bitmap font. It does **not** need
Xpm, OpenGL, SDL, or runtime image files. The optional `xshow`/Motif utilities
are not built by the modern wrapper.

The original environment was g++ or SGI CC/cfront on Unix workstations, or
386 Linux; its Makefile selects architecture-specific include/library paths,
prototype workarounds, and old GNU interface pragmas. See the historical
`README1.5.compiling` and Makefile, both retained.

## Linux native build

On Debian/Ubuntu:

```sh
sudo apt-get update
sudo apt-get install build-essential libx11-dev xfonts-base
make -C modern -f Makefile.modern -j4
make -C modern -f Makefile.modern test
./modern/build/native/xevil
```

On Fedora, the corresponding build dependencies are `gcc-c++`, `make`,
`libX11-devel`, and a package providing the X core bitmap font `9x15`.
Use an X11 session or working XWayland; `DISPLAY` must point at an accessible
server. Install missing core bitmap fonts if startup says it cannot load `9x15`.

Ninja and a restricted item pool:

```sh
./modern/build/native/xevil -human_class ninja -training -one_item doppelganger
```

Click **New Game**; **Learn Controls** configures the keyboard. A Doppel collected
by Ninja goes into inventory and requires the configured item-use command.
`-training` gives a training arena; use `-kill` for enemy combat. Original flags
also include `-rooms 3x3`, `-keys mac`, `-one_each`, and `-synchronous`.
`-human_class` and `-one_item` are useful original options missing from the short
help text. Use `man ./original/source/xevil.6` for historical documentation.

### Linux evidence in this session

Host: macOS ARM64, not Linux. Docker's local socket denied access. A complete
Linux **x86-64 cross-build** compiled and linked with Zig 0.15.2's Clang/libc++
toolchain against Debian libX11 1.8.12 and xorgproto 2024.1 headers. The result is
`modern/build/linux/xevil`, an ELF64 executable. Native GCC build and Linux
execution are **not verified**. Cross-linking used `--allow-shlib-undefined`
because libX11's transitive libraries are resolved by a real Linux installation;
this does not prove that a standalone deployment has all runtime dependencies.

The exact cross-build can be repeated on an Apple Silicon host after downloading
[Zig 0.15.2](https://ziglang.org/download/0.15.2/zig-aarch64-macos-0.15.2.tar.xz)
and these Debian packages into `.deps/`:

* `https://deb.debian.org/debian/pool/main/libx/libx11/libx11-6_1.8.12-1_amd64.deb`
* `https://deb.debian.org/debian/pool/main/libx/libx11/libx11-dev_1.8.12-1_amd64.deb`
* `https://deb.debian.org/debian/pool/main/x/xorgproto/x11proto-dev_2024.1-1_all.deb`

Extract each package's `data.tar.xz` (using `ar -x` in a temporary directory) into
`.deps/linux`, then run from the workspace root:

```sh
ZIG_GLOBAL_CACHE_DIR="$PWD/.deps/zig-cache" \
ZIG_LOCAL_CACHE_DIR="$PWD/.deps/zig-local-cache" \
.deps/zig-aarch64-macos-0.15.2/zig c++ \
  -target x86_64-linux-gnu -std=gnu++98 \
  -DNO_PRAGMAS -DMATH_H_IS_CC -DUSE_RANDOM \
  -I.deps/linux/usr/include -O1 \
  modern/main.C modern/actual.C modern/intel.C modern/locator.C \
  modern/world.C modern/physical.C modern/ui.C modern/coord.C \
  modern/area.C modern/utils.C modern/game.C \
  .deps/linux/usr/lib/x86_64-linux-gnu/libX11.so.6 \
  -Wl,--allow-shlib-undefined -o modern/build/linux/xevil
```

`notes/logs/19-linux-final-build.log` contains the completed build output.

## macOS, including Apple Silicon

Install Apple's Command Line Tools and XQuartz. XQuartz 2.8.6 is the stable
release checked for this work; it supplies universal ARM64/x86-64 libraries,
headers, server, and fonts. See the [official release instructions](https://www.xquartz.org/releases/XQuartz-2.8.6.html).
Homebrew is optional:

```sh
xcode-select --install
brew install --cask xquartz
```

The downloaded installer is already available in this workspace as
`.deps/XQuartz.pkg`. Install that instead of Homebrew if preferred:

```sh
open .deps/XQuartz.pkg
```

After first installation, log out and back in, then open a fresh Terminal:

```sh
open -a XQuartz
make -C modern -f Makefile.modern -j4
./modern/build/native/xevil -human_class ninja -training -one_item doppelganger
```

The compiler builds for the host architecture; Apple Silicon requires neither
Rosetta nor a 32-bit binary. The already-built native executable is also copied
to `modern/xevil`. It needs `/opt/X11/lib/libX11.6.dylib` from XQuartz.
Do not force an Intel-only Homebrew prefix or `-m32`.

If `DISPLAY` is empty after installation, reopen Terminal after logging in.
An explicit launchd display can be obtained with `launchctl getenv DISPLAY`.
Prefer XQuartz's normal local authentication; do not use unrestricted `xhost +`.
`Could not load font 9x15` means XQuartz's font path/install needs correction.
`Could not open X display` means server/display/authentication must be fixed
before gameplay can be tested. `-help` also opens X first in the original code.

### Workspace-local dependency extraction used here

No system installation was performed by the agent. XQuartz's installer payload
was extracted into `.deps/xquartz` with `pkgutil --expand-full`. To build against
it without `/opt/X11`:

```sh
XEVIL_X11="$PWD/.deps/xquartz/XQuartzComponent.pkg/Payload/opt/X11"
make -C modern -f Makefile.modern -j4 X11_PREFIX="$XEVIL_X11"
make -C modern -f Makefile.modern X11_PREFIX="$XEVIL_X11" \
  RUN_ENV="DYLD_LIBRARY_PATH=$XEVIL_X11/lib" test
DYLD_LIBRARY_PATH="$XEVIL_X11/lib" ./modern/build/native/xevil
```

The environment override is necessary for extracted libraries with absolute
`/opt/X11` install names. Normal XQuartz installation does not need it.
macOS can strip `DYLD_*` variables when invoking system shells, so put the
assignment directly on the executable, or pass it through the test recipe's
`RUN_ENV` as shown.

## Compatibility changes

`notes/compatibility.patch` is the complete patch from original source to the
compatibility build, including the wrapper and integration harness. Apply it to
a fresh extracted **copy**, never `original/source`:

```sh
mkdir -p /tmp/xevil15-rebuild
tar -xzf original/xevil-1.5.src.tgz -C /tmp/xevil15-rebuild
patch -d /tmp/xevil15-rebuild -p1 < notes/compatibility.patch
make -C /tmp/xevil15-rebuild -f Makefile.modern -j4
```

1. Replace `iostream.h`, `strstream.h`, and `iomanip.h` with standard headers.
   Import only the used stream names; include them before legacy min/max macros.
2. Give `main` an explicit `int` return type.
3. Build as GNU C++98; define existing `NO_PRAGMAS`, `MATH_H_IS_CC`, and
   `USE_RANDOM` switches. The math switch prevents wrapping modern C++ math
   overloads/templates in `extern "C"`. Obsolete manually declared random/select
   prototype switches are not enabled. `PROTECTED_IS_PUBLIC` is unnecessary with
   the tested modern Clang.
4. Correct scalar `delete` to `delete []` for arrays owned through
   `(o)strstream::str()` and the Locator/UI message path. Strict AddressSanitizer
   reproduced the original mismatch in `Locator::reset`; all equivalent buffer
   deallocations were audited and corrected. Actor deletes remain scalar.
5. Add `Makefile.modern`, separate build directories/dependency tracking, and a
   headless integration harness. Retain the historical Makefile and all assets.

No movement, damage, AI, spawn policy, timer, or renderer behavior was redesigned
in this patch. The SDL3 port is a separate, explicitly authorized experiment.

## Build/runtime problems and limits

| Category | Findings |
|---|---|
| Compiler language | Removed stream headers/global names; implicit-int main; legacy math linkage/pragmas; many writable-string and deprecated-strstream warnings. No STL migration was needed because it does not use STL containers. |
| Dependencies | Missing X11 headers/libraries on stock macOS; server-provided named colors and 9x15 font; Xpm not required. |
| Operating system | Old architecture targets and X11R6 paths; vendor link flags; select sleep and clock-based pacing; remote display authentication. |
| 64-bit/architecture | ARM64 Mach-O and x86-64 ELF link successfully. No required 32-bit mode, assembly, endian fix, or pointer-to-int truncation fix was identified. This is not an exhaustive proof of 64-bit runtime correctness. |
| Runtime | Reproduced array deallocation mismatch, fixed; raw pointers/fixed capacities/stale comments remain. Clock uses CPU time. Full interactive game has not been observed in this sandbox. |

Evidence:

* `notes/logs/01-original-macos-build.log`: unchanged build fails on missing X11.
* `02-original-with-x11.log`: then fails on `iostream.h`.
* `03-standard-headers.log`: remaining `strstream` namespace / `iomanip.h` errors.
* `04-header-fixes.log`: initial native compilation and link succeeded.
* `13-sanitizer-strict.log`: reproduced new[]/delete mismatch.
* `17-sanitizer-final-run.log`: corrected core passes ASan/UBSan, with mismatch
  detection explicitly enabled.
* `20-final-wrapper-test.log`: final native build plus headless checks.
* `07-macos-runtime-tcp.log`, `08-macos-runtime-explicit.log`, `xvfb*.log`:
  attempted graphical launch and X-server setup. The sandbox denies the local
  client socket connection (`PermissionError: Operation not permitted`).

The harness calls real inventory pickup, Human command dispatch, Doppel::use,
Ninja construction, Neutral/master attachment, 250 movement/AI ticks, clone death,
corpse expiry, and Locator reset. It does **not** simulate an X keyboard event,
verify wall/ceiling rendering, prove enemy combat, or substitute for a complete
interactive play session. The sanitizer result covers only the executed paths;
there has been no full leak or memory-safety audit.

To repeat the sanitizer check on macOS with XQuartz installed:

```sh
make -C modern -f Makefile.modern BUILD_DIR=build/sanitized \
  CXXFLAGS='-O1 -g -std=gnu++98 -fsanitize=address,undefined -fno-omit-frame-pointer' \
  LDFLAGS='-L/opt/X11/lib -fsanitize=address,undefined' build/sanitized/headless
ASAN_OPTIONS=alloc_dealloc_mismatch=1 ./modern/build/sanitized/headless
```

Long-term preservation looks manageable: archive checksums, a small compatibility
patch, a pinned C++98 build, and Linux/XQuartz smoke tests cover much of the
platform risk. `strstream` availability, core bitmap fonts, manual ownership,
and untested scenarios remain liabilities. A separate SDL3 platform port can
remove X-server deployment requirements; a Rust rewrite would be substantially
more work and would require behavioral regression coverage.

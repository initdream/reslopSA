# Building reslopSA

## Dependencies

- Python 3, CMake 3.16 or later and GCC or Clang
- SDL2, OpenGL, pkg-config
- OpenAL and FFmpeg for sound, movies and user tracks
- A GTA San Andreas PC installation

## Bootstrap

```sh
python3 tools/bootstrap.py
```

The tool initializes the pinned submodules, verifies their revisions, and applies the
patch series to the game and librw checkouts. `--check` only reports; the CMake
configure runs it and lists the pending patches.

The submodule working trees are expected to be dirty after bootstrap. Do not commit
inside them; the superproject records the pins. `--arch aarch64` adds the optional
`patches/gtasa-pc-matching/aarch64` series; the default follows the host architecture.

The game's EAX header is used from the pinned checkout at
`vendor/gtasa-pc-matching/deps/eax40/include/eax.h`; reslopSA carries no copy. If the
checkout lacks it, point bootstrap at an existing header:

```sh
python3 tools/bootstrap.py --eax-header /path/to/eax.h
```

The same value can be passed as `-DRESLOPSA_EAX_HEADER=/path/to/eax.h` at configure
time.

## Default build: vendored aap, normal GL context

```sh
python3 tools/bootstrap.py
cmake -S . -B build \
    -DRESLOPSA_LIBRW_PLATFORM=GL3 \
    -DRESLOPSA_LIBRW_GFXLIB=SDL2
cmake --build build -j"$(nproc)"
```

The defaults are `RESLOPSA_LIBRW_FLAVOR=aap` and
`RESLOPSA_LIBRW_FORCE_GLES=OFF`.

## Vendored nosro1 with GLES

```sh
python3 tools/bootstrap.py --flavor nosro1
cmake -S . -B build-gles \
    -DRESLOPSA_LIBRW_FLAVOR=nosro1 \
    -DRESLOPSA_LIBRW_FORCE_GLES=ON \
    -DRESLOPSA_LIBRW_PLATFORM=GL3 \
    -DRESLOPSA_LIBRW_GFXLIB=SDL2
cmake --build build-gles -j"$(nproc)"
```

This path is verified in game with Mesa: the diagnostics line reports
`OpenGL ES 3.2 Mesa`.

## AArch64 / ARM64

The aarch64 series is applied automatically when bootstrapping on an ARM64 host, or
explicitly when cross-building:

```sh
python3 tools/bootstrap.py --arch aarch64 --flavor nosro1
cmake -S . -B build-arm \
    -DCMAKE_BUILD_TYPE=Release \
    -DRESLOPSA_LIBRW_FLAVOR=nosro1 \
    -DRESLOPSA_LIBRW_FORCE_GLES=ON \
    -DRESLOPSA_LIBRW_PLATFORM=GL3 \
    -DRESLOPSA_LIBRW_GFXLIB=SDL2
cmake --build build-arm -j"$(nproc)"
```

`GTASA_PORT_ARCH` follows the target processor and can also be set explicitly to
`aarch64`. The optional patch series carries the ARM/older-library compatibility for
the port headers and platform code; the x86_64 build does not apply it. The resulting
binary is `build-arm/port/librw/reslopsa`.

The ARM build is verified with the nosro1 GLES renderer. Sound needs OpenAL Soft
1.21 or later; distributions that ship 1.19 have no `AL_SOFT_callback_buffer` and must
build OpenAL Soft from source or use a bundled newer library. If a target lacks OpenAL,
FFmpeg or recent SDL2/Vulkan headers, the media and audio paths can be disabled with
`-DGTASA_PORT_AUDIO=null -DGTASA_PORT_MOVIES=null -DGTASA_PORT_USERTRACKS=null`.

## External librw checkout

```sh
python3 tools/bootstrap.py --flavor aap --librw-dir /path/to/librw
cmake -S . -B build \
    -DRESLOPSA_LIBRW_FLAVOR=aap \
    -DRESLOPSA_LIBRW_DIR=/path/to/librw \
    -DRESLOPSA_LIBRW_PLATFORM=GL3 \
    -DRESLOPSA_LIBRW_GFXLIB=SDL2
cmake --build build -j"$(nproc)"
```

The checkout must be the pinned upstream revision, or a fork carrying the same API.
Our patches supply the API aliases, the external-window support and the camera-depth
changes that fakerw needs.

## System librw

```sh
cmake -S . -B build \
    -DRESLOPSA_LIBRW_FLAVOR=system \
    -Dlibrw_DIR=/path/to/librw/lib/cmake/librw
```

The installed librw must be built from a patched source; unpatched upstream does not
provide the fakerw API.

## Running

```sh
build/port/librw/reslopsa --data "/path/to/GTA San Andreas"
```

With no arguments the game starts in native-resolution fullscreen (desktop fullscreen,
never an exclusive mode change). Use `RESLOPSA_WINDOWED=1` for a window; combine it with
`RESLOPSA_MODE=1280x720` for a chosen window size.

The user files default to `$GTASA_USER_DIR`, or the XDG data folder. Two port variables
override them:

```sh
# whole user folder: saves, settings, Gallery, User Tracks
RESLOPSA_USER_DIR=/path/to/reslop-user ./reslopsa --data "/path/to/GTA San Andreas"

# save slots only; settings and other user files stay in the user folder
RESLOPSA_SAVE_DIR=/path/to/reslop-saves ./reslopsa --data "/path/to/GTA San Andreas"
```

Use absolute save paths; the save folder is resolved after the game changes to the data
folder. `GTASA_USER_DIR` remains supported when `RESLOPSA_USER_DIR` is unset.

## Tests

```sh
port/librw/tools/headless-run.sh build/port/librw/reslopsa "/path/to/GTA San Andreas"
```

The asset test is configured with `GTASA_ASSETS="/path/to/GTA San Andreas"`.

# reslopSA

The aim of this project is to bring GTA San Andreas to [librw](https://github.com/aap/librw).

## How can I try it?

- reslopSA requires the original game assets to work.
- Build reslopSA (see [Building](#building)).
- Move the reslopSA executable to the GTA San Andreas directory and run it with
  `--data`, or point it at the game folder. It starts in native-resolution fullscreen by
  default; use `RESLOPSA_WINDOWED=1` for a window.

## Building

Quick start with the default flavor (vendored aap librw, SDL2, normal GL context):

```sh
python3 tools/bootstrap.py
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    -DRESLOPSA_LIBRW_PLATFORM=GL3 \
    -DRESLOPSA_LIBRW_GFXLIB=SDL2
cmake --build build -j$(nproc)
```

Binary: `build/port/librw/reslopsa`.

reslopSA can also build the nosro1 librw with an SDL2 + OpenGL ES context for
handhelds and other embedded devices. AArch64/ARM64 builds bootstrap with
`--arch aarch64`; see [BUILDING.md](BUILDING.md) for all flavors, build options and
troubleshooting.

## Preparing the environment for building

The game folder can be passed with `--data` when running the executable, e.g.
`build/port/librw/reslopsa --data "/path/to/GTA San Andreas"`.

`RESLOPSA_USER_DIR` moves the whole user folder (saves, settings, Gallery and User
Tracks). `RESLOPSA_SAVE_DIR` moves only the `GTASAsf*.b` save slots; the other user
files stay in the normal user folder. Use an absolute save path:

```sh
RESLOPSA_USER_DIR=/path/to/reslop-user \
    build/port/librw/reslopsa --data "/path/to/GTA San Andreas"

RESLOPSA_SAVE_DIR=/path/to/reslop-saves \
    build/port/librw/reslopsa --data "/path/to/GTA San Andreas"
```

`GTASA_USER_DIR` remains supported when the RESLOPSA variables are unset.

### Linux

- Build with GCC or Clang, SDL2, OpenGL, OpenAL and FFmpeg.
- Run the executable with `--data` pointing at the GTA San Andreas folder.
- `RESLOPSA_WINDOWED=1` starts windowed at the native resolution; combine it with
  `RESLOPSA_MODE=1280x720` for a chosen window size.
- The default is fullscreen desktop at the native resolution, never an exclusive mode
  change.

> **About librw:** reslopSA uses the homebrew [librw](https://github.com/aap/librw/),
> shipped as submodules. The default is vendored aap librw; nosro1 and external
> checkouts are selected in [BUILDING.md](BUILDING.md).

## Contributing

Please read the [building manual](BUILDING.md) before changing the port.

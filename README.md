# Gothic Lockpicking

A C11 lockpicking simulator inspired by Gothic, built with raylib. Select a lock,
move its coupled plates into alignment, and manage pick durability. The
simulation is kept independent of raylib and includes five deterministic locks.

## Linux dependencies

You do not need to install the `libraylib-dev` package: CMake automatically
downloads and builds raylib if it is not already installed. You will need a
working internet connection for the first configure.

Install a C compiler, CMake, Make, and the Linux graphics development
libraries. On Debian or Ubuntu:

```sh
sudo apt update
sudo apt install build-essential cmake git libx11-dev libxrandr-dev \
  libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev
```

If you cannot install those system graphics libraries either, use raylib's
official Linux build instructions to check the requirements for your
distribution: <https://github.com/raysan5/raylib#installation>.

## Build and run

From the project directory:

```sh
make
make run
```

Or build directly with CMake:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/game
```

On the first configure, CMake fetches raylib 5.5 into the build directory.
Later builds can use the fetched source without downloading it again.

The game window is resizable. The interface keeps its 16:9 layout and scales
uniformly with the window; extra space in windows with a different aspect ratio
is letterboxed.

Run the simulation checks with `ctest --test-dir build --output-on-failure`.
Controls are shown in-game; use `W`/`S` to select a plate, `A`/`D` to move it,
`Z`/`Y` for undo/redo, and `R` to reset. `Shift+R` restores pick stock.

Press `E` or the `E` editor button to open the custom lock editor. The editor
supports 4-8 plates, pin starting positions, and `-1`/`0`/`+1` plate relations.
Every edit runs wall-free solvability validation. Use `Randomize Pins` to assign
valid starting positions, `Save JSON` to persist the draft, and `Play Lock` to
test it.

Custom locks are stored in `custom_locks.json` beside the game executable.
Built-in and valid saved custom locks remain available through the preset arrows.

Run `make clean` to remove generated build files.

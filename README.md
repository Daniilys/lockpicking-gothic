# raylib 2D game starter

A small C99 2D game starter using raylib. Move the blue square with WASD or the
arrow keys; close the window or press Esc to quit.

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

Run `make clean` to remove generated build files.

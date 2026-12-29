# Game Boy Emulator

An emulator for the original 1989 Game Boy in C++ with all 512 opcodes, keyboard input, audio and graphics (SDL3).

![Game Boy demo](./assets/gbe.png)

## Install from release

Download the latest version from
[GitHub Releases](https://github.com/losthread/gameboy-emulator/releases).

## Requirements

- A C++17 compiler and CMake 3.20+ (if you're building it from source)
- SDL3 (downloaded automatically by CMake if not installed)

### Installing SDL3

macOS: (with Homebrew)

```bash
brew install sdl3
```

Linux: check your distro's package manager (`apt search sdl3`, `pacman -Ss sdl3`). If it's not packaged then you have to build SDL3 from source:

```bash
git clone https://github.com/libsdl-org/SDL.git -b release-3.2.x
cd SDL
cmake -B build && cmake --build build
sudo cmake --install build
```

Windows: install SDL3 from the [SDL3 releases page](https://github.com/libsdl-org/SDL/releases) or let CMake download it automatically.

## Building and running

macOS, Linux or Windows (MinGW):

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

./build/gameboy roms/pokemon_red.gb
```

On Windows with Visual Studio, use `cmake --build build --config Release` and run `build\Release\gameboy.exe roms\pokemon_red.gb`

## Controls

```text
Keyboard        Joypad
W A S D    →    ↑ ← ↓ →
↑ ← ↓ →    →    ↑ ← ↓ →
Z X        →    A B
Enter      →    Start
RShift     →    Select
```

## Limitations

Some of [Blargg's test ROMs](https://github.com/retrio/gb-test-roms) inside ./tests/roms like dmg_sound #8-12, and oam_bug #1-8 except 3 and 6 are failing, but I didn't encounter anything that would affect the games I tested, at least (Pokémon Red). Please open an issue if you experience any bugs.

## AI disclosure

AI assistance was used to debug some errors for failing tests and release, some bitwise operations, and components like the APU and some parts of the CPU.

## References

Community maintained [Game Boy documentation](https://gbdev.io/pandocs/), the single most comprehensive reference.
[Game Boy opcodes table](https://izik1.github.io/gbops/) to check the spec of each opcode. [Blargg's test ROMs](https://github.com/retrio/gb-test-roms) for testing each component of the Game Boy. [SDL guides](https://glusoft.com/sdl3-tutorials/) for graphics and audio programming.

## License

MIT

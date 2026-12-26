# Building

## macOS (Apple Silicon)

You need Xcode or its command line tools, CMake 3.21 or newer, Ninja and Python 3.9 or newer. The build runs Xcode's clang twice on each file of the game's code: once to [translate](translated-code.md) it, and once to compile the result. With [Homebrew](https://brew.sh):

```bash
xcode-select --install
brew install cmake ninja
```

Clone the repository with its submodules:

```bash
git clone --recurse-submodules https://github.com/nojcc/chain-yanker.git
cd chain-yanker
```

If you already cloned it without the submodules, run `git submodule update --init`.

Configure, build and test:

```bash
cmake --preset macos-arm64
cmake --build --preset macos-arm64
ctest --preset macos-arm64
```

The program is `build/macos-arm64/chain-yanker/chain-yanker`. It opens a window and runs the game's main loop, at 30 frames a second, until you close it. It plays [the first movie](movies.md#how-the-game-plays-them), which Start ends after about a second, then shows the logos, the title and [its menu](game-code.md#the-title-screen). A new game opens the first room. Loading one and the options lead back to the menu. [Settings](#drawing) choose how it draws. These options help with testing:

| Option | Effect |
|---|---|
| `--headless` | Runs without a window or sound hardware, and draws on the processor. With `--renderer gpu` too, the graphics card draws, in a window that is never shown |
| `--frames COUNT` | Quits after that many frames. With `--room`, they count from when the room is open |
| `--save-image FILE` | Saves what the window shows as a PNG file before quitting |
| `--movie 1-6` | Plays [another of the game's movies](movies.md#how-the-game-plays-them) in place of the first one |
| `--room NUMBER` | [Opens a room](#looking-at-rooms) in place of the title screen |
| `--place NUMBER` | Starts at another of that room's places. The first is 0 |
| `--free-camera` | [Flies the camera](#looking-at-rooms) with the first pad |
| `--camera X,Y,Z,TURN,TILT` | The same, starting from this place |
| `--debug-text` | Shows [the text that the game prints for its developers](game-code.md#debug-text), which the original never does |
| `--fades` | Fades a coloured screen to black and back, over and over, with [the game's own fades](game-code.md#fades) |
| `--list-calls` | Prints the name of each of the game's functions that [isn't in the port yet](left-out.md) when it's first called. Before quitting, prints the calls to PS2 functions that [do nothing yet](stand-ins.md), with how often each was called and its last arguments |
| `--strict` | Stops the program at the first of those calls, for a debugger |
| `--log-input` | Prints [what the pads do](#controls) |

Images and lists that come from the game don't belong in the repository.

### Your copy of the game

The program needs the files from the disc of your own copy of God Hand (NTSC-U, SLUS-21503). Building and testing don't. It reads them from either of these:

- an image of the disc, as an `.iso` file, or
- a folder with at least `_DATA.AFS`, `GODHAND.FST` and `SLUS_215.03`, which are at the top of the disc. The first two hold the game's files, and the third is its executable, from which the port loads the [data](game-code.md#the-games-data) that the game's code needs. It never loads the code in it.

Set where it is once:

```bash
build/macos-arm64/chain-yanker/chain-yanker --set-game path/to/game.iso
```

This checks the files, then saves the full path in a settings file, `~/Library/Application Support/chain-yanker/chain-yanker.ini` on macOS. You can also edit that file. A line sets the path:

```ini
game = /full/path/to/game.iso
```

To use another copy for one run, add `--game path/to/copy`, which takes priority over the saved one. `--config path/to/file.ini` uses a different settings file.

If no path is set, or the files are missing, incomplete or damaged, the program says what's wrong and exits with status 1. It never writes to your copy.

An image has to be a plain one: a copy of every sector, 2048 bytes each. Compressed ones, such as `.chd` and `.cso`, can't be read.

### Drawing

These settings go in the same file, one per line, as in `resolution = 4`. The options do the same for one run, and take priority.

| Setting | Option | Values |
|---|---|---|
| `renderer` | `--renderer` | `gpu` draws with the graphics card and is the default. `processor` is much slower: only a resolution of `1` is fast enough with it. It's also used when there is no graphics card that can do it, which is logged |
| `resolution` | `--resolution` | `1` to `4`: how many times the PS2's resolution to draw in. The default is `1` |
| `aspect` | `--aspect` | The shape of the picture, from `4:3`, the default, to `4:1`. For example `16:9` or `21:9` |

Both renderers draw the same picture, except for differences in rounding.

In a wider shape, menus and movies keep their proportions and are in the middle. Fades cover the whole window. [Game code](game-code.md#larger-and-wider-pictures) explains how.

The graphics card needs macOS so far. [The library's documentation](../libps2host/README.md#drawing) explains why.

### Saves

The PS2's memory cards are folders of plain files: `memory-cards/1` and `memory-cards/2`, next to the settings file. They're made when something is first saved. To back up your saves, or to move them to another computer, copy `memory-cards`.

The game can't save yet, because its screens for that aren't in the port.

### Looking at rooms

`--room` opens any room of the game, at the place where the player would come in. Its number is the hexadecimal one in the name of the room's file, such as `100` for the first room. [Listing the files](#listing-and-extracting-the-games-files) shows which there are.

```bash
build/macos-arm64/chain-yanker/chain-yanker --room 100 --free-camera
```

With `--free-camera`, the first pad flies the camera in every room but the title screen:

| | Keyboard | Gamepad |
|---|---|---|
| Move | W, A, S, D | Left stick |
| Look around | Arrow keys, or T, F, G, H | Right stick or d-pad |
| Down, up | Q, E | Shoulder buttons |
| Slower, faster | 1, 3 | Triggers |
| Back to the start | Return | Start |
| Print where the camera is | Backspace | Back |

The last one prints the options that open the room with the camera at the same place. The angles are in degrees.

When a room has something that the port doesn't draw yet, the program logs what it is, once for each kind.

The tools are in `chain-yanker/tools/`, and the game's code doesn't know about them.

### Listing and extracting the game's files

`chain-yanker-files`, in the same folder as the program, reads `_DATA.AFS`. It uses the saved copy, and takes `--game` and `--config` too.

```bash
build/macos-arm64/chain-yanker/chain-yanker-files list
build/macos-arm64/chain-yanker/chain-yanker-files list 'folder/*' 12
build/macos-arm64/chain-yanker/chain-yanker-files show 'folder/*'
build/macos-arm64/chain-yanker/chain-yanker-files extract path/to/output 'folder/*'
```

`list` prints each file's number, its size in bytes and its name. Without a pattern, the commands use every file. Some files are archives themselves: extract one, then read it with `--archive path/to/file.afs`. Its files have only numbers.

`show` prints what each file holds: the parts of a [pack](formats.md#packs), and the sizes of textures, models and motions. For anything else it prints the size in bytes.

`extract` never overwrites a file, and refuses a folder inside a git repository, because the game's files must never be committed.

### Controls

The keyboard and the first gamepad both control the first pad. A second gamepad controls the second pad.

| DualShock 2 | Keyboard | Gamepad |
|---|---|---|
| D-pad | Arrow keys | D-pad |
| Left stick | W, A, S, D | Left stick |
| Right stick | T, F, G, H | Right stick |
| Triangle, circle, cross, square | I, L, K, J | Top, right, bottom, left button |
| L1, R1 | Q, E | Shoulder buttons |
| L2, R2 | 1, 3 | Triggers |
| L3, R3 | 2, 4 | Stick clicks |
| Start, select | Return, Backspace | Start, back |

To see what the keyboard and gamepads do, run:

```bash
build/macos-arm64/chain-yanker/chain-yanker --log-input
```

It prints a line when a gamepad connects or disconnects and whenever a pad changes, such as `Pad 1: cross 255, left stick 0 128`. The number after a button is its pressure, from 0 to 255. Stick positions are X then Y, where 0 is left or up, 128 is the centre and 255 is right or down. Stick, trigger and pressure changes smaller than 8 are left out. The window must have the focus for the keyboard to work.

### SDL3

SDL3 is a git submodule in `external/SDL`, fixed to one commit, and is built with the program as a static library. To build it once and reuse it, install it separately and point the main build at it:

```bash
cmake -G Ninja -S external -B build/external -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/external
cmake --install build/external --prefix build/sdl3
cmake --preset macos-arm64 -DCHAIN_YANKER_INSTALLED_SDL3=ON -DSDL3_ROOT="$PWD/build/sdl3"
```

### libmpeg2

[libmpeg2](https://github.com/ittiam-systems/libmpeg2) by Ittiam Systems decodes video. It's a git submodule in `external/libmpeg2`, fixed to one commit, and the port never changes it. `external/mpeg2` builds it, instead of its own build files: only the parts in plain C, which work with any processor and compiler, and without its threads.

The build copies its `LICENSE` and `NOTICE` to `licenses/libmpeg2`, next to the program. Every copy of the program has to include them.

Before moving the submodule to another commit, check that it still decodes ordinary video:

```bash
ctest --preset macos-arm64 -R mpeg_test
```

These tests write made-up video as encoders do, and compare the pictures with the standard's formulas. The library's commit `4e8977d` fails them. It refuses pictures whose unused motion values are 15. In ordinary video, every picture that isn't predicted from two others has some of those.

### Run-time checks

The compiler can add checks to the port that stop it at a mistake that would otherwise go unnoticed. To run the tests with them:

```bash
python3 scripts/sanitize.py
```

It makes two builds in `build/`, because the checks can't be combined. One finds reads and writes outside an object, use of freed memory and undefined behaviour. The other finds data that two threads use without taking turns. The first run also builds SDL3 for both. libmpeg2 is left out of the check for undefined behaviour, because it shifts negative numbers to the left. Any options are passed on to CMake. CI runs it too.

Tests that need a graphics card are skipped if there is none that can draw for the port. With the environment variable `PS2HOST_NEEDS_GRAPHICS_CARD` set, as in CI, they fail instead.

## Reports

To measure how much matched code compiles, run:

```bash
cmake --build --preset macos-arm64 --target compile-report
```

To refresh the numbers in `docs/`, run the scripts directly. The second one reads the boot ELF and the `.rel` modules from your own copy of the game, which the decompilation's `scripts/extract_iso.sh` and `scripts/afs_extract.py` can extract:

```bash
python3 scripts/compile_report.py --update-docs
python3 scripts/platform_calls.py --elf path/to/SLUS_215.03 --modules path/to/rel --update-docs
python3 scripts/stand_ins.py --update-docs
```

The last one also runs as a test, without `--update-docs`.

## Adding a platform

1. Add a folder in `chain-yanker/platform/` that implements `Platform::Name` from `platform/platform.h`.
2. Map the CMake system name to that folder in `chain-yanker/CMakeLists.txt`.
3. Add a preset to `CMakePresets.json`.

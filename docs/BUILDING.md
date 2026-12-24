# Building

## macOS (Apple Silicon)

You need Xcode or its command line tools, CMake 3.21 or newer, Ninja and Python 3.9 or newer. With [Homebrew](https://brew.sh):

```bash
xcode-select --install
brew install cmake ninja
```

Clone the repository with its submodule:

```bash
git clone --recurse-submodules https://github.com/nojcc/chain-yanker.git
cd chain-yanker
```

If you already cloned it without the submodule, run `git submodule update --init`.

Configure, build and test:

```bash
cmake --preset macos-arm64
cmake --build --preset macos-arm64
ctest --preset macos-arm64
```

The program is `build/macos-arm64/chain-yanker/chain-yanker`. It prints its version and platform.

## Reports

To measure how much matched code compiles, run:

```bash
cmake --build --preset macos-arm64 --target compile-report
```

To refresh the numbers in `docs/`, run the scripts directly. The second one reads the boot ELF and the `.rel` modules from your own copy of the game, which the decompilation's `scripts/extract_iso.sh` and `scripts/afs_extract.py` can extract:

```bash
python3 scripts/compile_report.py --update-docs
python3 scripts/platform_calls.py --elf path/to/SLUS_215.03 --modules path/to/rel --update-docs
```

## Adding a platform

1. Add a folder in `chain-yanker/platform/` that implements `platform.h`.
2. Map the CMake system name to that folder in `chain-yanker/CMakeLists.txt`.
3. Add a preset to `CMakePresets.json`.

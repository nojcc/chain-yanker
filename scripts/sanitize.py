#!/usr/bin/env python3
"""Build the port with the compiler's run-time checks and run the tests.

There are two builds, because the checks can't be combined. They run at the same
time, each in its own folder in build/:

  address   reads and writes outside an object or after it's freed, and undefined
            behaviour such as a misaligned pointer or an overflow
  thread    data that two threads use without taking turns

SDL3 is built once for both, without the checks, and installed in build/sdl3.
Tests that don't run the port's code are left out.

usage: sanitize.py [--installed-sdl3] [CMAKE_OPTION ...]

--installed-sdl3 uses what's in build/sdl3 already. The other options go to every
cmake command that configures a build.

Exits with 1 if a build or a test fails.
"""

import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILDS = ("address", "thread")
SDL = ROOT / "build" / "sdl3"


def configure(source, folder, options):
    return ["cmake", "-G", "Ninja", "-S", str(source), "-B", str(folder), "-DCMAKE_BUILD_TYPE=RelWithDebInfo", *options]


def sdl_commands(options):
    folder = ROOT / "build" / "external"
    return [
        configure(ROOT / "external", folder, options),
        ["cmake", "--build", str(folder)],
        ["cmake", "--install", str(folder), "--prefix", str(SDL)],
    ]


def test_commands(name, options):
    folder = ROOT / "build" / f"sanitize-{name}"
    return [
        configure(ROOT, folder, [f"-DCHAIN_YANKER_SANITIZE={name}", "-DCHAIN_YANKER_INSTALLED_SDL3=ON",
                                 f"-DSDL3_ROOT={SDL}", *options]),
        ["cmake", "--build", str(folder)],
        ["ctest", "--test-dir", str(folder), "--output-on-failure", "-j", "4"],
    ]


def run(commands):
    """Returns whether every command passed, the seconds they took, and their output."""
    start = time.monotonic()
    output = ""
    for command in commands:
        result = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
        output += result.stdout
        if result.returncode != 0:
            return False, time.monotonic() - start, output
    return True, time.monotonic() - start, output


def report(name, passed, seconds, output):
    if not passed:
        print(output)
    print(f"{name}: {'passed' if passed else 'FAILED'} in {seconds:.0f} seconds", flush=True)
    return passed


def main(arguments):
    options = [argument for argument in arguments if argument != "--installed-sdl3"]
    if options == arguments and not report("sdl3", *run(sdl_commands(options))):
        return 1
    with ThreadPoolExecutor(len(BUILDS)) as pool:
        results = list(pool.map(lambda name: run(test_commands(name, options)), BUILDS))
    passed = [report(name, *result) for name, result in zip(BUILDS, results)]
    return 0 if all(passed) else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

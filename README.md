# Frontline

A one-window rock vocal chain (VST3, AU on Mac, and standalone). See [docs/method.md](docs/method.md) for the signal order.

**Status:** early version (0.1.0). Built and unit-tested on Linux. Not yet tried in a DAW, listened to, or built on Mac or Windows.

## Build

Needs CMake 3.22+, a C++17 compiler and Git. JUCE 8.0.10 downloads on the first build.

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure

Plugins end up in `build/Frontline_artefacts/Release/`. On Linux, install the packages listed in `.github/workflows/build.yml` first.

To run only the audio tests, without JUCE, add `-DFL_BUILD_PLUGIN=OFF` to the first command.

## Controls

- **Clean, Bite, Squeeze, Grit:** 0 to 10
- **Slap:** time and level. **Plate:** decay and level
- **Presets:** Verse Grit, Big Chorus, Clean Lead, Live Safe

## Licence

No licence has been chosen, so all rights are reserved by default. Frontline uses [JUCE](https://juce.com), which is dual-licensed (AGPLv3 or commercial). Choose terms that satisfy it before sharing builds.

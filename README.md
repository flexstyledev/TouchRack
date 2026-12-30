# TouchRack

![TouchRack wordmark](Assets/logo.png)

**A touchscreen-oriented Windows plugin host for live keyboardists, instrumentalists and performers.**

TouchRack is an open-source, native C++17 project built with JUCE. It brings instruments, effects, routing and performance controls together in a five-lane live rack.

**Current version: 0.6.6 — development preview.** Both x64 and x86 Windows builds and installers succeeded on the 0.6.5 baseline (then numbered 1.4.0). The 0.6.6 portable regression suite has passed with Release-style NDEBUG enabled. A complete Windows rebuild and live audio/plug-in acceptance test for this version remain pending. Do not rely on an untested configuration for a critical performance.

## Features

- Five instrument lanes with up to four serial effects each, plus a four-insert master effects chain.
- VST2 and VST3 hosting; x64 edition supports both 64-bit and 32-bit plug-ins through matching-architecture worker processes. Standalone x86 edition supports 32-bit plug-ins.
- Per-lane MIDI device/channel and stereo hardware output routing, pan, volume, metering, mute and solo.
- Windows Audio/WASAPI and optional ASIO support.
- Touch-sized patch navigation, plug-in search, ten rack presets, full-screen performance mode and global Panic/Master Mute.
- Internal/external MIDI clock, tap tempo, host MIDI Learn and metronome with custom WAV clicks, independent volume, stereo balance and selectable hardware outputs.
- Separate plug-in processes and bounded DSP deadlines; isolation is not a security sandbox.

## Build from source

Requirements:

- Windows 10/11 development PC, Visual Studio 2022 (Desktop development with C++, both x86 and x64 toolchains, Windows SDK).
- CMake 3.22 or newer and Git.
- JUCE 7.0.12 (fetched automatically by CMake or supplied locally).
- Optional authorized ASIO SDK and matching installed driver. NSIS 3 is optional for installer generation.

In PowerShell, from the repository root:

```powershell
# Build both architectures using Windows Audio/WASAPI:
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -NoAsio

# Build with ASIO if you have the appropriate SDK:
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdk "C:\SDKs\ASIO"

# Build with a local JUCE checkout:
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -NoAsio -JuceDir "C:\SDKs\JUCE-7.0.12"
```

The build runs tests and places the portable executables in `dist/`. Keep `TouchRack.exe` and `TouchRack-x86.exe` together when running the x64 host. The x86 executable may also be run independently. Supply `-NoVst2` for a VST3-only build, or `-Installers` to create NSIS installers.

For full setup, usage and packaging instructions, see [GUIDE.md](GUIDE.md).

## Documentation

- [Release history](CHANGELOG.md)
- [Build and user guide](GUIDE.md)
- [Windows acceptance test checklist](TESTING.md)
- [Contributing](CONTRIBUTING.md)
- [Third-party notices](THIRD_PARTY_NOTICES.md)
- [Dependency and distribution licensing checklist](LICENSING_REVIEW.md)

## License

TouchRack's original application code is licensed **GPL-3.0-only**; see [LICENSE](LICENSE), [COPYING](COPYING) and [LICENSE_NOTICE.txt](LICENSE_NOTICE.txt). Copyright Michael “Flexstyle” Birch. Third-party code retains its original licenses and notices.

The bundled clean-room VST2 compatibility code by Xaymar is documented in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). JUCE and any ASIO SDK are obtained separately. Before distributing binaries, verify the applicable JUCE, VST3 and ASIO license elections, corresponding-source obligations, notices and branding requirements described in [LICENSING_REVIEW.md](LICENSING_REVIEW.md).

VST and ASIO are marks of Steinberg Media Technologies GmbH. No affiliation or endorsement is implied.

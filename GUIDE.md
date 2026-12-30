# TouchRack 0.6.6 — user and build guide

Earlier version references describe internal development builds from before the 0.6.5 numbering reset.

## Build on Windows 10/11 x64

0.4.2 retains the 0.4.1 Windows Rectangle name collision fix and adds modern ASIO callback signature compatibility; it adapts JUCE's ASIO parameter storage to the exact 32-bit integer type declared by your SDK. CMake copies only JUCE's audio-devices module to the x64 build directory and patches that copy; it never edits your JUCE or ASIO SDK folders. The buffer-switch, time-info and message callback signatures use the SDK's exact signed integer and ASIOBool types, without function-pointer casts. Legacy long-based ASIO headers and modern ASIOInt32-based declarations are intended to work. The script detects Visual Studio's bundled CMake when needed and uses H:\dev\JUCE-7.0.12 and H:\dev\ASIOSDK as defaults if present. Explicit arguments override those defaults.

Install Visual Studio 2022 Community or equivalent MSVC Build Tools with **Desktop development with C++**, Windows SDK, CMake 3.22+, Git, and both x86 and x64 C++ toolchains. TouchRack 1.0.0 builds the MSVC runtime into the binaries; individual plug-ins may require additional runtimes.

Open PowerShell in the extracted folder. The build retrieves pinned JUCE 7.0.12 from GitHub, unless you supply a local checkout with `-JuceDir`. Supply an authorized Steinberg ASIO SDK folder (with `common\iasiodrv.h`) if using ASIO. Xaymar’s clean-room VST2 SDK is bundled and enabled by default for both architectures; no official Steinberg VST2 SDK or external VST2 download is required.

```powershell
# VST2 and VST3 (x86 / x64) + ASIO and Windows Audio
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -AsioSdk "C:\SDKs\ASIO"

# VST2 and VST3 with Windows Audio only
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -NoAsio

# Optional VST3-only build
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -NoAsio -NoVst2
```

For the portable x64 host, keep both EXEs in the dist folder together and launch TouchRack.exe. TouchRack-x86.exe is the x86 worker and can also be launched independently as a 32-bit-only host. Build and deploy both architectures together for the x64 edition. Rack formats 2-6 remain readable; new saves use format 6, including master bus, per-lane MIDI device routing and stereo hardware output selection. The build runs the CTest suite on each architecture: 14 entries with VST2 enabled, 13 without. Runtime test checks are always active even in Release builds, and the Performance and Protocol targets exercise the transport and IPC layout respectively. Keep all accompanying license notices with distributed binaries.

A VST3-only build cannot load ordinary VST2 .dll files. ASIO requires both an ASIO-enabled build and a compatible installed driver matching the host (64-bit for x64 or 32-bit for standalone x86). The x86 worker receives audio and MIDI from the x64 host, so it does not need a separate driver in the x64 edition.

### Build distributable installers

Install [NSIS 3](https://nsis.sourceforge.io/Download) on the development PC, alongside the existing Visual Studio 2022 C++ and CMake toolchain. Then from the source root in PowerShell:

~~~powershell
# Build and run tests for both architectures, then package both installers
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -Installers

# If NSIS is not on PATH or in the standard installation location:
powershell -ExecutionPolicy Bypass -File .\Build.ps1 -Installers -MakeNsis "H:\dev\NSIS\makensis.exe"

# If both binaries have already been built, package without a rebuild:
powershell -ExecutionPolicy Bypass -File .\Build-Installers.ps1
~~~

The usual H: SDK defaults and explicit -JuceDir, -AsioSdk, -NoAsio, -NoVst2 options are unchanged. The new -Installers flag is optional; the normal build still produces the portable dist folder. The packaging script verifies the two EXE versions and PE architectures and requires the license notices.

| Installer output (in installers/) | Host | Included plug-in workers |
| --- | --- | --- |
| TouchRack-0.6.6-x64-Setup.exe | x64 | x64 and x86 |
| TouchRack-0.6.6-x86-Setup.exe | x86 | x86 only |

The setup files require ordinary administrator approval for a machine-wide install. Only distribute the installer appropriate to the recipient; the x64 installer already includes the x86 worker. Plug-ins and ASIO drivers are not bundled. The installers and EXEs are unsigned by default; sign the release with your own code-signing certificate if desired. Before public distribution, review the actual SDK license elections and required branding/source obligations described in LICENSING_REVIEW.md. The installer includes notices, but that alone does not establish redistribution permission.

## Rack and plug-in library

1. Select **Options > Audio / MIDI**. Choose ASIO or Windows Audio/WASAPI, output device/channels, sample rate, buffer size, and desired MIDI inputs. Start with 48 kHz / 256 or 512 samples. Device selections are saved on normal exit separately from racks.
2. Tap **+ Instrument** or the lane/master **FX** button followed by an empty insert position. The searchable library filters by actual instrument/effect metadata, name, vendor, format and bitness. Select a row and **Load selected**, or double-tap it. A background scan starts on first launch, indexes standard VST3/VST2 locations and persists the result. **Add folder** adds a custom directory; **Scan / refresh** rebuilds the index and **Cancel scan** retains the prior index. **Browse file** is the manual fallback. Each candidate is probed in a disposable matching-bitness child process, with a 15-second per-candidate timeout. Scan failures are skipped and counted. Avoid scanning during a critical performance.
3. Up to four ordered insert effects can be loaded per slot. Empty positions are skipped. Instruments and individual effects may have different bitness. The indexed browser supports distinct plug-in descriptions in shell modules; direct file loading chooses the first matching description.
4. Tap the loaded instrument for its editor, bypass, replace/reload or remove. Use the FX menu for these operations on effects and for moving FX left/right. Native plug-in editor windows are separate worker windows; touch behavior depends on the vendor.
5. Choose a MIDI device and channel from the nested MIDI dropdown per slot. Multiple slots on Omni layer instruments. Each slot has stereo balance, gain, peak meter and prominent full-height MUTE (red when active) and SOLO (amber when active) pads. Muting a soloed lane still silences it; multiple solos are supported. Select Master or a direct stereo hardware pair in each lane Audio Output dropdown. The master output level is in the master bus row. **Panic** sends sustain off, all sound off and all notes off to all channels.
6. Use the **Master FX** row below the instrument lanes to add up to four stereo serial master inserts. Open the single Master FX button to manage each insert. **Bypass all master effects** in that menu bypasses the whole chain without unloading anything. The master output fader is post-FX, and the adjacent meter shows pre-clip post-fader peaks.
7. Use **Options > Full Screen** for stage use. Landscape 1280×800 logical pixels or larger is recommended; test scaling and smaller displays before a show.

## Instrument preset controls

Each instrument row has large **Prev** and **Next** pads with a **Patches** picker between them. They use JUCE's native plug-in program APIs, querying the current program and program count and calling setCurrentProgram on the matching plug-in worker's message thread. No MIDI CC or MIDI Program Change is generated. The controls wrap at either end of the exposed list, and are independent of MIDI channel, mute, solo and bypass. The instrument status shows the host-visible program number and count, or indicates there is no host-accessible preset list. If a plug-in rejects a request, the status reports that rather than pretending to change the preset.

Not all VST2 or VST3 instruments expose their internal browser presets as host-accessible programs. The pads are disabled if fewer than two programs are reported; use that instrument's own editor for proprietary browser presets. A plug-in may expose only a subset of its sounds, and its reported program order may differ from its editor browser. The old version 0.5.0 patch CC configuration attributes are ignored on loading and no longer written on saving. Saved plug-in state and TouchRack rack presets are independent of plug-in programs.

Requests are queued in order (up to 32 queued plus one in flight per instrument). The host skips that instrument's audio while the worker switches presets to avoid blocking other lanes. Preset loading can briefly silence a lane, cut held notes, or omit notes played during the switch; change sounds between phrases when possible. The editor remains a separate window raised using Windows foreground activation. Neither ASIO nor the clean-room VST2 SDK changes in this version.

## Master effects bus

Signal flow: each instrument → its own four optional inserts → lane balance/gain/mute/solo → summed stereo master → four optional master inserts → master output gain → unity clipping safety → device output.

All audible tracks routed to Master feed the same master effects chain, once, after those tracks have been mixed. Direct tracks instead feed their assigned physical stereo pairs. Floating-point headroom is preserved until the final clipping stage, so a compressor/limiter on the master bus can act on the actual mix. Master effects can receive the same clock/transport as the track effects and unconsumed MIDI from the enabled inputs, without duplicating MIDI per lane. Reverb/delay tails and plug-ins that generate signal may continue when all instrument lanes are muted, as expected for post-mix effects. The output fader still controls the master result.

Each master insert uses its own matching-architecture worker, supports x86 or x64, and is subject to the same real-time block deadline. If a plug-in fails or misses the deadline, its processing is skipped/dry for that block; the final clipping safety is not a substitute for a limiter. The four new serial stages can increase DSP scheduling overhead, so validate buffer size and latency with your actual master chain.

## Save, open, and performance presets

- **Save rack** creates a named `.trrack` file containing the five lanes and master effects bus, full plug-in state chunks, exact plug-in identity/path/bitness, insert order, bypass, MIDI device/channel routes, levels, stereo balance, mute/solo, master level, master FX global bypass, tempo, clock source and MIDI CC mappings.
- **Open rack** restores a saved rack. Previous 0.2.0 (format version 2) racks load with an empty, enabled master effects chain; format version 3 racks preserve their channel setting with all enabled MIDI inputs; format version 4 preserves the MIDI device selection; format version 5 preserves lane output routing; new saves use format version 6 with master output selection as well. The master plug-ins and their state/bypass/order are included in staged preset recall. Load only trusted files: recall starts native plug-in binaries at the stored paths.
- **Rack presets:** right-click or long-press one of ten numbered buttons to save or clear that slot. Confirm overwrites and clearing. Tap a populated numbered button once to recall it. A star indicates a saved preset; the highlighted button identifies the last recalled/stored preset, not whether current edits exactly match it.
- State capture briefly pauses audio and sends Panic on completion. Saving refuses an unresolved, hung or still-loading plug-in; the prior file is retained on failure. The rack format allows up to 64 MiB raw per plug-in state and 300 MiB raw total per rack.
- Recall builds a staged replacement rack, restores each plug-in before activation, and swaps all lanes together after every worker reports ready. The previous rack remains active during staging and is retained on missing plug-in, load error or 60-second loading timeout. This is not seamless audio crossfading or instant patch changes: staging duplicates worker resources temporarily, and the actual change can cut held notes and reset transport. Test heavy presets before live use.
- Files contain plug-in state and absolute binary paths, not copies of plug-ins, samples or licenses. Vendor-specific external content must remain available. Serialization depends on the plug-in correctly implementing its own state APIs.

## MIDI learn

Open **Options > MIDI Learn**, select Master, a slot level/mute/solo or Tempo, and move a physical knob, fader or button. The next channel-specific CC is mapped. Matching CCs are consumed by TouchRack; unmapped CCs continue to the appropriate instrument/effects. One channel/CC is assigned to one target, and learning a new CC replaces the target's old mapping. Levels and tempo use absolute CC 0–127 values; mute and solo interpret values 64–127 as on, 0–63 as off. Use a controller's latching/toggle CC mode if desired. The menu also cancels learning and clears all mappings. Mappings persist when the rack/preset is saved. Plug-ins' own native MIDI learn can still use unmapped CCs. Host mapping of arbitrary individual VST parameters is not included.

## Tempo and MIDI clock

- Set tempo (40–240 BPM) using the slider, MIDI learn or repeated **Tap**.
- **Play / Stop** controls internal transport (stop resets musical position). Internal mode supplies BPM, PPQ, samples, time, last bar start and playing state to every worker's VST playhead; 24-PPQN MIDI clock and start/stop messages are also sent to plug-in MIDI inputs.
- Tap **Sync** to switch to external MIDI clock. Enable the desired clock-producing MIDI input in Audio / MIDI, ideally only one source. The host follows incoming timing clock (F8), start, stop, continue and song position pointer. It estimates tempo from inter-tick sample spacing with smoothing, and shows MIDI waiting/locked. External transport information is published at block boundaries; a one-second clock loss after ticks stops the transport.
- The internal clock does not send MIDI clock to an external physical output in this release. The VST host playhead time signature is fixed at 4/4; the metronome has its own configurable meter. Plug-in treatment of MIDI clock and host tempo is vendor-dependent.

## Metronome

- Each instrument lane has a vertical **PAN** slider between FX and volume. Up moves the stereo balance right, down moves it left, and double-click returns to centre. Balance is applied after the lane's FX and before routing to the master or a direct pair. Centre preserves the original stereo signal; no crossfeed is added. Pan is saved in rack files and numbered presets; older racks default to centre. The optional pan attribute is backward-compatible with rack format 6.
- **Options > MIDI Learn** replaces the old header button; existing mappings and the learning/cancel/clear workflow are unchanged.
- Tap **Metronome** in the transport header to enable or disable the click. The button flashes at scheduled clicks. The adjacent **Click volume** slider sets an independent monitor level (default 35%). Internal mode runs even when transport is stopped, and follows the host transport when playing. External mode waits for incoming MIDI transport and follows its tempo and position; Stop or clock loss silences it.
- **Options > Metronome Settings** opens a separate window. Choose a numerator (1–32), denominator (1, 2, 4, 8, 16 or 32), and click division (whole through 32nd notes). Each bar restarts the click grid, including odd meters. The default downbeat is accented. WAV files can replace the click separately for the downbeat and each note division (mono/stereo, 8–192 kHz, up to five seconds); Default restores the built-in sound. Without a custom downbeat, a custom division sample also plays on the downbeat. Missing or unreadable files fall back to the built-in click; paths are retained for troubleshooting.
- The click has separate stereo balance and audio routing: **Follow master output** or any enabled complete physical stereo pair, even a pair reserved for Master or shared with instrument lanes. The click mixes directly into the selected hardware output after master FX and level, independently of lane mute/solo. Global **MASTER MUTE** still silences all hardware outputs. Explicit offline routes stay silent until the original device/pair returns or another is selected.
- Metronome settings (including volume and custom WAV paths) are application-wide, saved in metronome.xml. The enable button starts off on every application launch; WAV files are referenced, not embedded in racks. Long custom sounds may overlap, with a 24-voice limit to bound real-time work. Meter settings affect the click only, not the VST host's existing 4/4 playhead signature.


## Performance and monitoring

Audio runs stereo. All five instrument jobs dispatch in parallel; subsequent insert stages are parallel across lanes, followed by the serial master inserts. Worker events share one deadline (85% of the device block duration). There is no intentional extra block of buffering. The host polls with a scheduler yield rather than waiting indefinitely; late replies are discarded and subsequent blocks may recover. A worker that remains unresponsive for about one second is quarantined (silent instrument, dry effect) and must be reloaded. Missing a stage can bypass that processing for the affected block.

The top strip reports **CPU** (smoothed duration as a percentage of the device callback's block budget, including bridge waiting, not Windows overall CPU usage), **Drop** (host-detected callbacks over budget, lock contention or missed processing deadlines) and **DSP** (individual worker deadline misses). Options > Reset Stats clears counters. These are host diagnostics, not ASIO driver's hardware xrun counter; zero counts do not prove glitch-free playback.

## Remaining limitations

- Stereo output; mono plug-ins adapted. No surround, sidechain routing, latency compensation, instrument MIDI output routing, SysEx, plug-in automation or hardware clock output.
- x86 VST3 depends on an actual x86 binary and SDK compatibility; VST2 is enabled by default; opt out with `-NoVst2` or CMake `-DENABLE_VST2=OFF`.
- Some plug-ins misreport their category, display authorization dialogs during scanning or don't restore state reliably. Scan and test manually where needed.
- Audio device changes re-prepare workers asynchronously. Some plug-ins reset internally.
- Worker isolation protects against many plug-in crashes, but is not a security sandbox. One process per plug-in means higher CPU/memory overhead; test low-latency stability on your hardware.
- Maximum 4096 samples per block, 512 short MIDI events per lane or master bus/block. Post-FX, post-fader master output clips at unity (not a mastering limiter).
- The app stores data in the current user's application-data directory under Flexstyle/TouchRack: `plugins.xml`, `devices.xml` and `preset-1.trrack` through `preset-10.trrack`. Metronome preferences are stored in metronome.xml, with separate per-user settings for x86. It does not automatically reopen a rack.
- Installers can be built with NSIS 3; generated executables and installers are unsigned by default. See THIRD_PARTY_NOTICES.md and licenses/ for the clean-room SDK attributions. JUCE, its bundled VST3 SDK, and any separately supplied ASIO SDK have independent licensing terms; review those before distributing.

## Validation and sources

Portable C++17 tests in `tests/` verify IPC layout, clock timing, MIDI mapping math, clock-loss behavior, lane mute/solo summing, master insert order/global bypass, post-FX level, stereo pair validation, sparse channel mapping, isolated direct/master routing, shared output summing, global mute and final output clipping. The Windows compiler, ASIO driver, and actual plug-ins were unavailable here. The VST2 ABI test checks structure sizes, field offsets, callback types and opcode values; Windows builds execute it separately for Win32 and x64. The native 64-bit Linux ABI test ran successfully; a 32-bit freestanding compile passed all layout assertions (without a Windows runtime), and the JUCE 7.0.12 speaker and MIDI host helper headers passed syntax checks. Full compilation and end-to-end Windows playback, GUI, scanning, preset and clock testing remain required. Follow TESTING.md.

- Protocol.h / Performance.h — fixed-width bridge/timing data and portable clock
- Mixing.h — headroom-preserving stereo summing, master insert sequencing and output mapping
- Bridge.* / Worker.* — process launch, state transfer, VST hosting, DSP, playhead
- Catalog.* — isolated scans, persisted index, browser
- Rack.* — audio/MIDI engine, UI, rack files, staged presets
- Main.cpp — host, DSP worker and scan-worker entry points
- Build.ps1 / CMakeLists.txt — dual-architecture Windows builds

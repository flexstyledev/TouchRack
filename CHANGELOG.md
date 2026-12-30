# TouchRack release history

Version **0.6.5** establishes the new development numbering baseline. It contains the complete functionality of the prior internal build numbered 1.4.0, with no functional changes. The historical internal build identifiers below are retained for reference only; they are not part of the new release sequence. For current instructions see README.md and GUIDE.md.

## 0.6.6: warning cleanup and Release test coverage

- The metronome test now fills float sample buffers with float zero literals, correcting the source of the MSVC C4244 warning seen in both Windows architectures.
- All runtime test assertions now use a shared, always-active check with file/line diagnostics and a nonzero exit on failure, independent of NDEBUG. This restores all Mixing checks in Release builds and preserves checks in the Metronome and Performance tests. Compile-time static assertions and explicit nonzero-return checks remain unchanged.
- Existing Performance (clock/transport/CC checks) and Protocol (IPC layout compile-time checks) tests are registered in CTest for both architectures, with or without VST2. The full VST2-enabled Windows suite now has 14 tests (13 without VST2).
- Updated version metadata and installer names. No functional application, rack format, worker protocol, plug-in SDK or audio-processing changes. The 0.6.5 baseline built successfully on Windows x64 and x86 under the former internal version number 1.4.0; 0.6.6 requires a fresh Windows build.

## 0.6.5: lane pan and metronome

- Each instrument lane has a vertical **PAN** slider between FX and volume. Up moves the stereo balance right, down moves it left, and double-click returns to centre. Balance is applied after the lane's FX and before routing to the master or a direct pair. Centre preserves the original stereo signal; no crossfeed is added. Pan is saved in rack files and numbered presets; older racks default to centre. The optional pan attribute is backward-compatible with rack format 6.
- **Options > MIDI Learn** replaces the old header button; existing mappings and the learning/cancel/clear workflow are unchanged.
- Tap **Metronome** in the transport header to enable or disable the click. The button flashes at scheduled clicks. The adjacent **Click volume** slider sets an independent monitor level (default 35%). Internal mode runs even when transport is stopped, and follows the host transport when playing. External mode waits for incoming MIDI transport and follows its tempo and position; Stop or clock loss silences it.
- **Options > Metronome Settings** opens a separate window. Choose a numerator (1–32), denominator (1, 2, 4, 8, 16 or 32), and click division (whole through 32nd notes). Each bar restarts the click grid, including odd meters. The default downbeat is accented. WAV files can replace the click separately for the downbeat and each note division (mono/stereo, 8–192 kHz, up to five seconds); Default restores the built-in sound. Without a custom downbeat, a custom division sample also plays on the downbeat. Missing or unreadable files fall back to the built-in click; paths are retained for troubleshooting.
- The click has separate stereo balance and audio routing: **Follow master output** or any enabled complete physical stereo pair, even a pair reserved for Master or shared with instrument lanes. The click mixes directly into the selected hardware output after master FX and level, independently of lane mute/solo. Global **MASTER MUTE** still silences all hardware outputs. Explicit offline routes stay silent until the original device/pair returns or another is selected.
- Metronome settings (including volume and custom WAV paths) are application-wide, saved in metronome.xml. The enable button starts off on every application launch; WAV files are referenced, not embedded in racks. Long custom sounds may overlap, with a 24-voice limit to bound real-time work. Meter settings affect the click only, not the VST host's existing 4/4 playhead signature.

## Historical internal development builds

### 1.3.3: current instrument patch name

- Each loaded instrument tile has a fourth text line below its patch number, showing the current native program name when exposed by VST. Unnamed programs leave this line blank. Long names fit or elide on the button; hover for the full reported name. No text or patch name is fabricated by the host.
- The name refreshes on load, Prev/Next, selection from Patches, rack recall and periodic worker refresh (including editor or externally driven changes when the plug-in reports them). A named single program can appear as Patch 1/1 without enabling patch navigation. Names are queried on the worker message thread, with no extra calls on the audio processing thread. In-flight or failed patch changes do not display a stale name.
- Current program name and index use a consistent cross-process snapshot. The worker protocol is updated; rebuild/deploy both matching-version EXEs together. Rack files, presets and licensing workflow are unchanged.

### 1.3.2: licensing and build cleanup

- JUCE 7 ISC notice extraction now tolerates case and line wrapping, checks for the ISC grant, and preserves the original header comment. Identical comments are deduplicated. The build's AboutNotices CTest verifies all four actual local JUCE ISC module notices occur in both the generated About text and distribution text. Unknown headers require review; the build script will not package a failed test.
- A single `dist/THIRD_PARTY_LICENSES.txt` is shared by both installer editions. The build compares SHA-256 hashes of the independently generated x64/x86 license text before staging the common file; standalone packaging also verifies both generated files against the common payload. If they differ, resolve the SDK/options discrepancy rather than dropping notices. In-place upgrades remove the obsolete architecture-specific file.
- Renamed the local output-route flag to avoid the MSVC C4458 warning. No functional audio, rack format, or UI changes.

### 1.3.1: independent stats, ten presets, and master output selection

- Options now has separate **Show CPU Meter** and **Show Stats** toggles. Both preferences persist; older UI preferences migrate the CPU visibility from Show Stats. Stats and overload tracking continue even while hidden.
- Ten persistent rack preset slots are available. Save or clear using a right-click or long press on the numbered button; overwrites and clearing require confirmation. Existing slots 1-8 are retained. The dedicated Store preset button is removed.
- **Options > Round Tap Tempo** rounds tapped BPM to the nearest integer when checked. It defaults to off; the editable tempo field still accepts fractional BPM.
- The master lane is labelled **Master**, with a separate **Audio Output** dropdown. Automatic (default) uses the first complete enabled stereo pair. Select a different complete pair to reserve it for Master; pairs already assigned to direct instrument lanes cannot be selected. The former master pair is then available for direct routing. A manual selection that is no longer available stays silent, preserving its saved device/pair rather than falling back.
- Rack format 6 saves the master output selection alongside the existing direct lane assignments. Formats 2-5 remain readable and default to Automatic master routing. The global MASTER MUTE still silences all physical outputs, including direct lanes.

### 1.3.0: live interface and exclusive master output

- The Master bus exclusively reserves the first complete enabled stereo output pair. Its hardware pair is shown as a disabled "reserved for Master" entry in the lane **Audio Output** menu. Choose Master to send through master FX/level, or choose a different available stereo pair. Other direct lanes may share the same non-master pair. The audio engine independently enforces the reservation, including after changing audio devices or recalling older racks. A previously saved direct route that conflicts with Master displays **Reserved** and remains silent until the conflict is removed or the lane is explicitly rerouted; it is not silently redirected. Rack format 5 is unchanged.
- **MIDI Input** and **Audio Output** labels now sit above matching dropdowns. The instrument button transfers up to 18% of its former width (up to 160 logical pixels; minimum 90 pixels where space permits) to the lane volume fader. Patch/FX controls, mute/solo pads, meter layout and master fader retain their sizes.
- Master mute reads **MASTER MUTE** / **MASTER MUTED** and still acts as a global all-output safety latch.
- **Options > Show Stats** is checked by default, and toggles visibility of the audio driver/sample rate/buffer readout, CPU activity meter, and Drop/DSP counters. The preference is saved in per-user `ui.xml` (separately for x64/x86, as with existing preferences). Stats continue accumulating while hidden; Reset Stats works regardless of visibility. Operation/plug-in status and audio meters remain visible.
- The Options dropdown opens directly below its anchor. Tap Options again, tap outside the menu, or press Escape to dismiss it; an outside tap does not operate the obscured rack control. Use the menu entry **Full Screen (F11)** / **Exit Full Screen (F11)** or the keyboard shortcut. Menu entries retain large touch targets.
- Main rack text buttons no longer brighten merely because the pointer or keyboard focus remains on them. Pressed shading is momentary, while actual latched states (Mute, Solo, playback, active rack preset) retain their status colours/indicators. The logo remains static. Keyboard activation and menu arrow/Escape navigation remain available.
- Both Windows architectures and installer generation are preserved. Native Windows GUI/touch and multichannel playback need the checks in TESTING.md.

### 1.2.0: stereo hardware outputs, Patches, and clearing rack presets

- **Options > Audio / MIDI**: choose your audio driver/device and enable the stereo output pairs you need. The selector supports up to 512 output channels; the device decides which are available.
- Each lane has an **Audio Output** dropdown beside MIDI Input. Choose **Master** (default) or a direct numbered stereo pair (1-2, 3-4, etc.), with driver channel names when available. A direct lane keeps its instrument, lane FX, level, mute and solo but bypasses the master FX and master fader. It never also feeds the master bus. Multiple direct tracks may share a pair and sum before final clipping. As of 1.3.0 the master pair is reserved and cannot be used directly. Master Mute remains an all-output safety mute.
- The master uses the first complete enabled stereo pair, normally 1-2, shown below the Master FX label. A half-enabled pair cannot be selected and a mono-only output is not used. Both the compact active-channel callback layout and physical-indexed callback layout are handled, without treating sparse channel selections as consecutive physical outputs.
- Rack format 5 saves the selected direct pair and the audio device type/name (or Master). Previous formats 2-4 default to Master and retain their prior MIDI routing. If a saved direct pair or its device is unavailable, the lane is marked Offline and stays silent rather than redirecting to another pair. Re-enable the pair on the original device or explicitly choose another destination. Older hosts reject format 5.
- Native instrument program navigation now reads **Prev**, **Patches**, **Next**; the scrollable patch picker and rack header Presets remain separate.
- Right-click or press and hold a rack preset button to save the current rack or **Clear preset N**. Clearing is available only for occupied slots and requires explicit confirmation (Enter/Escape cancel). This removes that quick preset file, clears its saved/active marker, and leaves the currently loaded rack, audio processing, plug-ins and separately saved rack files unchanged. A failed deletion is reported.
- x64/x86 builds, installers, worker protocol and GPLv3 licensing remain unchanged apart from the release version. Test real multichannel ASIO and WASAPI devices before performance use.

### 1.1.0: per-lane MIDI input routing

The MIDI dropdown in each of the five lanes now offers:
- Omni - all enabled controllers on every channel.
- All controllers > Channel 1-16.
- A named MIDI input > Omni (all channels).
- A named MIDI input > Channel 1-16.

Enable the required MIDI ports in Options > Audio / MIDI. The menu shows currently connected ports, including disabled inputs (not selectable until enabled). Several lanes can share one controller, or different controllers can play independent lanes even when sending on the same channel. The compact dropdown shows its current device and channel; hover for the complete device name and routing status.

The host preserves MIDI source identity with a bounded timestamped input queue and unique runtime device tokens. Matching short MIDI messages go to the lane instrument and its insert effects; messages retain their original MIDI channel. Changing a lane's route clears stuck notes on that lane only. Disconnected or disabled devices preserve their saved assignment (marked unavailable), and do not silently switch to Omni. Re-enable or reselect the device if its Windows MIDI identifier changes. Global internal transport, external clock source selection (all enabled inputs), master input stream, and host MIDI-learn (channel/CC) semantics are unchanged. External clock messages still drive the single global transport; their raw MIDI events are forwarded according to device selection when external sync is enabled.

Rack format 4 saves each device identifier, display name and channel, including quick presets. Older format 2 and 3 rack files retain their channel settings and use all enabled controllers. Version 4 rack files require TouchRack 1.1.0 or later; older hosts reject them rather than accidentally ignoring the device filter. The worker ABI, GPLv3-only notice and installer workflow remain unchanged.

### 1.0.0: true fullscreen and Windows installers

- Options > Full Screen now enters JUCE's kiosk mode with the Windows title bar and resize frame removed. The window covers the entire monitor, including the taskbar area, and tells Explorer that it is fullscreen. It is intentionally not permanently always-on-top, so plug-in editors and normal system switching remain usable. Choose Options > Exit Full Screen (or F11 while the rack has keyboard focus) to restore the previous normal or maximized window state. Normal launches still start windowed.
- The x64 host supports 64-bit and 32-bit plug-ins and must be distributed together with its x86 bridge. The x86 binary can also run as a standalone host, supporting only 32-bit plug-ins, including on 32-bit Windows 10. Both builds can use an installed matching-bitness ASIO driver when built with ASIO enabled.
- The x86 host uses its own per-user TouchRack-x86 settings directory, preventing its scan results, device settings and quick presets from overwriting the x64 host's existing data. Complete rack files can still be opened manually in either edition if all their plug-ins are supported and installed. An x86 host rejects a rack with x64 plug-ins before disturbing the currently loaded rack.
- NSIS 3 installer recipes support both editions, in-place updates, Windows Apps entry/uninstall, Start menu shortcuts, and an optional desktop shortcut. Both editions can be installed side by side, and uninstall preserves the user's plug-ins, settings, presets and other files.
- The existing build includes the MSVC static runtime for TouchRack so the target PC does not need a separate Visual C++ runtime installation just to start the application. Third-party plug-ins can still have their own dependencies. All generated license notices are included in setup.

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
| TouchRack-0.6.5-x64-Setup.exe | x64 | x64 and x86 |
| TouchRack-0.6.5-x86-Setup.exe | x86 | x86 only |

The setup files require ordinary administrator approval for a machine-wide install. Only distribute the installer appropriate to the recipient; the x64 installer already includes the x86 worker. Plug-ins and ASIO drivers are not bundled. The installers and EXEs are unsigned by default; sign the release with your own code-signing certificate if desired. Before public distribution, review the actual SDK license elections and required branding/source obligations described in LICENSING_REVIEW.md. The installer includes notices, but that alone does not establish redistribution permission.

### 0.9.9: live header and rack preset shortcuts

- Panic now sits at the far upper right; Options is immediately to its left. Panic has a substantially wider, taller, bold red pad and a tooltip explaining its all-channel MIDI sustain-off, all-notes-off and all-sound-off messages. It does not stop transport.
- The tempo readout sits below a bold white Tempo heading in a separate outlined panel with a warm amber fader. The stacked readout leaves space for a long slider. Whole-number dragging and typed decimal BPM remain unchanged; the volume faders remain cyan.
- The rack preset bank, including Store preset, the bold white Presets heading and eight numbered buttons, has its own violet-framed panel.
- A regular tap/click recalls a saved rack; right-click or hold a numbered button for about 600 ms to open the **Save current rack as preset N** menu. Dragging away cancels the gesture, and releasing after a hold does not recall. Saving to an occupied preset requires explicit Overwrite confirmation (Enter or Escape cancels), including when using the existing Store preset menu. Cancel leaves the saved file intact.
- These operations use the existing full-rack snapshot, temporary-file replacement and recall code. Saving still temporarily pauses audio while plug-in states are captured; use between songs rather than during a sustained live passage. No rack format, SDK or worker protocol changes.

### 0.9.8: plug-in browser visibility and scan paths

- In any instrument or effect picker (including Master FX), select a plug-in and tap **Hide selected** to remove it from the normal results. Turn **Show Hidden: On** to include hidden entries, marked **[Hidden]**, in the same searchable list; select one and tap **Unhide selected** to restore it. Hidden entries may still be explicitly loaded while shown.
- Hidden status is global to TouchRack's plug-in catalog and survives restarting and rescanning. It is tracked separately for each plug-in identity, binary path and bitness. Hiding does not unload anything, delete plug-in files, or affect rack/preset recall. Moving a plug-in to another path may create a new identity.
- **Options > Plug-in Scan Paths** edits the actual scan roots: add folders, select and remove folders (including default locations), or restore the original Windows default locations (replaces the custom list). Edits are saved immediately; existing catalog results are retained until **Scan / refresh** in a plug-in picker. An already-running scan uses its original path snapshot; refresh again after it finishes to apply new paths. An empty path list is valid and a subsequent scan produces an empty index.
- The existing catalog is migrated in place; no rescan is necessary just to start using the visibility filter. Both preferences are saved in the existing per-user plugins.xml catalog. No rack format, audio routing, SDK or worker protocol changes.

### 0.9.7: Options menu, startup levels and JUCE splash

- Restores JUCE 7's own Made with JUCE splash screen via the enabled JUCE_DISPLAY_SPLASH_SCREEN build definition. It uses the standard framework artwork and behavior, not a substitute.
- Initial master and all five instrument gains are 90%. Previously saved values still recall verbatim (within the established 0–110% limits); the new default is also used when older or incomplete rack files omit a gain.
- The upper-right Options button opens a touchscreen-sized menu with Audio / MIDI, Full Screen (or Exit Full Screen), and Reset Stats. Panic remains a dedicated control beside it. The Options menu stays available during save or recall, but the Audio / MIDI entry is temporarily disabled for safety.
- Moving Reset Stats into Options frees additional width for the tempo fader. No rack-format, plugin communication, or other audio-engine changes.

### 0.9.6: attribution cleanup

- About uses a curated legal-notice section instead of embedding repository history, developer licensing summaries, all optional SDK license files, and filesystem paths. It retains the relevant trademark and JPEG attributions, the clean-room VST2 license conditions and disclaimers when VST2 is enabled, and the actual JUCE 7 ISC and FLAC/Vorbis notices collected from the supplied checkout. ASIO attribution appears only on an ASIO-enabled build.
- A separate generated THIRD_PARTY_LICENSES.txt is copied beside each executable and into dist by Build.ps1. It preserves the full discovered license documents for the linked JUCE modules and separately supplied ASIO SDK, including the actual VST3 license; this is a conservative release-review bundle, not an assertion that every document applies to every build. Keep it and the original bundled licenses/ directory with distributions. Source provenance is still documented separately in THIRD_PARTY_NOTICES.md.
- The About cleanup does not select or grant a JUCE, VST3 or ASIO license or change the underlying SDK versions. Before distributing, verify the applicable license election, any source-availability requirements, and any required splash screen, official compatibility logos and other branding. See LICENSING_REVIEW.md for the release checklist.
- All GUI features, audio/MIDI behavior and rack formats are unchanged.

### 0.9.5: Master Mute and header contrast

- A large Master Mute button at the far right of the master strip toggles the final audio output after master effects and gain. It changes to bright red and reads Master Muted when engaged; the output meter empties. Instrument lanes, MIDI, transport and master effects continue processing, and the master fader retains its setting and original throw.
- Master Mute is a live safety latch: it starts unmuted on launch and is intentionally independent of rack files, preset recall and MIDI-learn mappings. Changing presets cannot unexpectedly release an engaged master mute. Tap again to restore the previous output level.
- The upper control panel uses a slightly lighter slate-violet background than the instrument lanes. Other panel, dialog and control colours remain unchanged.

### 0.9.4: interface polish

- The TouchRack wordmark no longer changes appearance on hover, press, or keyboard focus. It still opens the About page on activation.
- Instrument navigation buttons consistently read Prev, Presets, and Next. The master effects title and dynamic effect-count button consistently read Master FX.
- The CPU meter's 90% warning threshold, audio engine, routing and all other controls are unchanged.

### 0.9.3: earlier CPU load warning

The CPU meter now turns red at 90% audio-callback load or higher, providing an earlier warning before the audio time budget is exhausted. Below 90% it remains magenta. The fixed width, 0–100% fill scale, uncapped numeric tooltip and audio engine are unchanged.

### 0.9.2: CPU activity meter

- The header shows a fixed-width horizontal CPU activity meter in magenta, separate from the lime audio peak meters. The fill runs from 0 to 100%; a red fill indicates the audio callback load has met or exceeded its time budget.
- Hover over the meter for the current numeric load with one decimal place. The tooltip reports overload percentages above 100% without clamping the value, and refreshes while hovered; when the audio device is stopped, it reports that no device is running.
- The displayed metric remains TouchRack's existing smoothed audio-callback load (percent of the audio buffer time budget), not system-wide CPU usage. The underlying measurement and audio engine are unchanged.
- Dropout and DSP-miss counts remain visible immediately beside the meter. The other controls, icons, About page and licensing remain unchanged.

### 0.9.1: Flexstyle attribution and Windows application icon

- The About credit now includes the clickable word Flexstyle (opens https://flexstylemusic.com in the default browser). The supplied Flexstyle box wordmark appears below the credit.
- The supplied TR square icon is embedded in the Windows executable resources through JUCE's large and small app-icon settings. Windows uses those resources for executable, ordinary shortcuts, and taskbar icons; old pinned shortcuts may need to be recreated if Windows caches the previous image. The icon is also assigned to the main window.
- The white TR artwork is placed on the existing dark TouchRack background for contrast against light Windows shell surfaces. Both icon sizes and the About artwork are build-local PNGs, with no runtime asset download.
- A notification-area icon appears only in the visible host process; click it to bring the rack window forward or restore it from minimised state. Closing TouchRack still exits normally and removes the notification-area icon. Scanner and worker processes do not create notification-area icons.
- No changes to rack data, audio, MIDI, bridge communication, third-party notices, or SDK configuration.

### 0.9.0: logo and About page

- The top-left heading is now the supplied transparent TouchRack wordmark; tap or click it to open About. The image is embedded in the executable and the subtitle stays in place.
- About displays the credit "This app dreamed up by Flexstyle.", application version, and a scrollable licensing and attribution section.
- The About text incorporates the existing third-party notices, the three full bundled clean-room SDK license texts, and standalone license/notice files discovered in the JUCE checkout and (if enabled) the separately supplied ASIO SDK. Non-text license documents are listed by source path rather than rendered. Additional notices in source headers and the applicable SDK licensing terms still apply. Review those before distributing builds.
- No changes to the audio engine, saved racks, plug-in bridging, or live controls. Both architecture targets remain supported.

### 0.8.0: live transport, continuous presets and precise tempo

- PLAY and STOP use large drawn triangle/square symbols, green and red respectively. No Unicode glyph encoding is required.
- CPU and device status are stacked in the header, leaving a longer tempo fader. Dragging or moving the fader selects whole BPM; type a decimal BPM in the separate field and press Enter or leave the field to apply it. External MIDI clock remains read-only.
- All five lane gains and the master gain now range from 0 to 110%. MIDI-learn mapping uses the same maximum, and older racks with gain above 110% are clamped on recall. The saved rack format remains unchanged.
- PRESETS opens a single scrollable list spanning the instrument's reported native programs. Drag the list with a finger, use the mouse wheel, or drag the scrollbar. Choose a row and press LOAD PRESET (or double-click/press Enter). This deliberate confirmation prevents accidentally changing sounds while scrolling.
- Internal IPC still transfers names in pages of 16, but the browser automatically fetches visible pages, caches names for the open list and shows the current program. No fixed UI page size or page navigation buttons remain. Queries can briefly interrupt the affected lane; unnamed entries use numbered labels. Other worker and audio routing behavior remains unchanged.

### 0.7.0: Flexstyle stage palette and long-throw faders

The live interface uses the supplied album artwork as palette inspiration: deep night navy, violet PREV/NEXT, electric-blue instrument tiles, cyan-teal FX, and magenta rack presets. Empty slots use darker shades of their own family; a bright outline marks the active rack preset and a small asterisk marks stored presets. Red mute and amber solo/alert indicators remain distinct.

The rack preset numbers are larger and bold. Lane faders have a substantially longer responsive horizontal area (36% of the space remaining after the existing MIDI and mute/solo pads) and a bright cyan rail with a large high-contrast handle. The master fader is similarly enlarged; the gain and output meters sit alongside the labels, leaving more height for the fader itself. Each lane label displays its current gain percentage; the master numeric input remains available. Ranges, MIDI mapping, audio processing, worker protocol and rack file format are unchanged.

### 0.6.2: UI text encoding fix

The PREV and NEXT tooltips now use an ASCII hyphen separator. Other hard-coded UI punctuation also uses ASCII, including catalog status, device/CPU status, progress messages and MIDI learn labels. Stored rack presets are marked with an asterisk instead of a bullet. Plug-in and preset names still use Unicode. The existing UTF-8 build flag is retained.

### 0.6.1: MSVC build hotfix

Preset page menu IDs have static storage duration so the asynchronous callback can use them without local captures. No feature, SDK or protocol changes from 0.6.0.

### 0.6.0: touch-friendly FX menus and native preset picker

- Each instrument and the master bus have one full-height FX button showing the number of populated inserts. Open it to manage all four ordered positions. Loaded positions have a submenu for editor, bypass, replace, remove, and moving left/right; empty positions open the existing effect catalog.
- The master FX menu also contains the whole-chain bypass/enable action; its button shows the bypass state.
- Larger PREV and NEXT pads flank a PRESETS button. Tap PRESETS to open a scrollable list of native program names, beginning at the current program. The current program is checked; select any entry directly by its native index. Blank names use numbered fallback labels. Proprietary internal browser lists are not available unless exposed through JUCE's VST program API.
- Names are requested asynchronously from the matching-bitness worker in pages of 16. Native name queries and program changes can temporarily interrupt the affected lane, depending on the plug-in; use these between phrases. The rest of the rack keeps running.
- The IPC protocol changed to carry preset name pages and direct selection. **Rebuild and deploy both executables together.** Saved racks remain format 3.

### 0.5.3: JUCE compatibility hotfix

Corrects the argument order of the custom text-button renderer to match JUCE 7.0.12 (Graphics first, TextButton second). The 0.5.2 UI improvements and UTF-8 build flag are retained.

### 0.5.2: cleaner plug-in tiles

Loaded instruments display the plug-in name, bitness and status, and native preset position on independent lines. Instrument, insert and master FX names fit within their own single line; hover over a tile to see its full label. MSVC now compiles C++ source as UTF-8. Audio routing, worker protocol, SDK compatibility and native preset navigation are unchanged from 0.5.1.

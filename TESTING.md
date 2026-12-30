# Initial Windows acceptance checklist

Use local copies of licensed test plug-ins. Record the exact driver, JUCE version, plug-in, architecture, sample rate and buffer size for failures.

## 0.6.6 acceptance

- [ ] Run Build.ps1 with the same SDK settings as the successful 0.6.5 (formerly 1.4.0) build. Confirm version 0.6.6, no C4244 in Metronome, both Windows architectures build, and all 14 CTest entries pass with VST2 enabled (13 with -NoVst2).
- [ ] Confirm Performance and Protocol appear in both test lists. The Protocol target compiles the IPC ABI static assertions; Performance exercises transport, clock loss, MIDI CC conversion and shared layout.
- [ ] Confirm test failures remain detectable in Release builds: all runtime TR_TEST_CHECK checks evaluate independently of NDEBUG. In a disposable copy, introduce an intentionally false check and verify that CTest returns a nonzero status; revert before proceeding.
- [ ] Build both installers and verify executable/installer metadata is 0.6.6 and common licensing payload verification still succeeds.
- [ ] Continue the 0.6.5 live audio and UI checks below; no audio-processing behavior was changed.

## 0.6.5 acceptance

- [ ] Build both Windows architectures via Build.ps1; confirm the version is 0.6.5 and all CTest tests, including Metronome, pass. Deploy both matching architecture binaries.
- [ ] Pan a stereo instrument left, centre and right through master and direct output routes. The opposite channel should attenuate, with unity at centre. Confirm meter reflects post-pan/post-gain signal, double-click centres, and rack/preset save and recall restore pan. Load a 1.3.3 rack and confirm centre. Check all controls at 100%/125%/150% scaling and minimum window dimensions.
- [ ] Open Options > MIDI Learn; map, cancel and clear existing CC targets. Verify the old header location contains a metronome toggle and independent click-volume control.
- [ ] Toggle click on with transport stopped, change tempo, Play/Stop, switch to external MIDI clock and exercise Start/Continue/Stop/SPP and loss of clock. Compare audible pulses and button flashes at slow and fast tempos, noting display refresh limits. Test 4/4 quarter, 7/8 quarter, 6/8 eighth, and 5/4 sixteenth. Confirm no duplicate/missing ticks at block boundaries and change meter/tempo live.
- [ ] Test all seven WAV assignments with mono/stereo samples and different rates, built-in restoration, invalid/oversized files and missing paths after restart. Verify the selected division uses its sound and the downbeat override takes precedence. Restart and verify volume, pan, meter, routing, paths persist and enable defaults off.
- [ ] Select every available hardware stereo pair including master-reserved and direct-lane pairs; verify click is independently attenuated/panned, does not pass through master FX or use lane mutes/solos, and is silenced by Master Mute. Disable selected pair and switch devices; verify no unintended fallback. Follow master output should track master route changes.
- [ ] Test under real ASIO/WASAPI load at multiple sample rates and buffer sizes, including x86, and compare dropouts/worker misses against 1.3.3.

## Historical internal build acceptance checks

The identifiers below refer to previous internal builds, before the 0.6.5 numbering reset. Use current acceptance checks above where requirements differ.

## 1.3.3 acceptance

- [ ] Build and deploy matching x64/x86 executables. Load a 32-bit and 64-bit instrument with named VST programs. Verify the four lines: plug-in title, bitness/status, patch position, patch name. Check Prev/Next, Patches browser selection and rack recall; the name must match the reported patch position after changes.
- [ ] Select an unnamed patch after a named one; verify the fourth line is blank with no stale name. Test empty/unavailable instruments, zero/single-program plug-ins, editor-driven changes and external MIDI program changes if exposed by the plug-in.
- [ ] Check long, Unicode and multiline program names at minimum window size and 100%/125%/150% scaling; names must fit on one line and full reported names should be visible by hover. Verify menus, mute/solo, volume sliders and audio remain usable.
- [ ] Exercise rapid switches and reopen the Patches browser. Verify no mismatched name/number, stale name after unloading, or disruption of the paged browser. Monitor ASIO drops/CPU during performance; periodic metadata queries must not cause audible dropouts on supported plug-ins.

## 1.3.2 acceptance

- [ ] Configure and build x64 and x86 with JUCE 7.0.12; verify no ISC-header warnings and no C4458 warning for the output route flag. Confirm AboutNotices passes alongside the existing CTest suite on both architectures.
- [ ] Open the About page and compare the original JUCE 7 ISC copyright/permission/disclaimer text to the actual local headers. Verify it is also in the common THIRD_PARTY_LICENSES.txt. The GPLv3 notice remains first.
- [ ] Build both installers with ASIO and VST2 enabled, then repeat with disabled optional features. Verify each installed edition contains the same single THIRD_PARTY_LICENSES.txt and the separate original license files. Verify the file hashes against dist/THIRD_PARTY_LICENSES.txt. Upgrade a 1.3.1 install and check the old THIRD_PARTY_LICENSES-x86.txt is removed.
- [ ] In a disposable build, change one generated architecture's notice file and rerun Build-Installers.ps1; it must refuse to package. Restore by rebuilding. Test an incomplete/unrecognized ISC header against the regression script and ensure missing notice verification fails.
- [ ] Confirm the installer reports version 1.3.2, and the prior 1.3.1 master output and preset behavior remains unchanged.

## 1.3.1 acceptance

- [ ] Independently toggle Show Stats and Show CPU Meter in Options; verify all four visibility combinations, checkmarks, persistence after restart, overload colour and hover percentage. Check layout at minimum window width and fullscreen.
- [ ] Confirm all ten preset buttons, including the full 10 label, are accessible with touch and mouse. Verify existing slots 1-8 are retained; save, recall, overwrite/cancel and clear/cancel slots 9 and 10 by right-click or long press. Confirm no dedicated Store preset button remains.
- [ ] Tap at non-integral BPM with Round Tap Tempo disabled, then enabled. Verify interpolation produces a whole BPM when enabled, typed decimals remain accepted, and the option persists.
- [ ] With three stereo pairs enabled, choose a different master pair. Confirm actual stereo output, reservation in every lane dropdown, and that the former master pair becomes available. Assign that pair to a direct lane and confirm it cannot then be selected for Master. Test Automatic; disable/re-enable a selected pair and test switching devices. Verify an unavailable explicit master route stays silent and resumes when the device/pair returns.
- [ ] Save/recall format 6 rack files and numbered presets with explicit and automatic master output selections; older format 2-5 files must default to Automatic. Verify Master Mute silences every output. Repeat on x64 and x86.

Older acceptance sections below describe historical behavior; use the updated requirements above where they differ.

## 1.3.0 live interface and master reservation acceptance

- [ ] With stereo pairs 1-2, 3-4 and 5-6 enabled, verify Master uses 1-2. On every lane, the direct 1-2 choice must be disabled/marked reserved. Select Master or another pair and verify the actual audio follows that choice without leakage. When only 1-2 is enabled, Master should be the only selectable route.
- [ ] Recall a format 5 preset from 1.2.0 containing a direct 1-2 route. The lane should show Reserved, remain silent and preserve its assigned pair. Route explicitly to Master or 3-4 and verify normal playback resumes. Change enabled outputs so that 3-4 becomes the master pair: any saved direct 3-4 lane should become Reserved and never play on the master hardware pair. Re-enable 1-2 and confirm the still-assigned 3-4 route works again. Test device changes and stale menu selections; Master Mute must still silence every output.
- [ ] At 100%, 125%, 150% scaling and at the minimum width, 1280x860, 1920x1080 and fullscreen, verify MIDI Input and Audio Output labels are separate from their matching adjacent dropdowns. Confirm the instrument buttons are narrower and volume faders longer, with unchanged FX/Patches/Mute/Solo targets. Confirm MASTER MUTE and MASTER MUTED fit.
- [ ] Open Options; Show Stats is checked on a fresh install. Tap it and verify driver/buffer text, CPU meter and Drop/DSP text disappear, not operation status or audio meters. Reopen the menu; the checkmark is absent. Re-enable stats; values accumulated while hidden should appear. Reset Stats with stats hidden, then show stats. Restart and ensure the visibility preference persists.
- [ ] Tap Options twice (mouse and actual touchscreen); it must open then close without reopening, triggering a menu item, or operating another rack button. Repeat rapidly. Tap outside the dropdown, verify it closes without triggering a lane control, and press Escape to close. Verify arrow keys select menu rows and Return activates the focused item. Verify Full Screen (F11), Exit Full Screen (F11), and the F11 key with menu open/closed.
- [ ] Press, release and leave the pointer over every main-rack action button, especially Prev/Next, Patches, instrument, FX, Options, Panic and rack presets. Pressed shading must disappear on release without another click. Repeat with touch, drag outside and release, disabled controls, menu cancellation, and long-press preset gestures. Confirm genuine active states (MUTE, SOLO, MASTER MUTED, playback, current rack preset outline) still distinguish their state and do not use the transient press shade.
- [ ] Run the same checks on x86 and x64 builds. Confirm rack format 5 and built installer versions remain correct.

## 1.2.0 stereo routing and preset clear acceptance

- [ ] On a multichannel ASIO interface, enable outputs 1-2, 3-4, 5-6 in Options > Audio / MIDI. Confirm the lane Output dropdown shows only complete enabled pairs and driver channel names. Test both x64 and x86 builds; test WASAPI when the device exposes multiple outputs.
- [ ] Assign one lane to Master, another to 3-4, another to 5-6. Play distinguishable instruments and verify stereo separation and no duplicate signal on the master output. Set master FX to a clearly audible effect and change master gain; only Master lanes change. Verify lane FX, gain, mute and solo still behave identically for direct and Master lanes.
- [ ] Put two direct lanes on the same non-master pair (e.g. 3-4): verify summing (no overwriting or intermediate hard clipping), preserved L/R and intentional master effects bypass for direct lanes. The master physical pair is reserved as of 1.3.0. Verify Master Mute silences every physical output including direct lanes, and stays engaged across recall.
- [ ] Enable a sparse selection (e.g. 1-2 and 5-6 but not 3-4); select 5-6 and verify actual physical outputs 5 and 6, not 3 and 4. Disable one half of a selected pair if the driver permits; verify no mono fall-back or leakage, Offline status, and that reenabling both halves restores routing. Verify master uses the first complete enabled pair, or remains silent if there is none.
- [ ] Change audio devices and then return to the original. Direct assignments should stay offline until the saved device/pair is reenabled or a new route chosen. Change sample rate and buffer size and verify routing survives restart and settings persistence. Save/recall format 5 racks and quick presets, including disconnected direct pairs. Recall formats 2-4 and verify all lanes default to Master. Reject invalid format 5 output routes without changing the active rack.
- [ ] At 100%, 125%, 150% DPI in minimum size, typical window and fullscreen, verify Output dropdown readability, large mute/solo buttons, long faders, scrollable patch browser and menu usability. All five instrument pickers read Patches; top header remains Presets.
- [ ] Right-click and long-press an occupied quick preset. Verify Clear preset N and Save current rack as preset N appear. Cancel clear via Cancel, Enter and Escape; confirm file and current rack remain intact. Confirm Clear; verify the file/asterisk/active selection disappear but the live rack still plays, including if the cleared slot was active. Restart and confirm slot remains empty; save into it again. Verify Clear is disabled on empty slots. Simulate deletion failure and check the saved marker remains and a warning is shown. Verify neither a long-press nor releasing after the menu triggers a recall.

## 1.1.0 MIDI routing acceptance

- [ ] Enable two physical MIDI controllers with distinct Windows input identifiers in Options > Audio / MIDI. Pick all controllers/all channels, all controllers/channel 1, controller A/all channels, and controller A/channel 1 on four lanes; test controller A and B on channels 1 and 2. Include note on/off, sustain and unmapped CC, pitch bend, channel aftertouch and program changes.
- [ ] Assign different devices to two lanes on the same MIDI channel. Verify no cross-triggering, and that lane FX receive the matching MIDI messages.
- [ ] Change routing while sustaining a note; verify only the changed lane is cleared. Disable or disconnect a port while playing; verify affected lanes clear and their selection remains unavailable, without silently switching to Omni. Reconnect/re-enable and verify routing resumes if the same identifier is reported.
- [ ] Save complete rack and quick presets with different device/channel assignments; restart and recall. Verify a missing controller remains unavailable. Recall format 2 and 3 files and verify former channel filters apply to all enabled inputs.
- [ ] Test overlapping device names, different Windows scaling, nested menus with touch, and tooltips for long names. Verify MIDI Learn and global transport behave as before; internal transport remains global and external timing follows the selected MIDI mode. Test x86 and x64 editions.
- [ ] Stress multiple high-rate MIDI sources, dense note-offs and disconnect/reconnect; verify no stuck notes, queue overflow signals panic/dropout, and low-latency ASIO operation remains stable.

## GPLv3 notice

- [ ] Open About in both host editions; the licensing panel starts with the exact copyright and GPLv3-only notice from LICENSE_NOTICE.txt, followed by the existing third-party attributions.
- [ ] Build the portable binaries and both installers; verify COPYING and LICENSE_NOTICE.txt are present alongside the installed executable, and that Windows setup metadata reports the 2027 copyright. Uninstall and verify application-owned license files are removed.
- [ ] Verify actual linked dependencies and corresponding-source obligations before distributing binaries publicly.

## 1.0.0 fullscreen and installer acceptance

- [ ] Windowed, maximized and restored states: enter Options > Full Screen and verify every monitor pixel is covered with no Windows title bar, border, resize grip or taskbar. Exit via Options and F11; confirm previous size, position, and maximized state return. Repeat on secondary monitors with negative desktop coordinates, 100/125/150% DPI and taskbars on different edges.
- [ ] Open instrument and effect editors, Options dialogs, and preset menus in fullscreen. Verify editors remain above the rack as appropriate and that Windows Alt+Tab and ordinary app switching continue to work. Exit or close TouchRack while fullscreen; taskbar should remain normal.
- [ ] Build both configurations and installers with Build.ps1 -Installers. Confirm correct file version, PE machine type, both Setup.exe files, and all license texts. Run packaging again without compilation via Build-Installers.ps1.
- [ ] On a clean supported x64 Windows PC without Visual Studio, install x64 edition. Launch Start menu shortcut, scan and load one x64 and one x86 instrument/effect, verify editor/audio/MIDI and matching 64-bit ASIO driver. Verify optional Desktop icon and Apps uninstall entry.
- [ ] On a clean 32-bit Windows 10 PC or VM, install x86 edition, launch Start menu shortcut, scan/load x86 VST2/VST3, verify MIDI/audio, and test 32-bit ASIO if built/enabled and available. On x64 Windows also test x86 edition with its separate profile. x64 installer should refuse 32-bit Windows.
- [ ] On x64 Windows, install both editions separately; verify x86 catalog/presets/device settings do not overwrite x64's, and that x86 rejects an x64-only rack without modifying its current rack. Confirm installers refuse installation into the other edition's directory.
- [ ] Upgrade using each installer, close any running instance before replacing files, verify all user data remains. Attempt upgrade/uninstall while EXE is running and verify installer stops without overwriting/removing executables.
- [ ] Uninstall each edition independently, verify its Apps entry and shortcuts are removed, other edition and user presets/plug-ins/settings remain. Reinstall and verify preset recall. Test in a clean VM with the Windows installer security dialog; packages are unsigned unless separately signed.
- [ ] Review distribution permissions and required notices/branding from actual JUCE, VST3 and ASIO SDK licenses prior to public release.

## 0.9.9 live header and preset gestures

- [ ] Build both architectures. At 100%, 125% and 150% Windows scaling and minimum window size, check far-right Panic, adjacent Options, readable Tempo and Presets headings, panel outlines, and eight accessible preset buttons. Check fullscreen as well.
- [ ] Hover Panic and verify the tooltip; trigger with a stuck/sustained MIDI note and confirm all-channel panic messages without stopping the transport.
- [ ] Verify the amber tempo track and readout are distinct from the cyan lane/master volume controls, whole-BPM dragging works across the full range, and typing decimal BPM still works.
- [ ] Short click/tap a saved rack; verify exactly one recall. Right-click a saved or empty preset to open the save menu without recall. Dismiss without modifying rack or file.
- [ ] Hold a saved or empty preset with a mouse and real touchscreen for about 600 ms; verify the menu and that release does not recall or save. Test short taps, moving away before the hold, dismissing the menu, and subsequent normal taps.
- [ ] Save into an empty slot; verify its marker and recall. Choose Save on an occupied slot and cancel confirmation; verify the original file remains unchanged. Repeat and approve overwrite; verify the correct updated rack recalls.
- [ ] Repeat occupied-slot confirmation via Store preset. Confirm busy/disabled preset buttons do not open a menu, and failed snapshots preserve the previous file.

## 0.9.8 plug-in catalog and path editor

- [ ] Upgrade from 0.9.7 with an existing catalog and custom scan folder; verify all prior entries and folders remain.
- [ ] Hide a selected instrument; verify it disappears immediately. Enable Show Hidden, search for the instrument, verify the [Hidden] marker, unhide it and confirm it returns with the filter off.
- [ ] Repeat for lane FX and Master FX; confirm hiding does not interrupt a loaded instance or prevent rack recall. Verify x86 and x64 entries for the same plug-in are independent.
- [ ] Hide an entry, restart and rescan; verify visibility is retained. Remove and later re-add its scan root, rescan, and verify the hidden entry remains hidden.
- [ ] Open Options > Plug-in Scan Paths. Add a directory, attempt to add it twice, remove a standard default and a custom path, then restart. Confirm duplicate paths are not added and removed defaults do not reappear.
- [ ] Remove all paths, restart, verify the list stays empty; scan and confirm the index empties. Restore defaults and rescan. Confirm only the configured folders are searched.
- [ ] Modify paths during a running scan, wait for completion, then rescan. Verify that the next scan uses the saved changes; cancel a scan and confirm the previous index remains.
- [ ] Verify touchscreen scrolling, button selection, Show Hidden toggling, search, and error handling for an unwritable per-user catalog on Windows.

## General acceptance

- [ ] Build x64 and Win32 with Build.ps1; confirm both executable files exist.
- [ ] Launch host on Windows 11 at 100%, 125%, 150% scaling; confirm all five lanes, a single FX button each, device selector and full screen are visible and touchable.
- [ ] Select a real 64-bit ASIO device, sample rate and 512-sample buffer; verify the device opens and selected MIDI controller is enabled.
- [ ] Load one 64-bit VST3 instrument; verify note on/off, velocity, pitch bend, CC and stereo output.
- [ ] Load a 32-bit VST2 instrument (VST2-enabled build) and 64-bit effect on the same lane. Verify both editor windows and output. Reverse bitness with a 64-bit instrument and 32-bit effect.
- [ ] Load x86 VST3 if available, and verify architecture detection on old DLLs and folder bundles.
- [ ] Load all five instruments, assign separate MIDI channels, then Omni; verify channel filtering, layering, gain, meter, mute/solo and master.
- [ ] Load two effects with unmistakable processing; reorder, bypass and remove, confirming the signal chain changes.
- [ ] Test sustained notes with Panic, channel changes and controller unplug/replug.
- [ ] Change sample rate and buffer size while rack is loaded; verify ready status returns.
- [ ] Try wrong architecture, wrong category, missing worker executable, unsupported DLL and intentionally crashing test plug-in. Host should remain open; failed instrument silent and failed FX dry.
- [ ] Compare 512/256/128/64-sample buffers; record glitching and worker overload status. Measure physical round-trip latency if necessary.
- [ ] Close host and verify worker processes terminate in Task Manager. Repeat after a worker failure.
- [ ] Check plug-in authorization dialogs and native editor touch behavior.

A late DSP block is discarded and may recover on a subsequent callback. A hung worker is quarantined rather than recovered seamlessly. Reload the affected plug-in and/or increase the buffer. Treat first builds as development previews until these checks pass on your equipment.

## 0.2.0 additions

- [ ] Start fresh with no catalog; verify background scan is responsive, categories, bitness, actual vendor names, search, custom folders and manual file browsing.
- [ ] Test a hanging/invalid plug-in and cancel scan. Confirm the scanner continues or cancels and retains previous index. Restart to confirm cached results.
- [ ] Save a named rack with mixed-bitness plug-ins, multiple effects, altered vendor settings, bypasses, gain, mute/solo, MIDI channels, tempo and MIDI mappings. Close the app and reopen the rack. Confirm exact sound, configuration and ordering.
- [ ] Save and recall a plug-in with a zero-length state and a large state chunk. Verify failed saves leave the previous rack unchanged.
- [ ] Populate several quick preset buttons, restart, and recall by one tap. Play current rack during staging, then verify switch and old workers exit. Remove a required plug-in and verify recall failure retains the old rack.
- [ ] Verify two different plug-ins from a single shell module select/restore the specific indexed identity.
- [ ] Learn master, instrument levels, mute, solo and tempo from channel-specific MIDI CC. Confirm matching CCs are consumed, unbound CCs reach plug-ins and mappings recall correctly. Clear mappings and verify.
- [ ] Compare arpeggiators or tempo-synced delays at different internal BPMs; verify tap tempo, play/stop and host position reset.
- [ ] Send external MIDI clock at several BPMs, Start/Stop/Continue and song position pointer. Confirm displayed tempo, phase and lock loss on unplug. Internal and external clock handling should be tested with a DAW or hardware sequencer.
- [ ] Stress all lanes with a demanding plug-in and small buffer. Confirm CPU, Drop and DSP statistics respond, late workers recover when possible, and hung workers are quarantined. Confirm Reset stats.
- [ ] Test the top toolbar, eight preset buttons, rack browser, learn popup, device selector, full screen and plug-in editors at scaling settings and smaller landscape resolutions.
- [ ] Restart and verify global audio/MIDI device preferences survive.

## 0.3.0 master bus and touch controls

- [ ] Confirm each lane has distinct full-height MUTE and SOLO pads at 1000×670, 1280×800/860 logical pixels and fullscreen. Test touch targets, active colors, the MUTED label, and multiple solos at common Windows display scaling settings.
- [ ] Load two instruments, with one or both playing; test that mute overrides solo, multiple solo lanes are audible, and clearing all solos restores every non-muted lane.
- [ ] Load a compressor or EQ into master FX 1; confirm that it processes the summed output of all five lanes assigned to Master, including changes to lane gain/mute/solo. Verify a master limiter receives pre-fader floating-point headroom.
- [ ] Load multiple master effects (including both bitnesses where built), verify order, per-insert bypass, removal/reordering, editor opening and global FX bypass. Verify tail behavior with muted lanes and that master output controls the final post-FX level.
- [ ] Verify master output meter, clipping indication, stereo and mono output, clock synchronization and unconsumed MIDI sent once per master insert. Test low-latency performance and fail-open behavior with a slow/missing master insert.
- [ ] Save and recall populated master inserts with distinct states, reorder/bypass settings and global bypass; test quick preset recall including master bus. Confirm missing master plug-in on recall leaves previous rack intact.
- [ ] Recall a version 2 rack; verify five lanes load and master chain is empty/enabled; save as version 3 and recall. Confirm both builds are rebuilt together.

## 0.4.0 clean-room VST2 SDK migration

- Run Build.ps1 with -NoAsio on a clean Windows build tree; both x64 and Win32 must build with VST2 enabled, without a Steinberg VST2 SDK. The script runs the VST2 ABI test for each architecture via CTest.
- Build again with -AsioSdk and verify that only x64 opens the audio driver; both workers still host VST2 and VST3.
- Scan one known VST2 instrument and effect of each bitness, then open their editors, send MIDI, exercise automation-independent native controls, bypass, recall state, and verify clock/tempo and master insert processing.
- Build with -NoVst2 and confirm that VST3 works and .dll files are rejected with an accurate message.
- Confirm dist contains both executables, THIRD_PARTY_NOTICES.md and all license files.

## 0.4.1 Windows build fixes

- Confirm all three JUCE Rectangle type uses are qualified.
- Build x64 against ASIO SDK headers using ASIOInt32; repeat with older long-based headers if available. Confirm the original JUCE checkout is unchanged.
- Build Win32 worker; ASIO compatibility must not activate for it.
- Build with -NoAsio and verify no ASIO module copy is needed.
- Run ABI tests and verify a real ASIO driver and MIDI instrument before live use.

## 0.4.2 ASIO callback type regression

- Build x64 against the newer ASIOInt32 SDK. Check that bufferSwitch, bufferSwitchTimeInfo and asioMessage callback assignments compile. Check the same in the old SDK if available.
- The prior 0.4.1 build-local JUCE integer compatibility patch remains active.
- Open an ASIO device, change its buffer size, and verify actual audio/MIDI playback and ASIO reset notifications.

## 0.5.1 editor focus and native program navigation

- Deploy matching x64 and x86 binaries. Open and close VSTi editors of both bitnesses; reopening should raise them over the rack.
- Load a VST2 instrument exposing multiple programs and a VST3 instrument exposing a program-change parameter/list. Verify NEXT/PREV follows the plug-in's current program, including wraparound at both ends. Rapid alternating taps must retain their order.
- Verify native changes work while muted, bypassed or using Omni, and do not generate a MIDI CC or Program Change. Check effects/master MIDI monitors.
- Load an instrument that exposes zero/one programs: both pads should be disabled. Use its editor's proprietary browser instead.
- Change a program through a visible editor and verify the displayed host program updates. Try saving a rack immediately after requesting a preset; incomplete changes must prevent the save, then retry once the request finishes. Recall old rack format 3 with legacy CC attributes; those attributes should be ignored.
- While a slow program loads, other lanes should continue processing; the affected instrument is briefly silent. Verify reload recovers a stuck worker.
- Programs test checks native API calls with a mock processor, wraparound, invalid/unknown indices, unsupported program lists, queue order/capacity, and IPC structure static assertions.

## 0.5.2 plug-in tile readability

- [ ] Load Tone2FireBird (x86) and confirm name, "32-bit | Ready" and "Preset 14/128" (or current native preset) occupy separate lines, without mojibake or orphan separators.
- [ ] Verify long names and status messages fit inside their tiles or elide on one line; hover for the full label.
- [ ] Confirm 64-bit instruments, effects and master effects show their correct bitness, loading/ready/bypassed/error states, and that effects have no preset row.
- [ ] Step native presets and verify switching, rejected requests and preset position; verify a plug-in with no accessible programs has no misleading preset count.
- [ ] Check at 100%, 125%, 150% Windows scaling, minimum window size and fullscreen; verify MUTE/SOLO and preset navigation controls remain unchanged.

## 0.6.0 consolidated FX and named presets

- [ ] Build both x64 and Win32 and deploy together. Confirm an old worker cannot attach to the new IPC layout.
- [ ] At 1000x670 and 1280x860 logical pixels, fullscreen and all supported DPI scales, confirm each lane has one FX button, comfortably sized PREV / PRESETS / NEXT buttons, and unchanged MUTE/SOLO pads.
- [ ] Open all six FX menus; load effects into empty positions, open editors, enable/bypass, reorder, replace and remove. Verify loaded count and status. Toggle master whole-chain bypass from its menu and confirm the amber indicator. Save/recall all positions and bypass settings.
- [ ] Open PRESETS for a 32-bit VST2 instrument (e.g. Tone2FireBird) and 64-bit VST2/VST3 instrument with exposed programs. Verify actual names, current checkmark, page navigation, numbered fallback for empty names, and direct selection followed by wraparound PREV/NEXT.
- [ ] Verify first and last partial pages, duplicate names, current program changed in the editor, zero/one program and proprietary browser-only instruments. Confirm no MIDI CC or Program Change is generated.
- [ ] Open a preset list while other lanes play; verify affected-lane interruption is bounded and the rest of the rack remains active. Test slow/hung name retrieval, cancellation of menu, replacing/removing the instrument, saving/recalling the rack and retrying.

## 0.6.2 UI encoding regression

- [ ] Hover over PREV and NEXT with and without multiple host-accessible programs. Confirm plain ASCII separators, no garbled glyphs, and correct program counts.
- [ ] Verify catalog, device and CPU status, progress text, MIDI learn menu and saved rack preset asterisks remain legible. Confirm non-ASCII names reported by plug-ins are still displayed correctly.

## 0.7.0 live palette and fader controls

- [ ] At 100%, 125% and 150% Windows scaling, minimum window size and full screen, check that PREV/NEXT match violet, blue instrument tiles and teal FX remain distinguishable in empty/loaded/failed/bypassed states, and magenta rack preset numbers are large and legible.
- [ ] Store a rack, recall it, and verify the asterisk, active outline and contrasting active shade; verify disabled colors and all touch targets.
- [ ] Drag all five lane faders and master fader with mouse and finger. Verify endpoints, continuous response, gain percentage, master numeric entry, MIDI learn and recall. Confirm MUTE/SOLO remain full height, and meters do not intercept touches.
- [ ] Verify layout at narrow content widths (960/1000 px), default (1280 px) and wide (1920+ px). The portable LiveLayout test checks width sums, minimum control sizes and longer fader allocation.

## 0.8.0 transport, tempo, volume limit and preset browser

- [ ] Check visible green PLAY triangle/red STOP square, correct transport action, and disabled state under external sync.
- [ ] Drag the tempo slider; verify integer BPM including endpoints. Enter 123.456 and verify precise value is retained until the slider is moved; test Enter, focus loss, Escape, invalid entry and external clock. Confirm tap tempo, MIDI learn and saved tempo remain functional.
- [ ] Verify every gain fader bottoms at 0 and tops at 110%; test MIDI learn max, 110% master numerical entry and loading an older rack saved above 110%.
- [ ] Open a 128-program instrument; scroll from the first to last program using finger drag, scrollbar and mouse wheel. Verify lazy-loaded names, current marker, selection by Load/Enter/double-click, closing during name retrieval and replacement of a worker. Verify dragging does not apply a preset.


## 0.9.0 logo and About checks (Windows GUI)

- At normal and 125%/150% display scaling, check the wordmark is sharp, proportional, and not clipped. The subtitle should remain below it.
- Tap the wordmark (including its transparent margin), click it with a mouse, and focus it with Tab/activate it with Space. Verify the About dialog opens, the exact Flexstyle credit is visible, and the version is 0.9.0.
- Scroll the licensing text to the end; verify all three bundled license texts and JUCE checkout notices are present. With ASIO enabled, check its standalone notice files are represented, and check source paths for any non-text documents.
- Verify Close, Escape and the window close control dismiss About, and reopen repeatedly without duplicate windows. Try opening About during playback: the audio engine should continue running.
- Verify the logo and About text work when running a copied executable pair without its sidecar files. Keep the distributed license files alongside the release as required; the test simply confirms the UI is self-contained.

## 0.9.1 branding and Windows shell checks

- Build both architectures; check that the x64 host and x86 worker executable have the TR icon in Windows Explorer. Create a new shortcut to the host and check its inherited icon; verify the taskbar and normal native title bar icons.
- Start the host and check the TR notification-area icon (expand the hidden-icons area if necessary). Minimise the host, then left-click the tray icon to restore it. Verify clicking the icon does not pause audio or hide the rack.
- Scan plugins and load an x86 plugin. There must be no additional notification-area icon for scan or worker processes. Close the host and verify its tray icon disappears.
- Open About. The full credit should read "This app dreamed up by Flexstyle." The word Flexstyle should be visibly linked and open https://flexstylemusic.com in the default browser. Verify the Flexstyle logo displays beneath the credit and the version shows 0.9.1.
- Check About at 100%, 125%, and 150% display scaling, including minimum dialog size; ensure the link can be tapped, the logo stays proportional, and the full license list is still scrollable. Test the link while audio is running.

## 0.9.2 CPU activity meter checks

- Start audio and play an instrument. Confirm the CPU meter reacts to load without changing width or moving the dropout/DSP counts; the audio meters stay lime.
- Hover over the CPU label or bar for at least 700 ms. Confirm a numerical percentage with one decimal appears and updates while hovering without repeated resets or garbled characters. The metric is audio callback load, not Windows Task Manager CPU usage.
- In 0.9.3 the meter changes to red at 90% or higher and reaches full width at 100%. Below 90% it remains magenta. The tooltip should still show the measured value even above 100%. The bar must not overflow its frame.
- Stop or disconnect the audio device; confirm the CPU bar empties and the tooltip reports that no audio device is running. Restore audio and check recovery.
- Resize the window and test 100%, 125% and 150% display scaling. The meter maintains its 174 logical-pixel footprint, stays clear of the three header buttons, and leaves room for dropout and DSP counters.

## 0.9.4 UI polish checks

- Hover on the TouchRack wordmark, press and hold it, and focus it using Tab. The image must remain visually unchanged in every state. Release or activate it and verify About still opens.
- Confirm all five lanes display Prev, Patches, and Next with the requested casing, including when an instrument loads, is removed, or is replaced.
- Confirm the master bus title and Master FX count button retain the requested casing as effects are added, removed, and bypassed.
- Check the application and About page report 0.9.4.

## 0.9.5 Master Mute and header checks

- Play a sustained instrument through a master effect with a long tail. Toggle Master Mute; the actual output and master output meter should go silent, while instrument peak meters, MIDI, tempo and plugin processing continue. Unmute and verify the fader setting and original level remain unchanged.
- Verify the button's bright-red Master Muted state, then the dark inactive Master Mute state. Try mono and stereo outputs, bypassed master effects, and multiple instrument lanes.
- While muted, recall a rack or preset; the mute must remain engaged until deliberately released. Save/recall does not store the live safety latch. Restart TouchRack and check the default is unmuted.
- At minimum and maximum supported widths and 100%, 125%, 150% display scaling, confirm the Master Mute pad is large, the master fader retains its previous width, and the Master FX button is still comfortably visible. Confirm the slate-violet header is visibly lighter than the instrument lanes and other dialog colours are unchanged.

## 0.9.6 attribution checks

- Build with VST2 and ASIO enabled. About should show the VST trademark, ASIO attribution, IJG acknowledgment, applicable Xaymar copyrights, conditions and disclaimers, and locally collected ISC/codec notices. It should no longer display lengthy developer agreements, source paths, SDK setup information or optional platform notices.
- Repeat with -NoVst2 and -NoAsio: the About section must not display attribution for the disabled features. VST3 and the relevant JUCE/codec notices remain.
- Check both executable directories and dist include THIRD_PARTY_LICENSES.txt. Verify the VST3 SDK license is taken from the actual JUCE checkout, and the full Xaymar originals remain in licenses/ for redistribution where applicable.
- Read LICENSING_REVIEW.md before releasing binaries; confirm the actual SDK license choices and any requirements beyond text notices.

## 0.9.7 Options, splash screen and defaults

- Launch TouchRack in a fresh process and verify the standard Made with JUCE splash is visible and dismisses normally. Build both architectures with JUCE_DISPLAY_SPLASH_SCREEN=1.
- Before loading a rack file or saved preset, verify the five instrument sliders and master slider show 90%, and the actual engine gains match. Recall an older rack with different saved gains and verify those values are preserved; if a gain is absent, the fallback is 90%.
- Tap Options in the upper right and verify Audio / MIDI opens the established device selector, Full Screen toggles full-screen mode (menu then displays Exit Full Screen), and Reset Stats clears Drop/DSP counters. Confirm Panic remains directly accessible, and the options menu is useable at 100%, 125%, and 150% display scaling.
- During a save or recall, check that Audio / MIDI is disabled in Options while Full Screen and Reset Stats remain usable. Check that dismissing the menu has no side effects and the longer tempo fader behaves as previously.

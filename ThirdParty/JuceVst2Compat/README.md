# JUCE 7.0.12 VST2 host compatibility

The bundled Xaymar v0.4.0 C header is unmodified. JUCE's VST2 host includes two historical-named headers inside its own namespace. CMake registers this folder as the VST2 SDK location and forces CompatPrelude.h before JUCE's translation units so standard and upstream headers are at global scope. These adapters provide only the host-side declarations needed by JUCE; they are not a general-purpose plug-in development SDK.

The adapter projects the upstream effect, pin, MIDI and speaker structure layouts onto JUCE member names. Differences intentionally handled: pointer-sized callback parameters/results for both bitnesses, inline trailing event pointer storage, an eight-speaker base arrangement (JUCE extends it dynamically), and missing timing/speaker definitions from the earlier BSD-licensed supplemental headers. Host opcode aliases use the numbered upstream values, especially ProcessEvents (8), because the upstream descriptive alias denotes a different value. Static layout checks validate size and field offsets against the upstream types wherever applicable.

The full notices are in the source-tree licenses directory and are copied to the build outputs. See THIRD_PARTY_NOTICES.md for provenance. No original proprietary Steinberg VST2 SDK is required.

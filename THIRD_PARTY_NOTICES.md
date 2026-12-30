# Third-party notices — TouchRack

## Xaymar vst2sdk (clean-room VST 2.x SDK)

- Project: https://github.com/Xaymar/vst2sdk
- Pinned version: v0.4.0, commit `339d4f31590bf77c0d0d248e09a380ac6285e069`.
- Copyright (c) 2020 Michael Fabian 'Xaymar' Dirks.
- The project LICENSE is BSD-3-Clause; the unmodified vendored `vst.h` also carries its original two-condition redistribution notice.
- Full project license: `licenses/Xaymar-vst2sdk-LICENSE.txt`. The header notice is also reproduced in `licenses/Xaymar-vst2sdk-header-LICENSE.txt`. The original header and its notice are retained in `ThirdParty/Xaymar-vst2sdk/include/vst.h`.

The JUCE adapter also adapts timing and speaker declarations from the clean-room project's earlier v0.3.4, commit `e9fcf1408be5af7d206ce42099bc556b349ecaa4` (`public.sdk/source/vst2.x/vsttime.h` and `vstspeaker.h`). Those declarations carry copyright 2024 Michael Fabian 'Xaymar' Dirks and copyright 2024 Steinberg Media Technologies GmbH, with BSD-3-Clause terms. See `licenses/Xaymar-vst2sdk-legacy-declarations-LICENSE.txt` and the notice in the adapter itself. No proprietary Steinberg VST2 SDK headers are included.

## JUCE and VST3
TouchRack builds against JUCE 7.0.12 (https://github.com/juce-framework/JUCE), which includes VST3 hosting support and its own SDK notices. JUCE is fetched or supplied separately; its license, and the notices for its included third-party code, continue to apply. This SDK replacement does not change JUCE's licensing requirements.

## ASIO
If enabled, ASIO support requires a separately supplied authorized ASIO SDK and an installed compatible driver. Neither is part of the clean-room VST2 SDK. Observe the supplied ASIO SDK's independent licensing terms.

VST and ASIO are marks of Steinberg Media Technologies GmbH. No affiliation or endorsement is implied.

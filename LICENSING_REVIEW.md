# Distribution licensing review — TouchRack 0.6.6

This is a developer checklist, not an end-user About notice or a declaration of license compliance. The build uses an externally supplied JUCE 7.0.12 checkout and optionally an independently supplied ASIO SDK. The author has selected GPLv3-only for TouchRack's original code. The actual third-party SDK agreements, license elections, SDK contents and distribution plan have not been verified.

## Attribution placement

- TouchRack's own copyright and GPLv3-only notice appear first in About. Keep the full unmodified GPLv3 text in COPYING and the author's notice in LICENSE_NOTICE.txt with the source and both installer editions. Verify the corresponding-source and license compatibility obligations for the actual linked dependencies before public binary distribution.

- The Xaymar clean-room VST2 implementation and adapted declarations have BSD-style redistribution conditions. Retain all three original bundled license documents (copyright notices, conditions and disclaimers) with source or binary distributions that include the respective code. They also appear in About when VST2 is enabled.
- JUCE 7 includes four ISC-licensed modules, as well as GPL/commercial modules and third-party dependencies. The build reads the ISC headers from the actual local checkout and the standalone FLAC/Vorbis license documents. The JPEG executable attribution is included in About and the generated notice file. Further dependency license documents are preserved separately; the exact compiled sources and notices should be checked before release.
- The VST3 SDK shipped with an older JUCE checkout must not automatically be treated as the newer MIT-licensed SDK. Read the VST3 license actually supplied with this checkout. Proprietary VST3 3.7 agreements include trademark and official compatibility logo requirements in the product UI or an alternate location and associated documentation. A text notice alone does not fulfil those logo requirements. Use official artwork under the applicable terms and satisfy the rest of the relevant agreement before public distribution.
- If using ASIO, verify the developer's signed proprietary agreement or applicable open-source license. The older proprietary agreement requires an About-box ASIO technology attribution; the current proprietary guidance also specifies a trademark notice and official artwork according to its usage guidelines. If the applicable agreement requires the logo or other branding, supply compliant official artwork and confirm placement. A text notice alone is not a substitute.
- JUCE 7's Personal/Educational license terms require the JUCE splash screen. The project now enables the framework's standard Made with JUCE splash screen (JUCE_DISPLAY_SPLASH_SCREEN=1). Confirm it actually displays on the target Windows build, and verify the remaining requirements of your chosen JUCE license. If you use the GPL or another applicable copyleft license, satisfy its source availability, license-copy and other obligations, not just attribution.
- Keep the shared generated THIRD_PARTY_LICENSES.txt (identical for both installer editions) and original licenses/ alongside the binaries. The notice generator intentionally retains potentially applicable local license documents without declaring that every item is required. Original copyright notices within source files must also be retained. Any required notices absent from standalone files or the recognized headers need to be supplied before release.

## Sources to consult

- JUCE 7 EULA: https://juce.com/legal/juce-7-license/
- VST3 3.7 SDK proprietary license: https://steinbergmedia.github.io/vst3_dev_portal/resources/VST3_License_Agreement.pdf
- Current VST SDK licensing: https://www.steinberg.net/developers/vstsdk/
- ASIO proprietary licensing FAQ: https://forums.steinberg.net/t/asio-sdk-proprietary-licensing-faq/1044024
- Independent JPEG Group license: https://spdx.org/licenses/IJG.html

The local SDK license text and applicable agreements take precedence over this checklist. Obtain appropriate licensing/legal review before distribution.

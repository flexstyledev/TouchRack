# Contributing to TouchRack

Thank you for testing or improving the project.

- Open an issue for a reproducible bug or a feature proposal before a large change.
- For audio or plug-in bugs, include the TouchRack version and host bitness, Windows version, audio driver/API, sample rate, buffer size, plug-in format/bitness and steps to reproduce. Remove personal information from screenshots or logs.
- Keep both Win32 and x64 paths working. Preserve the worker protocol and rack compatibility unless a coordinated version change is necessary.
- Keep real-time audio code bounded; do not introduce file I/O or avoidable allocation/blocking in audio callbacks. Add a portable regression test for logic changes where possible.
- Run the tests and relevant checks in [TESTING.md](TESTING.md). Note which Windows configurations and plug-ins were actually tested.
- Submit changes as pull requests with a short explanation and test results. Do not submit proprietary SDKs or plug-in binaries, license keys, private racks, credentials or unrelated generated build output.
- Contributions to the original application code follow the project's GPL-3.0-only license; retain appropriate third-party copyrights and licenses for any vendored code. Only submit code and assets you have the right to contribute.

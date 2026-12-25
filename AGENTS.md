# OpenFlyBy development guide

This repository is the source of truth for OpenFlyBy, a standalone Windows x64 camera utility for Microsoft Flight Simulator 2024. The public upstream is https://github.com/tgcbraun/OpenFlyBy on main. The pilot download is Flightsim.to add-on 122177. Keep source and binaries separate.

## Starting a task

- Read README.md, CHANGELOG.md, docs/Build.md, docs/Validation.md and docs/Flight-test.md as relevant. Check git status, branch, remote and recent history before editing. Preserve existing work and user settings.
- For investigation requests, report evidence and options first. Discuss changes to camera behavior, aircraft files, simulator settings or installation with the maintainer before making them. Never edit a live profile, exe.xml or Community package during a build.
- For development, work on a focused branch, add regression coverage, run applicable checks and report what changed, what passed and what still needs live testing. Keep instructions and change notes current. Never force-push or move a published tag.

## Design constraints

- C++20. Keep portable camera and input logic in src/core, native Windows UI and startup handling in src/windows, and SDK calls in src/simconnect. The panel and SimConnect share an event loop. Avoid blocking it.
- flight.cpp computes fixed Flyby observers and continuous Orbit geometry. Preserve 150 m ground and 500 m airborne defaults, 50 m adjustments on the next pass, hold behavior, runway continuity through liftoff and immediate ground reframing at touchdown. Orbit works while parked. Use simulation time for motion and monotonic time for deadlines.
- control.cpp owns acquisition and release. Release takes priority, including during acquisition, pause, shutdown and late grants. Do not silently resume after losing ownership. session.cpp coalesces visual-frame samples, handles reconnect and serializes poses. Flyby uses a world observer and aircraft-relative targeting by default. Keep track_aircraft=0 as the sampled-world fallback. Do not reintroduce tracking jitter.
- Preserve F3/F4/F1 and exact modifier edges across Raw Input, polling, held keys, focus changes and rebinding. F1 can also cut throttle in MSFS. Keep the Release button available. No keyboard suppression.
- The active INI and logs live under %LOCALAPPDATA%\OpenFlyBy. config/OpenFlyBy.ini seeds new profiles only. Keep parser, migration, panel, sample and tests synchronized. Preserve comments, backup/rollback, external-edit detection and independent keyboard and distance saves.
- Optional startup is user-confirmed. Preserve Steam and Store/Xbox paths, XML backups and unrelated add-ons. Use isolated fixtures for tests. Do not launch or close a live simulator for testing.
- Camera API ownership can affect exterior audio and aircraft rendering. Treat these as simulator or aircraft compatibility issues until reproduced. Compare native external and acquired views. Never silently patch third-party aircraft.

## Windows builds and packaging

Install Visual Studio 2022 or newer with Desktop development with C++, CMake, Windows SDK and a camera-capable MSFS 2024 SDK. Use the same SDK for headers, import library and DLL. Set MSFS2024_SDK or pass -SdkRoot. For unattended runs in PowerShell set $env:OFB_BATCH = '1'.

| Command from repo root | Effect |
|---|---|
| ` .\Build.cmd ` | Existing developer build and local ZIP only |
| ` .\Release.cmd ` | Rebuild current version, produce both ZIPs and SHA-256 sums |
| ` .\Release.cmd -Bump Patch ` | Increment patch once, for example 0.2.2 to 0.2.3 |
| ` .\Release.cmd -Bump Minor ` | Increment minor and reset patch |
| ` .\Release.cmd -Bump Major ` | Increment major and reset minor and patch |
| ` .\Release.cmd -Version 0.3.0 ` | Set an explicit non-decreasing version |

For requested implementation work on Windows, run Release.cmd after changes so the maintainer has both packages. Rebuild the existing version by default. Only increment on request, once per intended version. Use the explicit version when retrying. CMakeLists.txt is authoritative. A successful bump also updates the README version heading. Review both changes and write a human changelog entry before committing. Update version-specific docs and screenshots when relevant.

Use only results of a successful run. Same-version files in dist are replaced. Each completed run also preserves a unique dist/release-* snapshot. The console prints the tested EXE path. Use a permanent extracted folder for daily use and update optional startup via the app after moving it.

- dist/OpenFlyBy-V-win-x64.zip is for local testing, including build metadata. V means the numeric version.
- dist/OpenFlyBy-V-win-x64-FlightsimTo.zip is the pilot candidate. It must contain only OpenFlyBy.exe, SimConnect.dll, OpenFlyBy.ini, LICENSE.txt, QuickStart.txt and THIRD-PARTY.txt inside one versioned directory. The maintainer chose to include the unchanged native DLL. Review Microsoft terms and notices on SDK changes. MIT covers the project's own files.
- dist/OpenFlyBy-V-SHA256SUMS.txt identifies the two archives. Release.ps1 uses the tested local build, builds pilot guidance from QuickStart.txt and generates SDK notices. Check the guide and notices when dependencies or features change.
- These scripts never install, create tags, commit, push, scan externally or publish. Keep generated files, SDK files, binaries, logs, credentials and personal information out of Git.

## Verification and release

- Build.cmd runs CTest for portable, startup_xml and runtime_exports. Release.cmd additionally verifies the extracted versions, runtime, DLL digest, package contents and extracted bytes. Exit 0 from --check-runtime establishes loadability only.
- On Linux use `CXXFLAGS="-O2 -Werror" sh tests/run.sh` plus the sanitizer command in .github/workflows/portable.yml. Windows packaging needs the real SDK.
- With MSFS and OpenFlyBy already closed, run tests/Panel.ps1 -Exe with the extracted executable in PowerShell 7. Use docs/Flight-test.md for real flight checks. Cover physical shortcuts, both mappings, startup and removal, pause, reconnect, ground/air transitions, Orbit and release. Distinguish automated tests from flight evidence.
- Before a public release, verify a clean PC, review the actual ZIP and confirm its hash. Obtain authorization before external submission. Record the VirusTotal report for the final bytes, publish source on GitHub and upload the full pilot ZIP to the existing Flightsim.to listing when requested. Recheck downloads. Keep release notes, commit, version, hashes and unresolved issues together.

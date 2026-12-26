# OpenFlyBy 0.2.4 beta

Windows x64, MSVC 19.52, MSFS 2024 SDK 1.8.2. The portable, startup_xml and runtime_exports suites passed. Release.cmd verified extracted versions, runtime loading, DLL identity and the six pilot files. SHA-256 checks matched both final ZIPs.

The portable suite compared a seeded 30-minute Cinematic cruise at 16 and 64 Hz, checked cuts and variation, parked and taxi views, wingspan scaling, heading wrap, climb and touchdown, repeated activation, paused Release and legacy shortcut conflicts. These checks use synthetic telemetry.

All nine offline Panel.ps1 phases passed on the extracted pilot executable with an isolated profile. Checks included F5, duplicate rejection, remapping Cinematic to F9 and Ctrl+4, restart and minimized startup. Both screenshots were captured from that executable. Physical F5 input, live camera framing, aircraft compatibility, clean-PC validation and public download checks are pending. See [Flight-test.md](Flight-test.md).

# OpenFlyBy 0.2.2 beta | 19 December 2026

Windows x64, MSVC 19.52, MSFS SDK 1.8.2. Portable, startup_xml and runtime_exports passed. Nine offline panel runs covered profile handling, shortcuts, minimized startup and duplicate suppression. XML tests covered creating, moving, removing, backup equality, external edits, invalid or conflicting files and Unicode paths. The original bytes were restored on UTF-8, BOM and Windows-1252 examples and an isolated copy of a Steam profile.

Live camera behavior and simulator-initiated launches on both editions remain pending. See [Flight-test.md](Flight-test.md).

# OpenFlyBy 0.2.1 source preview | 19 December 2026

Windows x64, OS build 10.0.26300, Visual Studio 18 2026, MSVC 19.52.37032, Windows SDK 10.0.26100.0, MSFS 2024 SDK 1.8.2 (2634044). The native DLL reports no file version. SHA-256 is `8f386401a990eb5dce561cd9ecebf4c3e7565f4501ed48e1785edf2467feee41`. All native checks below are on one development PC. MSFS build and aircraft remain untested.

| Result | Check | Evidence |
|---|---|---|
| Pass | Baseline 0.1.6 | Verified the original ZIP hash. All 16 Clang groups and both MSVC CTest targets passed. Parallel MSBuild stalled here. Single-worker build completed. |
| Pass | 0.2.1 portable core on Windows | 22 groups with Clang 22.1.3, C++20, -Wall -Wextra -Wpedantic -Werror, optimized and separately with AddressSanitizer and UndefinedBehaviorSanitizer. |
| Pass | Synthetic camera | Fixed observer and 36 range cases, holds, takeoff, landing, Orbit continuity, mode changes, acquisition, late grant, suspension, release priority, telemetry failure and 31 cycles over 30 simulated minutes. |
| Pass | Persistence and input | Remapping and held keys, combined raw and polling edge tests, swap, duplicate rejection, independent saves, BOM and comments, old distances, explicit 600 m, timed mode, failed backup, external change, malformed INI and rollback. |
| Pass | Windows Release x64 | Build.cmd with a spaced path and trailing separator on the SDK environment variable. CTest portable and runtime_exports passed. Extracted --check-runtime returned 0 in a path containing spaces and Ü. |
| Pass | Native panel | Eight launches from extraction with throwaway local data. Verified fresh defaults, F6/F7/F8 labels and restart, conflict rejection, cancel, swaps, saved ground distance, staged restore, read-only INI failure and retry, external edit, invalid profile protection, legacy F24 profile, explicit 600 m and backup restoration. The recorder test posts key messages to its own panel. Physical keys in MSFS remain untested. |
| Pass | Combinations | 604 syntax round trips, shared main keys, exact modifiers, no second action on modifier changes, mixed raw and polling events, focus, invalid syntax, duplicate rejection and combination persistence. |
| Pass | Native recorder | Esc, reserved Alt+F4 rejection, Ctrl+1, Shift+Alt+2, Ctrl+Num3, A, Ctrl+A, Ctrl+Shift+Alt+F24, restart and lowercase user INI. |
| Pass | Resources | Numeric version and description, multi-size ICO and native panel capture checked. Only embedded artwork is used at runtime. |
| Pending | Other environments | Unix CI, multi-monitor and 100/150/200% shell checks, screen reader, light and dark environments, directory-level write denial and a clean non-developer Windows PC. SimConnect imports MSVCP140, VCRUNTIME140 and VCRUNTIME140_1. |
| Pending | MSFS 2024 | Both launch orders, actual shortcut presses with focus changes, privilege differences, release at each phase, camera return, cuts, scenery, reload, reconnect, GA and airliner, real 30-minute sessions with both mappings. Follow Flight-test.md and record simulator build, aircraft, settings, elapsed times and evidence. |
| Pending | Windows binary distribution | Local builds are unsigned. Confirm runtime redistribution rights and notices before sharing any Windows package. |

Hold binary distribution for a stuck camera, lost settings, unreliable release, a clean-PC dependency failure or a reproducible crash. Record and repeat the failing scenario after a fix.

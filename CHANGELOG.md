# OpenFlyBy changelog

## 0.2.4 beta

- Press F5 for Cinematic. Five slow camera moves adapt to wingspan, ground speed and height above ground. Expect lower tracking shots on taxi and longer takes in cruise.
- Press F5 again to start a new sequence. Change the shortcut in the panel. Existing profiles keep their bindings even when F5 is in use.

## 0.2.3 local build

- Rebuilt 0.2.2 to verify packaging. No changes to camera behavior.

## 0.2.2 beta

- Keep the Flyby observer fixed and use aircraft-relative targeting during the pass. The optional track_aircraft=0 setting restores sampled world targeting.
- Add opt-in startup for Steam and Microsoft Store / Xbox app profiles with confirmation, backup, path update and removal. Automatic launches start minimized and ignore duplicate launches.

## 0.2.1 · First public source preview

- Build locally using the MSFS 2024 SDK. No simulator SDK files or prebuilt Windows package are included.
- Click a shortcut to record a letter, digit, function key or numpad key with optional Ctrl, Shift and Alt. Esc cancels recording. The separate function-key picker retains F13–F24.
- Accept combinations in the INI and compare exact modifiers. One main-key press triggers at most one action, including when two bindings share a main key.
- Preserve existing F-key settings. Before downgrade, restore plain F-keys. Existing camera behavior and audio limitations are unchanged.

## 0.2.0 · Private beta candidate

- Added an embedded aircraft icon, Windows version details, DPI-aware panel, shortcut labels and visible Release action.
- Added three F1–F24 selectors, conflict detection, staged defaults, Apply and Cancel. Applying requires an idle camera. Raw Input and polling share the current bindings.
- Added independent saving for flyby distances. Retained the existing INI, comments, legacy migration and timed mode. Saves verify a temporary file and keep a backup.
- Added offline Windows panel tests and portable persistence and remapping tests. Packaging verifies the runtime after extraction.
- Kept 0.1.6 camera geometry and Orbit behavior. The MSFS exterior audio limitation remains. No joystick support.

## 0.1.6 · Ground Orbit and 500 m airborne flybys

- Enabled F4 and the Orbit button while parked and taxiing. Orbit continues through liftoff and touchdown. Ground Orbit requests the same terrain floor as ground Flyby when the SDK supports it.
- Restored 500 m airborne passes. Ground passes remain at 150 m. Both controls still adjust the next pass in 50 m steps.
- Older 600 m defaults now load as 500 m where camera offsets permit. Set airborne_range_m in [flyby] for an explicit override. Existing INI files stay intact.

## 0.1.5 · Ground flybys and takeoff

- Allowed F3 while stationary, taxiing or taking off. The ground observer uses 150 m range and 3 m estimated height by default.
- Kept the active ground observer through liftoff and switched the next pass to 600 m. Added separate ground and air range controls.
- Preserved existing key bindings and the 0.1.2 build fix. The previous repeat_distance_m=500 default is superseded by airborne_distance_m=600. Orbit and the camera test remain airborne-only.

## 0.1.4 · Flyby distance

- Changed the default approach and departure distance to 500 m. The 50 m controls are unchanged.
- Existing explicit distance settings take priority. The optional profile updater sets only the flyby distance and creates a backup before writing.

## 0.1.3 · Repeating flyby

- F3 starts continuous passes with a default slant range of 600 m on approach and departure. The new camera is placed on the first eligible outbound sample.
- The panel changes the next range in 50 m steps. Set repeat_distance_m under [flyby] to persist a value or 0 for the previous timed mode.
- Old INI files keep their bindings and receive the new default without a rewrite. The old visibility limit applies to timed mode only.
- Corrected the Windows panel button call that caused C2664 in 0.1.2. Orbit and input detection remain unchanged.

## 0.1.2 · Flight-test corrections

- Added a default 400 m flyby lead cap and first-pose diagnostics including actual speed and range.
- Attached the orbit camera and its target to the user aircraft. Added attitude compensation and retained a world-coordinate fallback.
- Processed raw input before dialog navigation. Added foreground-only polling with shared key state, a process-list fallback for focus detection and elevation diagnostics. No global bindings or automatic elevation.
- Retained 0.1.1 SDK path handling and existing user profiles. The 0.1.2 Windows build and simulator behavior need live verification.

## 0.1.1 · Windows build fix

- Pass the verified SimConnect directory to CMake using forward slashes. An SDK environment variable with a trailing backslash can no longer absorb the next two CMake flags.
- Overwrite the affected cache entries and verify them before compiling. Report missing DLL version metadata explicitly.
- Only build.ps1 changed in the build. Camera code, settings and application version remain 0.1.

## 0.1 · 18 December 2026 · Source preview

- Added the two-second camera test, fixed flyby and moving orbit.
- Added foreground-only Windows shortcuts, manual buttons and a camera status display.
- Added ownership checks, cancellation, suspension, flight change handling and reconnect logic.
- Added editable settings, rotating logs, portable tests and a Windows x64 build script.
- Native build and live MSFS validation are pending.

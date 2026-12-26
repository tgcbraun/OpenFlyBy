# OpenFlyBy

**Flyby, Orbit and Cinematic cameras for Microsoft Flight Simulator 2024**

Watch a taxi, takeoff or approach from a sequence of fixed viewpoints. OpenFlyBy follows the aircraft through each pass, then automatically moves ahead for the next one. Switch to Orbit for a continuous circle, even while parked. Press **F5** for a sequence of slow tracking shots that changes with your flight.

**v0.2.4 · Beta · Windows x64**

Pilots can find the [published build on Flightsim.to](https://flightsim.to/addon/122177/openflyby-classic-flyby-orbit-camera-for-msfs-2024). Check the version there, as this source may be newer. Developers can build locally with Visual Studio and the MSFS 2024 SDK. The repository excludes SimConnect.dll and all other SDK files.

[Build instructions](docs/Build.md) · [Test results](docs/Validation.md) · [Flight checklist](docs/Flight-test.md) · [Report a problem](https://github.com/tgcbraun/OpenFlyBy/issues)

![OpenFlyBy showing the camera controls and keyboard recorder](docs/Panel.png)

## First flight

1. Download the pilot ZIP or follow the [build instructions](docs/Build.md). Extract the Windows ZIP outside Community. Keep the executable, SimConnect.dll and sample INI together.
2. Run **OpenFlyBy.exe** and load a flight in Microsoft Flight Simulator 2024. Either program can start first. Allow add-on camera access and close competing camera utilities.
3. Focus the simulator and press **F3**, **F4** or **F5**. You can also use the buttons at the top of the panel.

**Press F1 or click Release to give control back to MSFS.** Check the simulator profile first. F1 may also cut throttle.

| Default | Action | What to expect |
|---|---|---|
| F3 | Flyby | A fixed observer tracks the aircraft. As it recedes, a new observer moves ahead. Press again to reframe. |
| F4 | Orbit | A continuous circle, including while parked. Repeated presses keep the current angle. |
| F5 | Cinematic | Start a new sequence, or press again for a fresh take. Works while parked. |
| F1 | Release | Cancel a pending or active shot, including while paused. Previous zoom and view depend on MSFS. |

Flyby begins at 150 m on the ground and 500 m in flight. A runway pass continues through rotation. The following pass uses the airborne distance. Touchdown starts a ground pass. A stop at a holding point keeps the view. Scenery can obstruct a pass and aircraft visibility depends on the model and conditions.

Orbit starts at a radius of 100 m and a height of 15 m, with one revolution every 36 simulation seconds. To tune it, close the app and edit the per-user INI. Under `[orbit]`, use `radius_m` (1 to 5,000), `height_m` (−1,000 to 2,000) and `speed_deg_per_second` (−180 to 180 excluding zero). Reverse the sign to change direction.

## Cinematic

Try **F5** on an open apron. Watch the camera rise and ease in toward the nose, or pull away over the tail. As you taxi, the camera moves lower and tracks alongside. On climb-out, the framing widens. At cruise, shots last about 31–40 simulation seconds and can include a view from below the wing.

Five moves combine changes in height, distance and viewing angle with a gentle zoom. Each activation varies the order, side, timing and framing. There is a deliberate cut between shots. Press F5 again to skip a blocked view, or F1 to release. Check your MSFS bindings first, especially flaps and throttle. The app does not suppress simulator shortcuts.

The camera uses wingspan, ground speed and height above the terrain. It cannot detect nearby buildings, jetways or rising terrain. Flyby distances and Orbit settings have no effect on Cinematic.

## Settings

### Keyboard shortcuts

Click the current shortcut beside Flyby, Orbit, Cinematic or Release and press the desired keys. Hold any modifiers first and then tap the main key. Esc cancels recording. **Pick F-key** chooses a single function key, including F13–F24, even on smaller keyboards. **Apply** saves all four when the camera is idle. No restart is required. **Cancel** discards the keyboard draft. **Restore defaults** stages F3/F4/F5/F1 until you apply.

Use A–Z, 0–9, F1–F24 or a numpad key, optionally with Ctrl, Shift and Alt. The modifiers must match exactly. For example, 1, Ctrl+1 and Shift+Alt+1 are distinct. Changing the modifiers while holding 1 will leave the current action unchanged. Lift the main key before pressing it again. The Windows key and combinations containing Alt+F4 are excluded.

The same bindings can be edited in the per-user INI with the app closed. Capitalization and modifier order are flexible. This example assigns Ctrl+3 to Release.

~~~ini
[hotkeys]
flyby=Ctrl+1
orbit=Shift+Alt+2
cinematic=Ctrl+4
exit=Ctrl+3
~~~

![Example of custom combinations](docs/Shortcuts.png)

Numpad digits use Num0 through Num9. NumPad0 through NumPad9 are also accepted. Operators use NumAdd, NumSubtract, NumMultiply, NumDivide, NumDecimal or NumSeparator. Use Num Lock for numeric input. Shift can change which key Windows reports on the keypad. If a number is interpreted as navigation, use a different combination. On some layouts AltGr can appear as Ctrl+Alt. Test the actual keyboard before flight.

OpenFlyBy leaves the keys available to MSFS. Check for overlap in the simulator, including when typing into avionics or search fields. Shortcuts depend on MSFS focus and cannot detect an active text field. Prefer combinations over plain letters to avoid accidental starts.

### Flyby distances

The **±50 m** controls affect the next pass. **Save current distances as defaults** stores both values independently of keyboard edits. Ground range is 100–10,000 m. Airborne range must also accommodate the configured offsets. A value of zero in `airborne_range_m` enables timed airborne passes and disables airborne adjustment.

## Troubleshooting

- If shortcuts fail, try the buttons, focus MSFS and check the bindings. Prefer both programs running normally. If MSFS is elevated, matching privileges may help. OpenFlyBy never elevates itself.
- If the camera is unavailable, check camera access, flight state and other camera clients. **Camera test (2 s)** requires airborne flight. Flyby and Orbit both work on the ground.
- If the camera sticks, try Release, then close OpenFlyBy and revoke add-on camera access in MSFS if necessary. After reconnecting, start another shot manually.
- If startup fails, check that you extracted the complete x64 package. The unsigned local build uses the Microsoft Visual C++ x64 runtime through SimConnect. A clean PC still needs testing. Keep Windows security protections enabled.
- **Known audio issue.** MSFS 2024 can keep cockpit audio during exterior camera shots. Engine sounds may be faint or absent depending on the aircraft. OpenFlyBy leaves aircraft audio unchanged. [MSFS DevSupport report](https://devsupport.flightsimulator.com/t/camera-api-cockpit-sound-used-when-custom-camera-is-acquired-interior-audio-regardless-of-reference/17578).

## Local files, upgrades and removal

**Settings and logs** opens `%LOCALAPPDATA%\OpenFlyBy`. The adjacent sample INI is copied on first launch. Existing profiles take precedence. The Release binding is named `exit` in the INI. A legacy airborne distance of 600 m loads as 500 m where geometry permits. An explicit `airborne_range_m=600` stays at 600 m.

Close the app before editing the profile. If it is invalid, repair the INI and restart. The app uses temporary defaults and blocks saving until then. Successful changes keep the prior file as `OpenFlyBy.ini.bak`. To roll back, close OpenFlyBy, preserve a copy of your current INI, restore the backup under the original name and launch the earlier version.

The app filters Windows Raw Input for the configured main keys and modifiers. It polls their state to track presses and releases. Camera shortcuts require MSFS focus. The shortcut recorder listens in the panel only when you activate it. The app does not collect typed text. Local logs include configured shortcuts, focus and elevation diagnostics, simulator connection details, aircraft telemetry summaries, camera commands and errors. The log rotates at about 2 MiB with one previous copy. OpenFlyBy uses SimConnect and has no built-in analytics, updater or log upload. Review excerpts before sharing.

An older profile without `cinematic` uses the first available plain key from F5 through F8. Check the panel before use. To downgrade below 0.2.4, close OpenFlyBy and remove the `cinematic=` line from the active INI if present.

Before going back to 0.2.0 or earlier, restore a function-key-only profile. Older builds cannot parse the new combinations.

## Start with MSFS 2024 (optional)

Extract to a permanent folder outside Community. With MSFS closed, open **Start with MSFS 2024...**. Check the edition and paths before confirming. OpenFlyBy starts minimized and waits for a camera command. It can stay open between flights. A second automatic launch exits silently.

The app looks for UserCfg.opt in the following per-user locations. If both exist, choose which one to manage.

- Steam uses `%APPDATA%\Microsoft Flight Simulator 2024`
- Microsoft Store and Xbox app use `%LOCALAPPDATA%\Packages\Microsoft.Limitless_8wekyb3d8bbwe\LocalCache`

Only the selected profile's exe.xml changes. New files require confirmation. An existing file gets a sibling exe.xml.OpenFlyBy-{GUID}.bak at replacement. Unsupported XML, links to a file, read-only files, and ambiguous or edited entries may require manual review. Keep backups private. They can contain paths and other add-ons' arguments.

Use the same button to remove the entry before deleting the app, or from the new folder to update its path. Removal leaves the XML file in place. If recovery is needed, close MSFS, preserve the current file, and check for other changes before restoring a backup.

## Flyby tracking

The camera stays fixed in world coordinates. MSFS aims it at the user aircraft using the SimObject rotation reference. To compare with the previous behavior, close the app and set `track_aircraft=0` under `[flyby]` in the user INI. Remove that line before rolling back to 0.2.1. The default is 1, including for existing profiles.

## License and support

OpenFlyBy is maintained by [tgcbraun](https://github.com/tgcbraun). The original code, documentation and artwork are available under the [MIT License](LICENSE.txt). Microsoft SDK files are governed by separate terms. See [third-party notices](THIRD-PARTY.txt).

Use [GitHub Issues](https://github.com/tgcbraun/OpenFlyBy/issues) for reproducible problems. Include the MSFS build, aircraft, button versus shortcut behavior and a short redacted log excerpt. This project is independent of Microsoft.

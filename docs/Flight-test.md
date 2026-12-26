# OpenFlyBy 0.2.4 flight test

All live checks are **pending**. Record simulator build, SDK version, aircraft, camera permissions, starting view, actual FPS, sim rate and time of failure. Keep the log and build-info file. Start without another camera client.

## Cinematic

- [ ] Check the panel and F5 on a light aircraft and an airliner. Unbind conflicting simulator actions first. At a gate and an open stand, compare framing, obstructions and zoom. Hold F5 for one activation, then tap it for a fresh take.
- [ ] Start and stop taxiing, turn, accelerate, rotate and climb. Check for sudden changes outside scheduled cuts. Compare low passes and cruise above 900 m AGL, then descend through touchdown and stop.
- [ ] Watch 30 minutes at cruise. Check for clipping, horizon movement during banks, distinct successive angles, smooth zoom and cuts about 31–40 simulation seconds apart. Compare 1x and 2x, pause and resume.
- [ ] Switch F5 to F3 and F4 and back. Release during acquisition, a cut and pause. Check ownership loss and reconnect stay idle. Repeat with Ctrl+4. With an old profile using F5, verify the displayed fallback.

## Tracking and startup regression checks

1. Compare repeated high-speed passes with identical weather, speed and FPS. Check centering at closest approach and just after, including a banked departure. Compare track_aircraft=1 with 0. Verify the horizon, terrain floor, pass transitions and Orbit.
2. On each edition, close MSFS, cancel startup setup and verify no file changes. Enable, verify the backup and other entries, then launch MSFS. Check for one minimized instance, successful connection and normal operation of existing add-ons.
3. Close MSFS. Test moving the app and updating the path. Remove the entry and confirm other add-ons still start. Check both choices on a dual-profile PC.

## Keyboard regression checks

- [ ] Use the panel to record Ctrl+1, Shift+Alt+2 and Ctrl+3. Esc cancels capture. Reject a duplicate, swap two shortcuts and save. Check the labels and per-user profile after restart.
- [ ] Try a plain key and a modified version of the same key. Verify a single action with no repeats when holding the main key or changing modifiers mid-press. Verify the old keys are inactive. Test the left and right modifier keys and any AltGr interaction.
- [ ] Try numpad digits and operators with Num Lock on. Compare Num1 against the number row. Check the F-key picker for F13–F24. Try a device that actually sends an extended function key if available.
- [ ] Use the configured Release shortcut while acquiring, during pause and just before a cut. Verify the manual Release button throughout. Return to the defaults for the F3/F4/F5/F1 checks below.

## Installation and shortcuts

- [ ] Use a clean Windows x64 PC with MSFS 2024 and without Visual Studio or the SDK. Extract the entire ZIP. Test startup in both orders. Record installed Visual C++ runtimes.
- [ ] Check Explorer, title bar, Alt+Tab, taskbar, Properties and the panel on light and dark backgrounds at 100%, 150% and 200%. Move between displays. Confirm all actions are accessible via Tab.
- [ ] Select F6/F7/F9/F8. Apply while idle. Start each shot and release. Confirm old keys no longer control OpenFlyBy. Restart and try again. Test swapping, duplicate rejection, Cancel and Restore defaults. Try holding a key across focus changes. Log missed or doubled commands.
- [ ] During acquisition, Orbit, Flyby, Cinematic and pause, confirm that Apply is blocked and the existing Release still works. Test the manual buttons. Verify the app does not take focus on a new pass.
- [ ] Repeat the 30-minute test with the new bindings. Run the ground and flight checks with both a default GA aircraft and an airliner. Capture one ground and one airborne pass and a continuous clip of a cut, Orbit and Release. Redact identifying details.
- [ ] Copy an existing profile before testing upgrades. Save both categories independently, restart, restore the backup and relaunch. Check that removing the extracted folder leaves MSFS intact.

## Ground checks for 0.2.4

- [ ] Verify the title and panel show 0.2.4, 150 m ground and 500 m airborne on first launch and with a former 600 m default profile. Adjust each row separately and restore the defaults.
- [ ] On a clear, flat taxiway, stop and press F3. Check that the view looks towards the aircraft from near pavement height. Wait over 30 seconds. The camera should remain active.
- [ ] Taxi at 2 m/s, stop, resume, turn onto a different taxiway and try F3 again. Test each side by changing the sign of lateral_offset_m. Record any scenery obstruction.
- [ ] Start F3 while lined up. Watch the repeated runway views through acceleration and rotation. Confirm the last runway shot finishes before the first airborne cut. Check for ground and airborne pass entries under one acquisition.
- [ ] Check F1 during a hold, a ground pass and after takeoff. Try pressing F3 directly after liftoff for an immediate 500 m view.
- [ ] Verify that landing during F3 gives a ground view and allows braking to a stop without releasing the camera. Check that the two-second camera test still declines ground use.
- [ ] While parked in a clear area, press F4. Verify one full orbit in 36 simulation seconds. Release with F1. Restart Orbit using the panel while taxiing.
- [ ] Continue Orbit through takeoff and touchdown. Check for an angle reset or unexpected release. Try F3, F4, then F1 during rollout.
- [ ] Check the log for the MSFS terrain floor request. Actual height at the observer and aircraft visibility require visual confirmation.

## In-flight checks

- [ ] With MSFS focused and the old app closed, check the panel and log for **MSFS focused** and each process's elevation. Try both as standard users first. If privilege levels differ, compare at equal levels before changing bindings.
- [ ] Tap F4 then F1 then F3. Look for one **Key F... via raw** or **via poll** entry per press. Hold F3 briefly. It should fire once. Switch to another application and check that keys there never start a shot.
- [ ] At cruise, record aircraft type, logged speed, initial range and time until visible on F3. Start at 500 m and compare 450 and 550 m with the panel. Verify the next distance takes effect at the cut. Check each range on at least three passes.
- [ ] Compare F4 with aircraft_relative=1 and 0 at the same speed. Look for movement of the fuselage in the centre of the frame, motion in the background, and horizon roll during a bank. A short video helps separate those effects.

## 1. Prove control and release

- [ ] Start airborne in steady, level flight over flat terrain, preferably well above 1,000 m MSL. Clear conflicting F1/F3/F4 assignments. Use 1× sim rate.
- [ ] With the camera free, click **Camera test (2 s)**. Expect one aircraft-relative pose, 100 m aft and 15 m up. Look for an ownership confirmation, first pose, WORLD readback and release confirmation. FOV should be approximately 0.873 radians.
- [ ] Compare the returned world coordinates with the logged aircraft position. Check latitude and longitude order, altitude scale and offset. A moving aircraft and the offset mean they will differ. A major discrepancy needs investigation before judging the full shots.
- [ ] Repeat from cockpit and external views. Record whether the same view and zoom return. Try F1 before the two seconds expire with MSFS in focus. If a view sticks, use **Release**, then close the utility and revoke add-on camera access in the simulator if needed.

## 2. Check shots

- [ ] Fly straight and level near 80 m/s. Press F3. Expect about 498 m forward, 40 m right and 10 m high. Expect passage around 6.2 s and a cut to the next pass around 12.5 s. Check that the log shows one acquisition with increasing pass numbers and no release between them. Check that the scenery remains stationary while the view pans.
- [ ] Repeat climbing at 3 m/s, then with a negative lateral offset. Check that a speed change does not cause a timed cut. Press F1 just before a repeat and check that another pass does not start. Switch directly to F4 on a later pass. In flight, a new pass below the configured speed threshold should be declined.
- [ ] Press F4. Time one 36 s orbit. Bank and turn. Verify framing, radius and whether the horizon rolls. Compare at 30, 60 and higher FPS with a GA aircraft and an airliner. Capture jitter near the pass on video if possible.
- [ ] Switch F3 to F4 and back. Hold the keys. F3 should restart once per press, and F4 should continue smoothly. Test F1 while acquiring, during both shots and during a pause. Close the utility during a shot.

## 3. Reproduce the original shortcut failure

In the same flight try both modes at 0, 5, 10, 20 and 30 minutes. At each checkpoint complete two F3/F1 and two F4/F1 cycles. Leave the tool idle between checkpoints. Record any missed press without rebinding or restarting. Compare the panel buttons if a key fails.

- [ ] Try pause, active pause, menus, EFB, Alt-Tab, other apps, keyboard and controller reconnection, and the simulator view selector. F1 during interrupted control must prevent automatic resumption.
- [ ] Disable camera access, then try another camera client. OpenFlyBy must stop writing when it loses control and must wait for a new command after revocation.
- [ ] Reload the flight, switch aircraft, then restart MSFS with the app running. Verify fresh telemetry and an idle camera. Try launching in the opposite order.

## If something fails

| Last observation | What to inspect |
|---|---|
| Build fails | Keep the first error and SDK version. Confirm all three native SimConnect files come from the same 2024 SDK. |
| Waiting for MSFS | Check the local simulator session, current DLL and logged Open HRESULT. Retry delay rises to 15 seconds. |
| No key entry | Check the focus indicator, active INI, Raw Input registration and process name FlightSimulator2024.exe. Try the button. |
| Command rejected | Check flight, pause, camera owner, sample age and minimum speed. |
| Acquisition requested | Check camera permission, status callbacks and exceptions. Acquisition times out after three seconds. |
| First pose sent | This confirms the local call succeeded. Check subsequent exceptions, WORLD units, aircraft target, bank and FOV in the actual view. |
| Release requested | Look for confirmation. A missing reply causes a connection reset after 1.5 seconds. Check actual controls and zoom independently. |

A 30-minute pass is an initial regression check. Long-haul reliability requires a separate multi-hour flight.

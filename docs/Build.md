# Build and test

Use Windows x64, Visual Studio 2022 or newer with Desktop development with C++, a recent Windows SDK, CMake tools and a camera-capable MSFS 2024 SDK. The tested toolchain is recorded in Validation.md.

Run `Build.cmd` from the extracted OpenFlyBy folder. For a custom location run `.\Build.cmd -SdkRoot "D:\MSFS 2024 SDK"`. The MSFS2024_SDK environment variable may point to the SDK root or its SimConnect SDK subfolder. Paths ending in a backslash are normalized. Set OFB_BATCH=1 for noninteractive builds.

CMake supplies the numeric version to the EXE, resource, build script and archive. The build uses the native x64 import library, header and DLL from the same installation. It compiles the application with the static MSVC runtime, delay-loads the adjacent DLL, checks camera API exports and runs CTest. The SDK DLL itself imports the Visual C++ runtime. A successful developer build does not prove a clean machine has these libraries.

A fresh staging directory under dist contains the private build and verification extraction. The script runs the extracted EXE with `--check-runtime` under a path containing a space and a non-ASCII character. Exit 0 means the DLL loads and required functions are present. Exit 2 indicates a runtime failure. Use the resulting ZIP under dist for private testing only.

## Release packages

For a noninteractive Windows release, set OFB_BATCH to 1 and run Release.cmd from the root. Use -Version 0.2.4 to repeat this build. The script runs the developer build, verifies both extracted packages and writes a SHA-256 manifest and a unique snapshot under dist. Only the FlightsimTo ZIP is intended for pilots. The script does not upload anything.

## Verification

- On Linux or macOS with C++20 run `CXXFLAGS="-O2 -Werror" sh tests/run.sh`. For sanitizers use `CXX=clang++ CXXFLAGS="-O1 -g -Werror -fsanitize=address,undefined -fno-sanitize-recover=all" sh tests/run.sh`. No SDK is needed.
- On Windows close MSFS and OpenFlyBy first. In PowerShell 7 run `.\tests\Panel.ps1 -Exe "path to extracted OpenFlyBy.exe"`. This exercises the real Win32 panel using a fresh temporary profile. The optional -Capture parameter takes an absolute PNG path for the client area. It also captures a second .example.png with a custom combination profile. The script prints the location of the isolated test profile. The keyboard tests post window messages only to the test process.
- Run the live checks in Flight-test.md separately. Use the issue template for a reproducible failure.

## Artwork

The aircraft and orbit paths were drawn in SVG for this project with coding assistance. The icon contains no simulator mark or external image. Run assets/BuildIcon.ps1 under Windows PowerShell with WPF to regenerate its nine PNG frames. The ICO is committed, so rebuilding it is optional. Artwork follows the project's license status.

## Release boundary

Only approved dependencies may enter a public package. The local build copies the installed SimConnect.dll for local use. The Flightsim.to candidate includes the unchanged SDK DLL at the maintainer’s request. Review Microsoft’s terms and the generated notices when changing SDKs. Removing the DLL alone breaks startup. The source archive excludes Microsoft binaries, SDK headers and import libraries. The [MIT license](../LICENSE.txt) covers the original project files only. See [third-party notices](../THIRD-PARTY.txt).

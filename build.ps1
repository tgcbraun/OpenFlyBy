[CmdletBinding()]
param([string]$SdkRoot = $env:MSFS2024_SDK)
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
if (-not [Environment]::Is64BitOperatingSystem) { throw 'Windows x64 is required.' }
if (-not $SdkRoot) {
    foreach ($candidate in @('C:\MSFS 2024 SDK', 'C:\MSFS2024 SDK', 'C:\MSFS SDK 2024')) {
        if (Test-Path -LiteralPath (Join-Path $candidate 'SimConnect SDK\include\SimConnect.h')) {
            $SdkRoot = $candidate
            break
        }
    }
}
if (-not $SdkRoot) { throw 'MSFS 2024 SDK not found. Run .\Build.cmd -SdkRoot "D:\MSFS 2024 SDK" with your SDK folder.' }
$SdkRoot = (Resolve-Path -LiteralPath $SdkRoot).Path
# A quoted Windows path ending in a backslash can escape the closing quote
# when Windows PowerShell launches a native program. Keep native paths for
# file checks and pass CMake the verified SimConnect folder with forward slashes.
$sc = Join-Path $SdkRoot 'SimConnect SDK'
if (Test-Path -LiteralPath (Join-Path $SdkRoot 'include\SimConnect.h')) { $sc = $SdkRoot }
$header = Join-Path $sc 'include\SimConnect.h'
$lib = Join-Path $sc 'lib\SimConnect.lib'
$dll = Join-Path $sc 'lib\SimConnect.dll'
foreach ($file in @($header, $lib, $dll)) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing $file. Select your current native MSFS 2024 SDK." }
}
$cmakeSdk = (Split-Path -Parent (Split-Path -Parent $header)).Replace('\','/')
$bytes = [IO.File]::ReadAllBytes($dll)
$pe = [BitConverter]::ToInt32($bytes, 60)
if ([BitConverter]::ToUInt16($bytes, ($pe + 4)) -ne 0x8664) { throw "Expected an x64 DLL at $dll" }
$exports = [Text.Encoding]::ASCII.GetString($bytes)
foreach ($entry in @('CameraAcquire','CameraRelease','CameraSet','CameraGet','CameraGetStatus','SubscribeToCameraStatusUpdate')) {
    if (-not $exports.Contains("SimConnect_$entry" + [char]0)) {
        throw "$dll lacks SimConnect_$entry. Install the current camera-capable MSFS 2024 SDK."
    }
}
$vswhere = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { throw 'Install Visual Studio 2022 or newer with Desktop development with C++ and CMake tools.' }
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Install the Visual Studio Desktop development with C++ workload including MSVC x64 and a Windows SDK.' }
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
if (-not (Test-Path $cmake)) { $cmake = (Get-Command cmake.exe -ErrorAction Stop).Source }
$ctest = Join-Path (Split-Path $cmake) 'ctest.exe'
function Invoke-BuildStep([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program failed with code $LASTEXITCODE" }
}
$build = Join-Path $PSScriptRoot 'build\windows-x64'
$env:MSBUILDDISABLENODEREUSE = '1'
$version = (Get-Item -LiteralPath $dll).VersionInfo.FileVersion
if ([string]::IsNullOrWhiteSpace($version)) { $version = 'not reported by DLL' }
Write-Host "MSFS 2024 SDK at $sc. SimConnect.dll version $version"
Write-Host "CMake SDK path: $cmakeSdk"
Invoke-BuildStep $cmake @('-S','.','-B',$build,'-A','x64',"-DMSFS_SDK:PATH=$cmakeSdk",'-DOFB_WINDOWS:BOOL=ON','-DBUILD_TESTING:BOOL=ON')
# Verify the cache before compiling, including after a failed v0.1 configure.
$cache = Get-Content -LiteralPath (Join-Path $build 'CMakeCache.txt')
foreach ($expected in @("MSFS_SDK:PATH=$cmakeSdk", 'OFB_WINDOWS:BOOL=ON', 'BUILD_TESTING:BOOL=ON')) {
    if ($cache -notcontains $expected) { throw "CMake did not record the expected setting: $expected" }
}
Invoke-BuildStep $cmake @('--build',$build,'--config','Release','--parallel','1')
# Always refresh the tested DLL and sample, including after an in-place SDK update.
Copy-Item -LiteralPath $dll -Destination (Join-Path $build 'Release\SimConnect.dll') -Force
Invoke-BuildStep $ctest @('--test-dir',$build,'-C','Release','--output-on-failure')
$appVersion = ($cache | Where-Object { $_ -like 'CMAKE_PROJECT_VERSION:STATIC=*' }) -replace '^.*=', ''
if ($appVersion -notmatch '^\d+\.\d+\.\d+$') { throw 'No project version in CMake cache.' }
$name = "OpenFlyBy-$appVersion"
$stage = Join-Path $PSScriptRoot ("dist\stage-" + [guid]::NewGuid())
$dist = Join-Path $stage $name
Invoke-BuildStep $cmake @('--install',$build,'--config','Release','--prefix',$dist)
$sha = [Security.Cryptography.SHA256]::Create()
try { $digest = [BitConverter]::ToString($sha.ComputeHash($bytes)).Replace('-','') }
finally { $sha.Dispose() }
$sdkVersion = 'unknown'
$versionFile = Join-Path (Split-Path -Parent $sc) 'version.txt'
if (Test-Path -LiteralPath $versionFile) { $sdkVersion = Get-Content -LiteralPath $versionFile -TotalCount 1 }
$info = @("OpenFlyBy $appVersion Windows x64 | LOCAL SDK BUILD", "MSFS SDK $sdkVersion", "SimConnect.dll $version",
    "SimConnect.dll SHA256 $digest", "Unsigned. Do not redistribute.")
$info | Set-Content -LiteralPath (Join-Path $dist 'build-info.txt') -Encoding UTF8
$package = Join-Path $PSScriptRoot "dist\$name-win-x64.zip"
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = Join-Path $stage "$name-win-x64.zip"
[IO.Compression.ZipFile]::CreateFromDirectory($dist,$archive,[IO.Compression.CompressionLevel]::Optimal,$true)
$verify = Join-Path $stage ('Extracted ' + [char]0x00DC + ' test')
[IO.Compression.ZipFile]::ExtractToDirectory($archive,$verify)
$exe = Join-Path $verify "$name\OpenFlyBy.exe"
& $exe --check-runtime | Out-Null
if ($LASTEXITCODE -ne 0) { throw "Extracted runtime check failed ($LASTEXITCODE)" }
Copy-Item -LiteralPath $archive -Destination $package -Force
Write-Host "Tests passed. Run $exe" -ForegroundColor Green
Write-Host "Local Windows package: $package"

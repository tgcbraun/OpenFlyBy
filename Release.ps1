# Windows PowerShell 5.1. Local builds only. No installation, upload or git writes.
[CmdletBinding()]
param(
    [ValidateSet('Patch','Minor','Major')][string]$Bump,
    [ValidatePattern('^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)$')][string]$Version,
    [string]$SdkRoot = $env:MSFS2024_SDK
)
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
if ($Version -and $Bump) { throw 'Choose either -Version or -Bump.' }
$cmake = Join-Path $PWD 'CMakeLists.txt'
$readme = Join-Path $PWD 'README.md'
$before = [IO.File]::ReadAllText($cmake)
$intro = [IO.File]::ReadAllText($readme)
$pattern = 'project\(OpenFlyBy VERSION (\d+\.\d+\.\d+) LANGUAGES CXX\)'
if ($before -notmatch $pattern) { throw 'Cannot find OpenFlyBy project version.' }
$current = [version]$Matches[1]
if ($Bump) {
    $Version = switch ($Bump) {
        'Patch' { [version]::new($current.Major,$current.Minor,($current.Build+1)).ToString() }
        'Minor' { [version]::new($current.Major,($current.Minor+1),0).ToString() }
        'Major' { [version]::new(($current.Major+1),0,0).ToString() }
    }
}
if (!$Version) { $Version = $current.ToString() }
$target = [version]$Version
if ($target -lt $current -or [Math]::Max($target.Major,[Math]::Max($target.Minor,$target.Build)) -gt 65535) {
    throw 'Version must not decrease. Each Windows resource component must be 0..65535.'
}
$name = "OpenFlyBy-$Version"
$base = "$name-win-x64"
$dir = Join-Path $PWD 'dist'
$stage = Join-Path $dir ("release-" + [guid]::NewGuid())
$local = Join-Path $stage 'local'
$pilot = Join-Path $stage "staging\$name"
$utf8 = [Text.UTF8Encoding]::new($false)
$changed = @{}
function Set-VersionText($path,$original,$updated) {
    if ($updated -ceq $original) { throw "Cannot update version in $path" }
    $changed[$path] = @($original,$updated)
    [IO.File]::WriteAllText($path,$updated,$utf8)
}
function Test-Exe($folder) {
    $exe = Join-Path $folder 'OpenFlyBy.exe'
    if ((Get-Item -LiteralPath $exe).VersionInfo.ProductVersion -ne $Version) { throw 'EXE version mismatch' }
    & $exe --check-runtime | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "Runtime check failed in $folder" }
}
function Digest($path) {
    $sha = [Security.Cryptography.SHA256]::Create()
    try { [BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes($path))).Replace('-','') }
    finally { $sha.Dispose() }
}
$env:OFB_BATCH = '1'
if ($SdkRoot) { $env:MSFS2024_SDK = $SdkRoot }
try {
    if ($target -ne $current) {
        Set-VersionText $cmake $before ($before.Replace("project(OpenFlyBy VERSION $current LANGUAGES CXX)","project(OpenFlyBy VERSION $Version LANGUAGES CXX)"))
        Set-VersionText $readme $intro ($intro.Replace("**v$current ","**v$Version "))
    }
    & "$PSScriptRoot\Build.cmd"
    if ($LASTEXITCODE -ne 0) { throw 'Build or CTest failed.' }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $devZip = Join-Path $dir "$base.zip"
    [IO.Compression.ZipFile]::ExtractToDirectory($devZip,$local)
    $source = Join-Path $local $name
    Test-Exe $source
    $info = Get-Content -LiteralPath "$source\build-info.txt"
    $sdk = ($info | Where-Object { $_ -like 'MSFS SDK *' }) -replace '^MSFS SDK ', ''
    if (!$sdk -or $sdk -eq 'unknown') { throw 'Cannot identify SDK for notices. Check SDK version.txt.' }
    if ($info -notcontains ("SimConnect.dll SHA256 " + (Digest "$source\SimConnect.dll"))) { throw 'SDK DLL mismatch' }
    New-Item -ItemType Directory -Path $pilot | Out-Null
    $core = @('OpenFlyBy.exe','SimConnect.dll','OpenFlyBy.ini','LICENSE.txt')
    $expected = $core + @('QuickStart.txt','THIRD-PARTY.txt')
    foreach ($f in $core) { Copy-Item -LiteralPath "$source\$f" -Destination $pilot }
    if ((Get-Content "$pilot\LICENSE.txt" -First 1) -ne 'MIT License') { throw 'Review project license.' }
    $guide = [IO.File]::ReadAllText("$source\QuickStart.txt")
    $guide = $guide.Replace('Local Windows x64 build',"$Version Beta | Windows x64").Replace(' See README.md for details.','')
    $guide = $guide -replace '(?m)^This local package includes an SDK DLL\..*$', ''
    if (!$guide.Contains("$Version Beta") -or $guide -match 'README\.md|local package|local use|do not redistribute') {
        throw 'Review QuickStart wording for pilots.'
    }
    $guide = $guide.TrimEnd() + @'


Known limitations
Scenery may obstruct the camera. MSFS may retain cockpit audio during
external shots. Some aircraft can show partial exterior models or liveries.
This beta is unsigned. Keep all extracted files together.
Report issues with your simulator build, aircraft and steps to reproduce.
https://github.com/tgcbraun/OpenFlyBy/issues
'@
    [IO.File]::WriteAllText("$pilot\QuickStart.txt",$guide,$utf8)
    $notice = @"
OpenFlyBy $Version | Third-party notices

OpenFlyBy is independent of Microsoft. Microsoft Flight Simulator and
SimConnect belong to their respective owners. The included native x64
SimConnect.dll is unmodified from the MSFS 2024 SDK $sdk.
Microsoft's terms apply separately. The MIT license covers OpenFlyBy only.
https://docs.flightsimulator.com/msfs2024/retail/introduction/sdk-eula/

SimConnect.dll may require the Microsoft Visual C++ x64 runtime.
"@
    [IO.File]::WriteAllText("$pilot\THIRD-PARTY.txt",$notice,$utf8)
    $public = Join-Path $stage "$base-FlightsimTo.zip"
    [IO.Compression.ZipFile]::CreateFromDirectory($pilot,$public,[IO.Compression.CompressionLevel]::Optimal,$true)
    $check = Join-Path $stage 'Extracted test'
    [IO.Compression.ZipFile]::ExtractToDirectory($public,$check)
    $files = @(Get-ChildItem -LiteralPath $check -Force -Recurse -File)
    if ($files.Count -ne $expected.Count) { throw 'Unexpected release contents.' }
    foreach ($f in $expected) {
        if ((Digest "$pilot\$f") -ne (Digest "$check\$name\$f")) { throw "Extraction mismatch for $f" }
    }
    Test-Exe "$check\$name"
    $sums = Join-Path $stage "$name-SHA256SUMS.txt"
    @("$((Digest $devZip))  $base.zip", "$((Digest $public))  $base-FlightsimTo.zip") | Set-Content -LiteralPath $sums -Encoding Ascii
    Copy-Item -LiteralPath $devZip -Destination $stage
    Copy-Item -LiteralPath $public,$sums -Destination $dir -Force
    Write-Host "Verified local EXE: $source\OpenFlyBy.exe"
    Write-Host "Developer ZIP: $devZip"
    Write-Host "Flightsim.to ZIP: $dir\$base-FlightsimTo.zip"
    Write-Host "Checksums: $dir\$name-SHA256SUMS.txt"
    Write-Host "Verified snapshot: $stage" -ForegroundColor Green
} catch {
    foreach ($path in $changed.Keys) {
        if ([IO.File]::ReadAllText($path) -ceq $changed[$path][1]) {
            [IO.File]::WriteAllText($path,$changed[$path][0],$utf8)
        }
    }
    throw
}

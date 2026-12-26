$ErrorActionPreference = 'Stop'
$old = $env:TrackFileAccess
Push-Location $PSScriptRoot
try {
    $env:TrackFileAccess = 'false'
    & ../../Build-NativeDll.ps1 -SourceDirectory $PSScriptRoot -BuildDirectory "$PSScriptRoot/build"
    $bin = "$PSScriptRoot/build/Release"
    & "$bin/HelloTest.exe" "$bin/Hello.dll"
    if ($LASTEXITCODE) { throw 'HelloTest failed' }
    $dest = New-Item -ItemType Directory -Force 'build/package/mods/Hello'
    Copy-Item "$bin/Hello.dll", './Hello.musubi.ini', '../LICENSE' $dest -Force
    "PASS package $($dest.FullName)"
} finally {
    $env:TrackFileAccess = $old
    Pop-Location
}

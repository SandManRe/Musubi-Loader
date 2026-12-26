$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
$old=$env:TrackFileAccess
try {
    $env:TrackFileAccess='false'
    & ../../Build-NativeDll.ps1 -SourceDirectory $PSScriptRoot -BuildDirectory "$PSScriptRoot/build"
    $dest=New-Item -Type Directory -Force build/package/mods/AsyncHello
    Copy-Item build/Release/AsyncHello.dll,AsyncHello.musubi.ini,../LICENSE $dest -Force
    "PASS package $($dest.FullName)"
} finally {
    $env:TrackFileAccess=$old
    Pop-Location
}

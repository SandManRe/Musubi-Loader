$ErrorActionPreference='Stop'
$old=$env:TrackFileAccess
try {
    $env:TrackFileAccess='false'
    & "$PSScriptRoot/Build-NativeDll.ps1" -SourceDirectory $PSScriptRoot -BuildDirectory "$PSScriptRoot/build" -Configuration Release
} finally { $env:TrackFileAccess=$old }

$ErrorActionPreference='Stop'
$bin="$PSScriptRoot/build/Release"
foreach($test in 'NativeTest','ReadOnlyTest','WatchTest','WatchTimerTest','WindowTest'){
    & "$bin/$test.exe"
    if($LASTEXITCODE -ne 0){throw "$test failed ($LASTEXITCODE)"}
}
& "$bin/HelloTest.exe" "$bin/Hello.dll"
if($LASTEXITCODE){throw 'Hello DLL test failed'}

foreach($mode in 'normal','both','missing','old','noapi'){
    $lab=New-Item -ItemType Directory "$PSScriptRoot/build/$mode-$([guid]::NewGuid())"
    Copy-Item "$bin/Smoke.exe","$bin/dinput8.dll" $lab
    foreach($name in 'Hello','AsyncHello'){
        if($name -eq 'Hello' -and $mode -eq 'missing'){continue}
        if($name -eq 'AsyncHello' -and $mode -in 'normal','noapi'){continue}
        $mod=New-Item -ItemType Directory "$lab/mods/$name" -Force
        Copy-Item "$bin/$name.dll","$PSScriptRoot/examples/$name/$name.musubi.ini" $mod
    }
    if($mode -eq 'old'){
        $ini="$lab/mods/Hello/Hello.musubi.ini"
        (Get-Content $ini -Raw).Replace('Version=1.0.0','Version=0.9.0')|Set-Content $ini
    }
    Push-Location $lab
    try {
        if($mode -eq 'noapi'){
            ./Smoke.exe noapi
            if($LASTEXITCODE -or !(Select-String 'api-disabled unavailable' MusubiLoader.log -Quiet) -or
                (Select-String 'Hello from Musubi' MusubiLoader.log -Quiet)){throw 'Unexpected startup without API'}
        }else{
            Copy-Item "$bin/MusubiAPI.dll" $lab
            ./Smoke.exe
            if($LASTEXITCODE){throw "Smoke failed ($LASTEXITCODE)"}
            $mods=(Get-Content MusubiStatus.json -Raw|ConvertFrom-Json).mods
            $log=Get-Content MusubiLoader.log -Raw
            if($mode -ne 'missing' -and (($mods|Where-Object id -eq Hello).state -ne 'ready' -or
                $log -notmatch 'Hello Registry found Hello')){throw 'Hello registration failed'}
            $async=($mods|Where-Object id -eq AsyncHello).state
            if($mode -eq 'both' -and ($async -ne 'ready' -or
                $log -notmatch '(?s)ready Hello\s+.*starting AsyncHello.*accepted AsyncHello.*Worker initialized.*ready AsyncHello')){
                throw 'AsyncHello lifecycle failed'
            }
            if($mode -in 'missing','old' -and ($async -ne 'blocked' -or $log -match 'Worker initialized')){
                throw "Expected blocked dependency in $mode"
            }
        }
        "PASS Loader $mode"
    } finally { Pop-Location }
}

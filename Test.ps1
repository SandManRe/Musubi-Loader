$ErrorActionPreference='Stop'
$bin="$PSScriptRoot/build/Release"
$apiVersion=(Get-Item "$bin/MusubiAPI.dll").VersionInfo.FileVersion
$helper=Get-Item "$bin/MusubiArchiveCleanup.exe"
if($apiVersion -notmatch '^\d+\.\d+\.\d+$' -or $helper.VersionInfo.FileVersion -ne $apiVersion){
    throw 'API and cleanup version mismatch'
}
$hash=(Get-FileHash -LiteralPath $helper.FullName -Algorithm SHA256).Hash
if(![Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes("$bin/MusubiAPI.dll")).Contains($hash)){
    throw 'API and cleanup digest mismatch'
}
"PASS API and cleanup pair $apiVersion"
foreach($test in 'NativeTest','ReadOnlyTest','WatchTest','WatchTimerTest','DiagnosticsTest','ResourceTest','MapTest','WindowTest'){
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
            $status=Get-Content MusubiStatus.json -Raw|ConvertFrom-Json
            $mods=$status.mods
            $resource=@($status.hooks|Where-Object point -eq ResourceDestroy)
            if($resource.Count -ne 1 -or $resource[0].gameRva -ne 0x8bdc40 -or
                $resource[0].observationReason -ne 'unsupported-build'){throw 'Unexpected offline hook snapshot'}
            foreach($mod in $mods){
                if($mod.state -eq 'ready' -and ($mod.totalStartupMs -ne ($mod.readyMs-$mod.startMs) -or
                    $mod.startupDurationMs -ne ($mod.acceptedMs-$mod.startMs))){throw 'Bad ready duration'}
                if($mod.state -eq 'blocked' -and $null -ne $mod.totalStartupMs){throw 'Bad blocked duration'}
            }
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

foreach($mode in 'manager','mixed','disabled','wrong','nested','invalid','duplicate'){
    $lab=New-Item -ItemType Directory "$PSScriptRoot/build/$mode-$([guid]::NewGuid())"
    Copy-Item "$bin/Smoke.exe","$bin/dinput8.dll","$bin/MusubiAPI.dll" $lab
    $mods=New-Item -ItemType Directory "$lab/mods"
    $repo=New-Item -ItemType Directory "$lab/nioh2Manager/MOD" -Force
    $hello=New-Item -ItemType Directory "$repo/Hello"
    Copy-Item "$bin/Hello.dll","$PSScriptRoot/examples/Hello/Hello.musubi.ini" $hello
    if($mode -eq 'wrong'){
        Copy-Item $hello "$lab/other" -Recurse
        $hello=Get-Item "$lab/other"
    }
    if($mode -eq 'nested'){
        Rename-Item $hello -NewName 'other'
        $hello=New-Item -ItemType Junction "$repo/Hello" -Target "$repo/other"
    }
    if($mode -ne 'disabled'){
        New-Item -ItemType Junction "$mods/Hello" -Target $hello.FullName | Out-Null
    }
    if($mode -eq 'mixed'){
        $mod=New-Item -ItemType Directory "$mods/AsyncHello"
        Copy-Item "$bin/AsyncHello.dll","$PSScriptRoot/examples/AsyncHello/AsyncHello.musubi.ini" $mod
    }
    if($mode -eq 'invalid'){
        Copy-Item "$bin/Hello.dll" $repo
        $ini="$hello/Hello.musubi.ini"
        (Get-Content $ini -Raw).Replace('Entry=Hello.dll','Entry=..\Hello.dll')|Set-Content $ini
    }
    if($mode -eq 'duplicate'){
        $copy=New-Item -ItemType Directory "$mods/Copy"
        New-Item -ItemType HardLink "$copy/Hello.dll" -Target "$hello/Hello.dll" | Out-Null
        Copy-Item "$hello/Hello.musubi.ini" "$copy/Copy.musubi.ini"
    }
    Push-Location $lab
    try {
        ./Smoke.exe
        if($LASTEXITCODE){throw "Smoke $mode failed ($LASTEXITCODE)"}
        $log=Get-Content MusubiLoader.log -Raw
        $states=(Get-Content MusubiStatus.json -Raw|ConvertFrom-Json).mods
        if($mode -in 'disabled','wrong','nested','invalid'){
            if($states -or $log -match 'discovered '){throw "Unexpected discovery in $mode"}
            if($mode -eq 'invalid' -and $log -notmatch 'invalid-package '){throw 'Entry validation skipped'}
        }else{
            if(($states|Where-Object id -eq Hello).state -ne 'ready'){throw "Hello not ready in $mode"}
            if($mode -eq 'duplicate'){
                if($log -notmatch 'duplicate-or-unreadable ' -or [regex]::Matches($log,'discovered ').Count -ne 1){
                    throw 'Expected exactly one discovery for hard links'
                }
            }elseif($log -notmatch 'manager-link Hello' -or $log -notmatch 'discovered .*\\nioh2Manager\\MOD\\Hello\\Hello\.dll'){
                throw 'Expected discovery via the manager directory'
            }
            if($mode -eq 'mixed' -and ($states|Where-Object id -eq AsyncHello).state -ne 'ready'){
                throw 'Ordinary package could not use managed dependency'
            }
        }
        "PASS Loader $mode"
    } finally { Pop-Location }
}

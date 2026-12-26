$ErrorActionPreference='Stop'
$bin="$PSScriptRoot/build/Release"
foreach($test in 'NativeTest','ReadOnlyTest','WatchTest','WatchTimerTest','WindowTest'){
    & "$bin/$test.exe"
    if($LASTEXITCODE -ne 0){throw "$test failed ($LASTEXITCODE)"}
}
foreach($mode in 'normal','noapi'){
    $lab=New-Item -ItemType Directory "$PSScriptRoot/build/$mode-$([guid]::NewGuid())"
    $mod=New-Item -ItemType Directory "$lab/mods/Hello" -Force
    Copy-Item "$bin/Smoke.exe","$bin/dinput8.dll" $lab
    Copy-Item "$bin/Hello.dll","$PSScriptRoot/examples/Hello/Hello.musubi.ini" $mod
    Push-Location $lab
    try {
        if($mode -eq 'normal'){
            Copy-Item "$bin/MusubiAPI.dll" $lab
            ./Smoke.exe
            if($LASTEXITCODE -ne 0){throw "Smoke failed ($LASTEXITCODE)"}
            if(!(Select-String ' ready Hello$' MusubiLoader.log -Quiet)){throw 'Hello not ready'}
        }else{
            ./Smoke.exe noapi
            if($LASTEXITCODE -ne 0){throw "Missing API test failed ($LASTEXITCODE)"}
            if(!(Select-String 'api-disabled unavailable' MusubiLoader.log -Quiet) -or (Select-String 'Hello from Musubi' MusubiLoader.log -Quiet)){throw 'Unexpected plugin startup'}
        }
        "PASS Loader $mode"
    } finally { Pop-Location }
}

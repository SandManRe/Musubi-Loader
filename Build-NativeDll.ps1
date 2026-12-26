[CmdletBinding(DefaultParameterSetName = 'CMake')]
param(
    [Parameter(ParameterSetName = 'CMake', Mandatory)]
    [string]$SourceDirectory,
    [Parameter(ParameterSetName = 'CMake', Mandatory)]
    [string]$BuildDirectory,
    [Parameter(ParameterSetName = 'MSBuild', Mandatory)]
    [string]$ProjectFile,
    [ValidatePattern('^[a-zA-Z0-9_. -]+$')]
    [string]$Configuration = 'Release'
)

$ErrorActionPreference = 'Stop'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vswhereArguments = @(
    '-latest', '-products', 'Microsoft.VisualStudio.Product.Community',
    '-version', '[18.0,19.0)', '-requires', 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
    '-property', 'installationPath'
)
$installation = & $vswhere @vswhereArguments
if ($LASTEXITCODE -ne 0 -or -not $installation) {
    throw 'Visual Studio 2026 Community with the MSVC x64 tools was not found.'
}

$devCommand = Join-Path $installation 'Common7\Tools\VsDevCmd.bat'
if (-not (Test-Path -LiteralPath $devCommand -PathType Leaf)) {
    throw "VsDevCmd.bat was not found at $devCommand"
}

$startInfo = New-Object System.Diagnostics.ProcessStartInfo
$startInfo.FileName = Join-Path $env:SystemRoot 'System32\cmd.exe'
$startInfo.UseShellExecute = $false
$startInfo.WorkingDirectory = $PWD.ProviderPath
$startInfo.EnvironmentVariables['NATIVE_DLL_VS'] = $installation
$startInfo.EnvironmentVariables['NATIVE_DLL_CONFIGURATION'] = $Configuration

if ($PSCmdlet.ParameterSetName -eq 'MSBuild') {
    $project = Get-Item -LiteralPath $ProjectFile
    if ($project.PSIsContainer -or $project.Extension -ne '.vcxproj') {
        throw 'ProjectFile must point to a .vcxproj file.'
    }
    $startInfo.EnvironmentVariables['NATIVE_DLL_PROJECT'] = $project.FullName
    $build = '"%NATIVE_DLL_VS%\MSBuild\Current\Bin\amd64\MSBuild.exe" "%NATIVE_DLL_PROJECT%" /m "/p:Configuration=%NATIVE_DLL_CONFIGURATION%" /p:Platform=x64'
} else {
    $source = Get-Item -LiteralPath $SourceDirectory
    if (-not $source.PSIsContainer -or
        -not (Test-Path -LiteralPath (Join-Path $source.FullName 'CMakeLists.txt') -PathType Leaf)) {
        throw 'SourceDirectory must contain a CMakeLists.txt file.'
    }
    $cmake = '"%NATIVE_DLL_VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"'
    $startInfo.EnvironmentVariables['NATIVE_DLL_SOURCE'] = $source.FullName
    $startInfo.EnvironmentVariables['NATIVE_DLL_BUILD'] = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($BuildDirectory)
    $configure = "$cmake " + '-S "%NATIVE_DLL_SOURCE%" -B "%NATIVE_DLL_BUILD%" -G "Visual Studio 18 2026" -A x64 -T host=x64 "-DCMAKE_GENERATOR_INSTANCE=%NATIVE_DLL_VS%"'
    $compile = "$cmake " + '--build "%NATIVE_DLL_BUILD%" --config "%NATIVE_DLL_CONFIGURATION%"'
    $build = "$configure && $compile"
}

$startInfo.Arguments = '/d /v:off /s /c "call "%NATIVE_DLL_VS%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 && ' + $build + '"'
$process = [System.Diagnostics.Process]::Start($startInfo)
try {
    $process.WaitForExit()
    if ($process.ExitCode -ne 0) {
        throw "Native x64 build failed with exit code $($process.ExitCode)."
    }
} finally {
    $process.Dispose()
}

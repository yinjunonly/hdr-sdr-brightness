param(
    [string]$OutputDir
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($OutputDir)) {
    $OutputDir = Join-Path $root 'obj\session-bootstrap\bin'
}

$vsDevCmd = 'C:\Program Files (x86)\Microsoft Visual Studio\2017\BuildTools\Common7\Tools\VsDevCmd.bat'
$cppwinrt = 'C:\Program Files (x86)\Windows Kits\10\bin\10.0.17763.0\x64\cppwinrt.exe'
if (-not (Test-Path -LiteralPath $vsDevCmd)) { throw "Missing VS developer command script: $vsDevCmd" }
if (-not (Test-Path -LiteralPath $cppwinrt)) { throw "Missing cppwinrt.exe: $cppwinrt" }

$environment = & cmd.exe /d /s /c "`"$vsDevCmd`" -no_logo -arch=x64 >nul && set"
if ($LASTEXITCODE -ne 0) { throw 'Failed to initialize the Visual Studio build environment.' }
foreach ($line in $environment) {
    $separator = $line.IndexOf('=')
    if ($separator -gt 0) {
        [Environment]::SetEnvironmentVariable($line.Substring(0, $separator), $line.Substring($separator + 1), 'Process')
    }
}

$generated = Join-Path $root 'obj\session-bootstrap\generated'
New-Item -ItemType Directory -Force -Path $generated, $OutputDir | Out-Null
& $cppwinrt -in local -out $generated
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$sources = @(
    (Join-Path $PSScriptRoot 'session_bootstrap.cpp'),
    (Join-Path $root 'src\session_bootstrap_contract.cpp'),
    (Join-Path $root 'src\session_brightness_policy.cpp'),
    (Join-Path $root 'src\session_brightness_runner.cpp'),
    (Join-Path $root 'src\display_brightness.cpp'),
    (Join-Path $root 'src\night_mode.cpp'),
    (Join-Path $root 'src\process_util.cpp'),
    (Join-Path $root 'src\registry_util.cpp')
)
$exe = Join-Path $OutputDir 'HdrSdrBrightnessBootstrap.exe'

& cl.exe $sources `
    /nologo `
    /std:c++17 `
    /permissive- `
    /EHsc `
    /O2 `
    /MT `
    /DUNICODE `
    /D_UNICODE `
    /DNOMINMAX `
    "/I$generated" `
    "/I$(Join-Path $root 'src')" `
    "/Fe:$exe" `
    /link `
    /SUBSYSTEM:WINDOWS `
    runtimeobject.lib `
    windowsapp.lib `
    ole32.lib `
    user32.lib `
    advapi32.lib `
    shell32.lib
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Built $exe"

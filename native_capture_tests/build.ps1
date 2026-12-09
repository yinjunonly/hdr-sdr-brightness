$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$gpp = @(
    'C:\msys64\mingw64\bin\g++.exe',
    'C:\msys64\ucrt64\bin\g++.exe'
) | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if (-not $gpp) {
    throw 'Missing g++.'
}

$env:PATH = (Split-Path -Parent $gpp) + [IO.Path]::PathSeparator + $env:PATH
$out = Join-Path $PSScriptRoot 'capture_bitmap_test.exe'
& $gpp (Join-Path $PSScriptRoot 'capture_bitmap_test.cpp') `
    (Join-Path $root 'native_capture\capture_bitmap.cpp') `
    -std=gnu++17 `
    -O2 `
    -I (Join-Path $root 'native_capture') `
    -o $out
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

& $out
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$colorOutput = Join-Path $root 'obj\native-capture-tests'
New-Item -ItemType Directory -Force -Path $colorOutput | Out-Null
$colorExe = Join-Path $colorOutput 'tone_map_color_test.exe'
& $gpp (Join-Path $PSScriptRoot 'tone_map_color_test.cpp') `
    (Join-Path $root 'native_capture\tone_map.cpp') `
    -std=gnu++17 -DNOMINMAX -DWIN32_LEAN_AND_MEAN -O2 `
    -I (Join-Path $root 'native_capture') `
    -static -static-libgcc -static-libstdc++ `
    -ld3d11 -ldxgi -o $colorExe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $colorExe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$monitorExe = Join-Path $colorOutput 'monitor_target_test.exe'
& $gpp (Join-Path $PSScriptRoot 'monitor_target_test.cpp') `
    (Join-Path $root 'native_capture\monitor_target.cpp') `
    -std=gnu++17 -DNOMINMAX -DWIN32_LEAN_AND_MEAN -O2 `
    -I (Join-Path $root 'native_capture') `
    -static -static-libgcc -static-libstdc++ -luser32 -o $monitorExe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $monitorExe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$pipelineExe = Join-Path $colorOutput 'monitor_pipeline_test.exe'
& $gpp (Join-Path $PSScriptRoot 'monitor_pipeline_test.cpp') `
    (Join-Path $root 'native_capture\capture_pipeline.cpp') `
    -std=gnu++17 -DNOMINMAX -DWIN32_LEAN_AND_MEAN -O2 `
    -I (Join-Path $root 'native_capture') `
    -static -static-libgcc -static-libstdc++ -lole32 -luser32 -o $pipelineExe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $pipelineExe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$textExe = Join-Path $colorOutput 'tone_map_text_contrast_test.exe'
& $gpp (Join-Path $PSScriptRoot 'tone_map_text_contrast_test.cpp') `
    (Join-Path $root 'native_capture\tone_map.cpp') `
    -std=gnu++17 -DNOMINMAX -DWIN32_LEAN_AND_MEAN -O2 `
    -I (Join-Path $root 'native_capture') `
    -static -static-libgcc -static-libstdc++ `
    -ld3d11 -ldxgi -o $textExe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $textExe
exit $LASTEXITCODE

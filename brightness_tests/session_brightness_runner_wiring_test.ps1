$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$runner = Get-Content -LiteralPath (Join-Path $root 'src\session_brightness_runner.cpp') -Raw

$required = @(
    'StartWithWindows',
    'BrightnessDefaultsInitialized',
    'DayBrightness',
    'NightBrightness',
    'Local\\\\OledHdrSdrSyncMutex',
    'night_mode::Decide',
    'ReadCurrentSdrBrightness',
    'BrightnessPercentToSdrLevel',
    'ApplySdrLevelStep',
    'GetTickCount',
    '2500'
)
foreach ($pattern in $required) {
    if ($runner -notmatch $pattern) {
        throw "FAIL: SessionConnected brightness runner is missing required behavior: $pattern"
    }
}

$forbidden = @('CreateWindow', 'Shell_NotifyIcon', 'RegisterHotKey', 'HdrSdrNativeCapture', 'HdrSdrNativeEditor')
foreach ($pattern in $forbidden) {
    if ($runner -match $pattern) {
        throw "FAIL: lightweight brightness runner contains forbidden persistent/UI behavior: $pattern"
    }
}

Write-Output 'PASS: SessionConnected runner is bounded and brightness-only.'

$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$manifestPath = Join-Path $root 'store\AppxManifest.xml.in'
[xml]$manifest = Get-Content -LiteralPath $manifestPath -Raw

$namespaces = New-Object System.Xml.XmlNamespaceManager($manifest.NameTable)
$namespaces.AddNamespace('f', 'http://schemas.microsoft.com/appx/manifest/foundation/windows10')
$namespaces.AddNamespace('desktop', 'http://schemas.microsoft.com/appx/manifest/desktop/windows10')
$namespaces.AddNamespace('com', 'http://schemas.microsoft.com/appx/manifest/com/windows10')

$startupTasks = @($manifest.SelectNodes('//desktop:Extension[@Category="windows.startupTask"]', $namespaces))
if ($startupTasks.Count -ne 1) {
    throw "FAIL: expected exactly one Windows-managed StartupTask, found $($startupTasks.Count)."
}
if ($startupTasks[0].Executable -ne 'HdrSdrBrightness.exe') {
    throw 'FAIL: the standard StartupTask must continue to launch HdrSdrBrightness.exe.'
}

$exeServer = $manifest.SelectSingleNode(
    '//com:Extension[@Category="windows.comServer"]/com:ComServer/com:ExeServer',
    $namespaces)
if (-not $exeServer) {
    throw 'FAIL: missing packaged Win32 COM server for SessionConnected brightness restore.'
}
if ($exeServer.Executable -ne 'HdrSdrBrightnessBootstrap.exe' -or
    $exeServer.Arguments -ne '--background-task-server') {
    throw 'FAIL: COM server executable or activation arguments do not match the bootstrap contract.'
}

$expectedClsid = '10692D22-0705-460D-8168-6AA96E947C8D'
$class = $exeServer.SelectSingleNode('com:Class', $namespaces)
if (-not $class -or $class.Id.Trim('{}').ToUpperInvariant() -ne $expectedClsid) {
    throw 'FAIL: COM server background-task CLSID does not match the code contract.'
}

$build = Get-Content -LiteralPath (Join-Path $root 'build.ps1') -Raw
$package = Get-Content -LiteralPath (Join-Path $root 'package-msix.ps1') -Raw
$startup = Get-Content -LiteralPath (Join-Path $root 'src\startup_integration.cpp') -Raw
if ($build -notmatch 'session_bootstrap\\build\.ps1' -or
    $build -notmatch 'HdrSdrBrightnessBootstrap\.exe') {
    throw 'FAIL: Store build does not produce the SessionConnected bootstrap executable.'
}
if ($package -notmatch 'HdrSdrBrightnessBootstrap\.exe') {
    throw 'FAIL: MSIX packaging does not include the SessionConnected bootstrap executable.'
}
if ($startup -notmatch 'ReconcileStoreSessionBrightnessStartup') {
    throw 'FAIL: main Store startup integration does not reconcile the SessionConnected task.'
}

Write-Output 'PASS: Store SessionConnected brightness bootstrap is declared and packaged.'

# Build riserbot-desktop (Release) and pack it with a minimal Qt runtime into a zip.
#   .\scripts\deploy.ps1          -> dist\riserbot-desktop-<version>-win64.zip
# Qt location: RISERBOT_QT_ROOT (default C:\Compiler\Qt), RISERBOT_QT_VER (default 6.8.3).
#
#   cmake build (build\deploy)
#        |
#        v
#   copy exe + licenses into an empty folder -> windeployqt -> delete unused files
#        |
#        v
#   start the app with a PATH that has no Qt -- fails or logs QML errors --> stop, no zip
#        |
#        v
#   zip into dist\
$ErrorActionPreference = 'Stop'

$root = if ($env:RISERBOT_QT_ROOT) { $env:RISERBOT_QT_ROOT } else { 'C:\Compiler\Qt' }
$ver = if ($env:RISERBOT_QT_VER) { $env:RISERBOT_QT_VER } else { '6.8.3' }
$qt = Join-Path $root "$ver\mingw_64"
if (-not (Test-Path $qt)) { throw "Qt not found: $qt (set RISERBOT_QT_ROOT / RISERBOT_QT_VER)" }
$env:PATH = "$qt\bin;$root\Tools\mingw1310_64\bin;$root\Tools\Ninja;$root\Tools\CMake_64\bin;$env:PATH"

$src = Split-Path $PSScriptRoot -Parent
$build = Join-Path $src 'build\deploy'
$cmakeText = Get-Content (Join-Path $src 'CMakeLists.txt') -Raw
if ($cmakeText -notmatch 'project\(riserbot-desktop VERSION ([\d.]+)') { throw 'Version not found in CMakeLists.txt' }
$name = "riserbot-desktop-$($Matches[1])-win64"
$dist = Join-Path $src 'dist'
$stage = Join-Path $dist $name
$zip = Join-Path $dist "$name.zip"

cmake -S $src -B $build -G Ninja "-DCMAKE_PREFIX_PATH=$qt" -DCMAKE_BUILD_TYPE=Release -DRISERBOT_BUILD_TESTS=OFF
if ($LASTEXITCODE) { exit $LASTEXITCODE }
cmake --build $build --target riserbot-desktop
if ($LASTEXITCODE) { exit $LASTEXITCODE }

if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
if (Test-Path $zip) { Remove-Item $zip -Force }
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item (Join-Path $build 'riserbot-desktop.exe') $stage
Copy-Item (Join-Path $build 'licenses') $stage -Recurse

# Qt's own translations are kept, limited to the two UI languages of the app.
& "$qt\bin\windeployqt.exe" --release --compiler-runtime --qmldir (Join-Path $src 'app\qml') `
    --translations 'zh_TW,en' --no-opengl-sw --no-system-d3d-compiler --no-system-dxc-compiler `
    --skip-plugin-types 'qmltooling,generic' --exclude-plugins qtvirtualkeyboardplugin (Join-Path $stage 'riserbot-desktop.exe')
if ($LASTEXITCODE) { exit $LASTEXITCODE }

# The app always uses the Material style (which falls back to Basic); windeployqt copies every style.
foreach ($style in 'Fusion', 'Imagine', 'Universal', 'FluentWinUI3', 'Windows') {
    $dir = Join-Path $stage "qml\QtQuick\Controls\$style"
    if (Test-Path $dir) { Remove-Item $dir -Recurse -Force }
    Get-ChildItem $stage -Filter "Qt6QuickControls2$style*.dll" | Remove-Item -Force
}

# Not needed at run time: the native Windows style, and type descriptions that only developer tools read.
$native = Join-Path $stage 'qml\QtQuick\NativeStyle'
if (Test-Path $native) { Remove-Item $native -Recurse -Force }
Get-ChildItem $stage -Recurse -Filter '*.qmltypes' | Remove-Item -Force

# Smoke test: every start page must render using only the files in the folder.
$saved = @{}
foreach ($v in 'PATH', 'QT_PLUGIN_PATH', 'QML_IMPORT_PATH', 'QML2_IMPORT_PATH', 'QT_FORCE_STDERR_LOGGING') {
    $saved[$v] = [Environment]::GetEnvironmentVariable($v)
}
$temp = Join-Path $dist 'smoke'
New-Item -ItemType Directory -Force $temp | Out-Null
try {
    $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
    $env:QT_PLUGIN_PATH = $null
    $env:QML_IMPORT_PATH = $null
    $env:QML2_IMPORT_PATH = $null
    $env:QT_FORCE_STDERR_LOGGING = '1'
    foreach ($page in 0..4) {
        $log = Join-Path $temp "page$page.log"
        $png = Join-Path $temp "page$page.png"
        $p = Start-Process (Join-Path $stage 'riserbot-desktop.exe') -PassThru -RedirectStandardError $log `
            -ArgumentList "--screenshot `"$png`" --page $page --lang zh_TW"
        $null = $p.Handle  # without this, ExitCode stays empty in Windows PowerShell 5.1
        if (-not $p.WaitForExit(30000)) { $p.Kill(); throw "Smoke test timed out on page $page, see $log" }
        $errors = Select-String -Path $log -Pattern 'is not installed|Cannot load|could not be|qrc:.*Error|\.qm not found'
        if ($p.ExitCode -ne 0 -or $errors) {
            Get-Content $log | Out-Host
            throw "Smoke test failed on page $page (exit $($p.ExitCode))"
        }
    }
} finally {
    foreach ($v in $saved.Keys) { [Environment]::SetEnvironmentVariable($v, $saved[$v]) }
}

Remove-Item $temp -Recurse -Force
Compress-Archive -Path $stage -DestinationPath $zip -CompressionLevel Optimal
$mb = [math]::Round((Get-Item $zip).Length / 1MB, 1)
Write-Host "Created $zip ($mb MB)"

# Build riserbot-desktop (Qt MinGW) and run it. Extra arguments go to the app.
#   .\scripts\dev.ps1                                   build and run
#   .\scripts\dev.ps1 --host localhost --token <token>  run with a one-off connection (not saved)
#   .\scripts\dev.ps1 -NoRun                            build only
#   .\scripts\dev.ps1 -Test                             build and run the tests
# Qt location: RISERBOT_QT_ROOT (default C:\Compiler\Qt), RISERBOT_QT_VER (default 6.8.3).
# No param() block: app arguments such as --host must pass through untouched.
$ErrorActionPreference = 'Stop'
$noRun = $args -contains '-NoRun'
$test = $args -contains '-Test'
$appArgs = @($args | Where-Object { $_ -ne '-NoRun' -and $_ -ne '-Test' })

$root = if ($env:RISERBOT_QT_ROOT) { $env:RISERBOT_QT_ROOT } else { 'C:\Compiler\Qt' }
$ver = if ($env:RISERBOT_QT_VER) { $env:RISERBOT_QT_VER } else { '6.8.3' }
$qt = Join-Path $root "$ver\mingw_64"
if (-not (Test-Path $qt)) { throw "Qt not found: $qt (set RISERBOT_QT_ROOT / RISERBOT_QT_VER)" }
$env:PATH = "$qt\bin;$root\Tools\mingw1310_64\bin;$root\Tools\Ninja;$root\Tools\CMake_64\bin;$env:PATH"

$src = Split-Path $PSScriptRoot -Parent
$build = Join-Path $src 'build\mingw'
$tests = if ($test) { 'ON' } else { 'OFF' }

cmake -S $src -B $build -G Ninja "-DCMAKE_PREFIX_PATH=$qt" -DCMAKE_BUILD_TYPE=Release "-DRISERBOT_BUILD_TESTS=$tests"
if ($LASTEXITCODE) { exit $LASTEXITCODE }
cmake --build $build
if ($LASTEXITCODE) { exit $LASTEXITCODE }

if ($test) {
    ctest --test-dir $build --output-on-failure
    exit $LASTEXITCODE
}
if (-not $noRun) {
    # riserbot-desktop is a GUI-subsystem exe: a bare `&` returns at once. Piping to Out-Host makes PowerShell wait
    # for the process and keeps $LASTEXITCODE the app's real exit code. QT_FORCE_STDERR_LOGGING sends qDebug/qWarning to the console.
    $env:QT_FORCE_STDERR_LOGGING = '1'
    & (Join-Path $build 'riserbot-desktop.exe') @appArgs | Out-Host
    exit $LASTEXITCODE
}

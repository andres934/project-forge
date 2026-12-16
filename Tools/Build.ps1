# Compila el núcleo (con sus tests) y el editor de Unreal.
#   .\Tools\Build.ps1                  todo
#   .\Tools\Build.ps1 -Solo Nucleo     solo núcleo + tests
#   .\Tools\Build.ps1 -Solo Unreal     solo el editor
param(
    [ValidateSet("Todo", "Nucleo", "Unreal")] [string]$Solo = "Todo",
    [string]$EngineDir = ""
)
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot

# Unreal: si no se indica, se busca en el registro y en la lista de instalaciones del launcher de Epic.
if (-not $EngineDir) {
    $key = "HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.8"
    if (Test-Path $key) { $EngineDir = (Get-ItemProperty $key).InstalledDirectory }
}
if (-not $EngineDir) {
    # El launcher no siempre escribe la clave del registro (por ejemplo, si UE está en otra unidad).
    $dat = "$env:ProgramData\Epic\UnrealEngineLauncher\LauncherInstalled.dat"
    if (Test-Path $dat) {
        $EngineDir = ((Get-Content $dat -Raw | ConvertFrom-Json).InstallationList |
            Where-Object { $_.AppName -eq "UE_5.8" } | Select-Object -First 1).InstallLocation
    }
}
if (-not $EngineDir) { $EngineDir = "C:\Program Files\Epic Games\UE_5.8" }
if ($Solo -ne "Nucleo" -and -not (Test-Path "$EngineDir\Engine\Build\BatchFiles\Build.bat")) {
    throw "No encuentro Unreal Engine 5.8 en '$EngineDir'. Indícalo con -EngineDir."
}

# CMake: el del PATH o, si no hay, el que trae Visual Studio.
$CMake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
$CTest = (Get-Command ctest -ErrorAction SilentlyContinue).Source
if (-not $CMake) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $found = & $vswhere -latest -products * -find "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" | Select-Object -First 1
    if (-not $found) { throw "No encuentro cmake. Instala el componente 'Herramientas de CMake de C++' de Visual Studio." }
    $CMake = $found
    $CTest = Join-Path (Split-Path $found) "ctest.exe"
}

if ($Solo -ne "Unreal") {
    & $CMake -S "$Root\Core" -B "$Root\Build\Core"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & $CMake --build "$Root\Build\Core" --config Release
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & $CTest --test-dir "$Root\Build\Core" -C Release --output-on-failure
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

if ($Solo -ne "Nucleo") {
    & "$EngineDir\Engine\Build\BatchFiles\Build.bat" ProjectForgeEditor Win64 Development `
        -Project="$Root\ProjectForge.uproject" -WaitMutex -NoHotReloadFromIDE
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

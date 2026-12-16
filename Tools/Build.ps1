# Compila el núcleo (con sus tests) y el editor de Unreal.
#   .\Tools\Build.ps1                  todo
#   .\Tools\Build.ps1 -Solo Nucleo     solo núcleo + tests
#   .\Tools\Build.ps1 -Solo Unreal     solo el editor
param(
    [ValidateSet("Todo", "Nucleo", "Unreal")] [string]$Solo = "Todo",
    [string]$EngineDir = "C:\Program Files\Epic Games\UE_5.8"
)
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot

if ($Solo -ne "Unreal") {
    cmake -S "$Root\Core" -B "$Root\Build\Core"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    cmake --build "$Root\Build\Core" --config Release
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    ctest --test-dir "$Root\Build\Core" -C Release --output-on-failure
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

if ($Solo -ne "Nucleo") {
    & "$EngineDir\Engine\Build\BatchFiles\Build.bat" ProjectForgeEditor Win64 Development `
        -Project="$Root\ProjectForge.uproject" -WaitMutex -NoHotReloadFromIDE
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

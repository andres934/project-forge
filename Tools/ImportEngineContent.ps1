# Copia a Content/ los assets de plantilla de Epic que usa el proyecto (maniquí y sus animaciones).
# No se suben al repositorio; cada equipo los copia desde su instalación de Unreal 5.8.
param([string]$EngineDir = "")
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot

if (-not $EngineDir) {
    $dat = "$env:ProgramData\Epic\UnrealEngineLauncher\LauncherInstalled.dat"
    if (Test-Path $dat) {
        $entry = (Get-Content $dat -Raw | ConvertFrom-Json).InstallationList | Where-Object { $_.AppName -eq "UE_5.8" } | Select-Object -First 1
        if ($entry) { $EngineDir = $entry.InstallLocation }
    }
}
if (-not $EngineDir -or -not (Test-Path $EngineDir)) { throw "No encuentro Unreal 5.8. Pasa -EngineDir." }

# El maniquí está en los recursos de plantillas; se busca la carpeta Mannequins que contiene SKM_Manny.
$source = Get-ChildItem -Path "$EngineDir\Templates" -Recurse -Filter "SKM_Manny*.uasset" -ErrorAction SilentlyContinue |
    Where-Object { $_.Directory.Parent.Name -eq "Mannequins" } |
    Select-Object -First 1 | ForEach-Object { $_.Directory.Parent }  # …\Mannequins\Meshes\SKM_Manny_Simple.uasset (UE 5.8)
if (-not $source -or $source.Name -ne "Mannequins") { throw "No encuentro la carpeta Mannequins en las plantillas." }

$target = "$Root\Content\Characters\Mannequins"
New-Item -ItemType Directory -Force -Path $target | Out-Null
Copy-Item -Path "$($source.FullName)\*" -Destination $target -Recurse -Force
Write-Host "Maniquí copiado desde $($source.FullName) a $target"
